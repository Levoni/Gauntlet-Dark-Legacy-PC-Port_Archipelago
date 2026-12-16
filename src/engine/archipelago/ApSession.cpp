#include "engine/archipelago/ApSession.h"

#include <algorithm>
#include <atomic>
#include <map>
#include <random>
#include <utility>

#include <nlohmann/json.hpp>

#include "engine/archipelago/ApDataPackage.h"
#include "engine/archipelago/ApEndpoint.h"
#include "engine/archipelago/ApPackets.h"
#include "engine/archipelago/ApSessionData.h"

namespace gdl::archipelago::ap {
namespace {

using nlohmann::json;

constexpr int kFallbackAfterFailures = 3;
constexpr size_t kMaxGamesPerRequest = 3;
constexpr int kServerSlot = 0;

Version parseVersion(const json& value) {
    return Version{value.value("major", 0), value.value("minor", 0), value.value("build", 0)};
}

/** The slot-0 "Archipelago" server player plus every player the Connected packet lists. */
std::map<int, Player> parsePlayers(const json& connected) {
    std::map<int, Player> players;
    Player server;
    server.team = -1;
    server.slot = kServerSlot;
    server.name = "Archipelago";
    server.alias = "Archipelago";
    server.game = "__Server";
    players[kServerSlot] = server;

    const json slotInfo = connected.value("slot_info", json::object());
    for (const json& entry : connected.value("players", json::array())) {
        Player player;
        player.team = entry.value("team", 0);
        player.slot = entry.value("slot", -1);
        player.name = entry.value("name", std::string{});
        player.alias = entry.value("alias", std::string{});
        const auto info = slotInfo.find(std::to_string(player.slot));
        if (info != slotInfo.end() && info->is_object()) {
            player.game = info->value("game", std::string{});
        }
        players[player.slot] = player;
    }
    return players;
}

Player playerIn(const SessionSnapshot& snapshot, int slot) {
    const auto found = snapshot.players.find(slot);
    if (found != snapshot.players.end()) {
        return found->second;
    }
    Player unknown;
    unknown.slot = slot;
    return unknown;
}

} // namespace

struct Session::Impl {
    std::unique_ptr<Transport> transport;
    DataPackage dataPackage;
    SessionData data;
    Callbacks callbacks;
    std::map<std::string, std::function<void(const std::string&)>> slotHandlers;
    ConnectionInfo info;
    Endpoint endpoint;
    bool configured = false;
    bool secure = true;           // the scheme currently in use
    bool secureSucceeded = false; // a wss connection authenticated in this session
    bool handshaking = false;     // between Connected and Authenticated
    int failedAttempts = 0;
    std::vector<std::string> pendingGames;
    std::vector<std::string> lastBatch;
    std::atomic<bool> stopping{false};

    Impl(std::unique_ptr<Transport> t, std::filesystem::path dir)
        : transport(std::move(t)), dataPackage(std::move(dir)) {}

    void log(const std::string& message) const {
        if (callbacks.onLog) {
            callbacks.onLog(message);
        }
    }

    bool send(const std::string& packet) {
        if (transport->send(packet)) {
            return true;
        }
        log("Not connected. Send will fail.");
        return false;
    }

    void dispatch(const json& packet);
    void onRoomInfo(const json& packet);
    void onConnected(const json& packet);
    void onConnectionRefused(const json& packet);
    void onDataPackage(const json& packet);
    void onReceivedItems(const json& packet);
    void onLocationInfo(const json& packet);
    void onRoomUpdate(const json& packet);
    void onPrintJson(const json& packet);

    void deliverSlotData(const json& slotData);
    void beginDataPackages();
    void advanceHandshake();
    void finishHandshake();

    ItemTransfer makeTransfer(const SessionSnapshot& snapshot, int64_t itemId, int64_t locationId,
                              int senderSlot, int receiverSlot, int flags) const;
};

void Session::Impl::dispatch(const json& packet) {
    using Handler = void (Session::Impl::*)(const json&);
    static const std::map<std::string, Handler> kHandlers = {
        {"RoomInfo", &Session::Impl::onRoomInfo},
        {"Connected", &Session::Impl::onConnected},
        {"ConnectionRefused", &Session::Impl::onConnectionRefused},
        {"DataPackage", &Session::Impl::onDataPackage},
        {"ReceivedItems", &Session::Impl::onReceivedItems},
        {"LocationInfo", &Session::Impl::onLocationInfo},
        {"RoomUpdate", &Session::Impl::onRoomUpdate},
        {"PrintJSON", &Session::Impl::onPrintJson},
    };
    const auto handler = kHandlers.find(packet.at("cmd").get<std::string>());
    if (handler != kHandlers.end()) {
        (this->*handler->second)(packet);
    }
}

void Session::Impl::onRoomInfo(const json& packet) {
    RoomInfo room;
    room.version = parseVersion(packet.value("version", json::object()));
    room.generatorVersion = parseVersion(packet.value("generator_version", json::object()));
    room.tags = packet.value("tags", std::vector<std::string>{});
    room.passwordRequired = packet.value("password", false);
    room.permissions = packet.value("permissions", std::map<std::string, int>{});
    room.hintCost = packet.value("hint_cost", 0);
    room.locationCheckPoints = packet.value("location_check_points", 0);
    room.datapackageChecksums =
        packet.value("datapackage_checksums", std::map<std::string, std::string>{});
    room.games = packet.value("games", std::vector<std::string>{});
    if (room.games.empty()) {
        for (const auto& [game, checksum] : room.datapackageChecksums) {
            room.games.push_back(game);
        }
    }
    room.seedName = packet.value("seed_name", std::string{});
    room.time = packet.value("time", 0.0);

    const bool authenticated = data.update([&](SessionSnapshot& s) {
        s.roomInfo = room;
        s.hasRoomInfo = true;
        return s.authenticated;
    });
    if (authenticated) {
        return; // already connected on this socket
    }

    std::mt19937_64 random{std::random_device{}()};
    ConnectParams params;
    params.game = info.game;
    params.slotName = info.slotName;
    params.password = info.password;
    params.uuid = std::to_string(random());
    send(connectPacket(params));
}

void Session::Impl::onConnected(const json& packet) {
    const int slot = packet.at("slot").get<int>();
    const auto checked = packet.value("checked_locations", std::vector<int64_t>{});
    const auto missing = packet.value("missing_locations", std::vector<int64_t>{});
    std::map<int, Player> players = parsePlayers(packet);
    const auto self = players.find(slot);
    if (self != players.end() && self->second.game.empty()) {
        self->second.game = info.game;
    }
    json slotData = packet.value("slot_data", json::object());
    if (!slotData.is_object()) {
        slotData = json::object();
    }

    // Everything from the previous connection goes; the slot is set before the item-clear
    // callback runs so the client can read it from there.
    data.update([&](SessionSnapshot& s) {
        s.authenticated = false;
        s.slot = slot;
        s.team = packet.value("team", 0);
        s.players = std::move(players);
        s.checkedLocations = std::set<int64_t>(checked.begin(), checked.end());
        s.missingLocations = std::set<int64_t>(missing.begin(), missing.end());
        s.slotDataJson = slotData.dump();
        s.receivedItems.clear();
        s.transfers.clear();
        s.scouted.clear();
    });

    if (callbacks.onItemsCleared) {
        callbacks.onItemsCleared();
    }
    if (callbacks.onLocationChecked) {
        for (const int64_t id : checked) {
            callbacks.onLocationChecked(id);
        }
    }
    deliverSlotData(slotData);
    handshaking = true;
    beginDataPackages();
}

void Session::Impl::deliverSlotData(const json& slotData) {
    for (const auto& [key, value] : slotData.items()) {
        const auto handler = slotHandlers.find(key);
        if (handler == slotHandlers.end()) {
            log("Unmapped slot data key '" + key + "'");
            continue;
        }
        try {
            handler->second(value.dump());
        } catch (const std::exception& e) {
            // One bad option must not stop the handshake (Authenticated would never come).
            log("Slot data handler for '" + key + "' failed: " + e.what());
        }
    }
}
void Session::Impl::beginDataPackages() {
    pendingGames.clear();
    lastBatch.clear();
    const auto checksums =
        data.read([](const SessionSnapshot& s) { return s.roomInfo.datapackageChecksums; });
    for (const auto& [game, checksum] : checksums) {
        if (!dataPackage.loadFromCache(game, checksum)) {
            pendingGames.push_back(game);
        }
    }
    advanceHandshake();
}

void Session::Impl::advanceHandshake() {
    if (pendingGames.empty()) {
        finishHandshake();
        return;
    }
    const size_t count = std::min(kMaxGamesPerRequest, pendingGames.size());
    lastBatch.assign(pendingGames.begin(), pendingGames.begin() + static_cast<long>(count));
    send(getDataPackagePacket(lastBatch));
}

void Session::Impl::finishHandshake() {
    handshaking = false;
    send(syncPacket());
    data.update([](SessionSnapshot& s) {
        s.authenticated = true;
        s.refused = false;
        s.refusalReasons.clear();
    });
    if (secure) {
        secureSucceeded = true;
    }
    log("Authenticated");
}

void Session::Impl::onDataPackage(const json& packet) {
    if (!handshaking) {
        return;
    }
    json games;
    if (const auto dataIt = packet.find("data"); dataIt != packet.end() && dataIt->is_object()) {
        games = dataIt->value("games", json());
    }
    if (!games.is_object()) {
        log("Ignoring a DataPackage without a games object; names for this batch stay empty");
    } else {
        for (const auto& [game, package] : games.items()) {
            if (!package.is_object()) {
                log("Ignoring a malformed data package for " + game);
                continue;
            }
            try {
                dataPackage.ingest(game, package, true);
                log("Game cache updated for " + game);
            } catch (const std::exception& e) {
                log("Ignoring a malformed data package for " + game + ": " + e.what());
            }
            std::erase(pendingGames, game);
        }
    }
    for (const std::string& game : lastBatch) {
        std::erase(pendingGames, game); // asked for but not returned: names stay empty
    }
    lastBatch.clear();
    advanceHandshake();
}

void Session::Impl::onConnectionRefused(const json& packet) {
    const auto errors = packet.value("errors", std::vector<std::string>{});
    handshaking = false;
    data.update([&](SessionSnapshot& s) {
        s.authenticated = false;
        s.refused = true;
        s.refusalReasons = errors;
    });
    log("Archipelago server refused the connection. Check password, name and address.");
}

ItemTransfer Session::Impl::makeTransfer(const SessionSnapshot& snapshot, int64_t itemId,
                                         int64_t locationId, int senderSlot, int receiverSlot,
                                         int flags) const {
    ItemTransfer transfer;
    transfer.itemId = itemId;
    transfer.locationId = locationId;
    transfer.flags = flags;
    transfer.sender = playerIn(snapshot, senderSlot);
    transfer.receiver = playerIn(snapshot, receiverSlot);
    // An item belongs to the receiver's game; a location belongs to the sender's game.
    transfer.itemName = dataPackage.itemName(transfer.receiver.game, itemId);
    transfer.locationName = dataPackage.locationName(transfer.sender.game, locationId);
    if (senderSlot != snapshot.slot) {
        transfer.direction = TransferDirection::Received;
    } else {
        transfer.direction =
            receiverSlot == snapshot.slot ? TransferDirection::Own : TransferDirection::Sent;
    }
    return transfer;
}

void Session::Impl::onReceivedItems(const json& packet) {
    const int index = packet.at("index").get<int>();
    const json& items = packet.at("items");
    if (index < 0) {
        log("Ignoring ReceivedItems with a negative index");
        return;
    }
    const bool notify = index != 0;
    // Read every entry before storing any, so a malformed entry rejects the whole packet and the
    // items before it are not stored without being delivered.
    struct Entry {
        int64_t item;
        int64_t location;
        int player;
        int flags;
    };
    std::vector<Entry> entries;
    entries.reserve(items.size());
    for (const json& item : items) {
        entries.push_back({item.at("item").get<int64_t>(), item.at("location").get<int64_t>(),
                           item.at("player").get<int>(), item.value("flags", 0)});
    }

    std::vector<ItemTransfer> delivered;
    bool gap = false;
    data.update([&](SessionSnapshot& s) {
        for (size_t offset = 0; offset < entries.size(); ++offset) {
            const size_t position = static_cast<size_t>(index) + offset;
            if (position < s.receivedItems.size()) {
                continue; // already delivered on this connection
            }
            if (position > s.receivedItems.size()) {
                gap = true;
                return;
            }
            const Entry& entry = entries[offset];
            ItemTransfer transfer =
                makeTransfer(s, entry.item, entry.location, entry.player, s.slot, entry.flags);
            transfer.index = static_cast<int>(position);
            s.receivedItems.push_back(transfer);
            s.transfers.push_back(transfer);
            delivered.push_back(std::move(transfer));
        }
    });

    if (gap) {
        log("ReceivedItems skipped ahead of the item list; asking the server to sync");
        send(syncPacket());
    }
    if (callbacks.onItemReceived) {
        for (const ItemTransfer& transfer : delivered) {
            callbacks.onItemReceived(transfer, notify);
        }
    }
}

void Session::Impl::onLocationInfo(const json& packet) {
    std::vector<ScoutedLocation> found;
    data.update([&](SessionSnapshot& s) {
        for (const json& entry : packet.at("locations")) {
            ScoutedLocation location;
            location.locationId = entry.at("location").get<int64_t>();
            location.itemId = entry.at("item").get<int64_t>();
            location.flags = entry.value("flags", 0);
            location.receiver = playerIn(s, entry.at("player").get<int>());
            location.owner = playerIn(s, s.slot);
            location.itemName = dataPackage.itemName(location.receiver.game, location.itemId);
            location.locationName =
                dataPackage.locationName(location.owner.game, location.locationId);
            s.scouted[location.locationId] = location;
            found.push_back(std::move(location));
        }
    });
    if (callbacks.onLocationInfo) {
        callbacks.onLocationInfo(found);
    } else {
        log("Received LocationInfo but no handler registered!");
    }
}

void Session::Impl::onRoomUpdate(const json& packet) {
    const auto checked = packet.value("checked_locations", std::vector<int64_t>{});
    data.update([&](SessionSnapshot& s) {
        s.checkedLocations.insert(checked.begin(), checked.end());
        for (const json& entry : packet.value("players", json::array())) {
            const auto player = s.players.find(entry.value("slot", -1));
            if (player != s.players.end()) {
                player->second.alias = entry.value("alias", player->second.alias);
            }
        }
    });
    if (callbacks.onLocationChecked) {
        for (const int64_t id : checked) {
            callbacks.onLocationChecked(id);
        }
    }
}

void Session::Impl::onPrintJson(const json& packet) {
    const std::string type = packet.value("type", std::string{});
    if (type != "ItemSend" && type != "ItemCheat") {
        return;
    }
    const json& item = packet.at("item");
    const int receiving = packet.at("receiving").get<int>();
    const int sender = item.at("player").get<int>();
    data.update([&](SessionSnapshot& s) {
        // Items for us arrive through ReceivedItems; items between other players are not ours.
        if (receiving == s.slot || sender != s.slot) {
            return;
        }
        s.transfers.push_back(makeTransfer(s, item.at("item").get<int64_t>(),
                                           item.at("location").get<int64_t>(), sender, receiving,
                                           item.value("flags", 0)));
    });
}

Session::Session(std::unique_ptr<Transport> transport, std::filesystem::path dataPackageDir)
    : m_impl(std::make_unique<Impl>(std::move(transport), std::move(dataPackageDir))) {
    Transport::Handlers handlers;
    handlers.onOpen = [this] { handleOpen(); };
    handlers.onMessage = [this](const std::string& text) { handleMessage(text); };
    handlers.onClosed = [this] { handleClosed(); };
    m_impl->transport->setHandlers(std::move(handlers));
}

Session::~Session() {
    try {
        shutdown();
    } catch (...) { // NOLINT(bugprone-empty-catch): a destructor must not throw; the network
        // thread has been asked to stop either way.
    }
}

void Session::configure(const ConnectionInfo& info, Callbacks callbacks) {
    m_impl->info = info;
    m_impl->callbacks = std::move(callbacks);
    m_impl->endpoint = parseEndpoint(info.address);
    m_impl->secure = m_impl->endpoint.secure.value_or(true);
    m_impl->secureSucceeded = false;
    m_impl->handshaking = false;
    m_impl->failedAttempts = 0;
    m_impl->pendingGames.clear();
    m_impl->lastBatch.clear();
    m_impl->data.reset();
    m_impl->dataPackage.clear();
    m_impl->stopping = false;
    m_impl->transport->setUrl(endpointUrl(m_impl->endpoint, m_impl->secure));
    m_impl->configured = true;
    m_impl->log("Using server address: '" + m_impl->endpoint.hostPort + "'");
}

void Session::registerSlotData(std::string key, std::function<void(const std::string&)> handler) {
    m_impl->slotHandlers[std::move(key)] = std::move(handler);
}

void Session::start() {
    if (!m_impl->configured) {
        return;
    }
    m_impl->transport->start();
}

void Session::shutdown() {
    if (!m_impl->configured) {
        return;
    }
    m_impl->stopping = true;
    m_impl->transport->stop(); // joins the network thread: no handler runs after this
    m_impl->data.reset();
    m_impl->dataPackage.clear();
    m_impl->pendingGames.clear();
    m_impl->lastBatch.clear();
    m_impl->slotHandlers.clear();
    m_impl->callbacks = Callbacks{};
    m_impl->handshaking = false;
    m_impl->configured = false;
}

bool Session::isConfigured() const {
    return m_impl->configured;
}

ConnectionStatus Session::status() const {
    return m_impl->data.read([](const SessionSnapshot& s) { return s.status(); });
}

int Session::slot() const {
    return m_impl->data.read([](const SessionSnapshot& s) { return s.slot; });
}

SessionSnapshot Session::snapshot() const {
    return m_impl->data.snapshot();
}

std::optional<RoomInfo> Session::roomInfo() const {
    return m_impl->data.read([](const SessionSnapshot& s) -> std::optional<RoomInfo> {
        if (!s.hasRoomInfo) {
            return std::nullopt;
        }
        return s.roomInfo;
    });
}

std::vector<std::string> Session::refusalReasons() const {
    return m_impl->data.read([](const SessionSnapshot& s) { return s.refusalReasons; });
}

std::vector<ItemTransfer> Session::transfers() const {
    return m_impl->data.read([](const SessionSnapshot& s) { return s.transfers; });
}

std::vector<ItemTransfer> Session::transfers(TransferDirection direction) const {
    return m_impl->data.read([direction](const SessionSnapshot& s) {
        std::vector<ItemTransfer> matching;
        std::ranges::copy_if(
            s.transfers, std::back_inserter(matching),
            [direction](const ItemTransfer& t) { return t.direction == direction; });
        return matching;
    });
}

std::string Session::itemName(const std::string& game, int64_t id) const {
    return m_impl->dataPackage.itemName(game, id);
}

std::string Session::locationName(const std::string& game, int64_t id) const {
    return m_impl->dataPackage.locationName(game, id);
}

bool Session::sendLocationChecks(const std::set<int64_t>& locations) {
    return m_impl->send(locationChecksPacket(locations));
}

bool Session::sendLocationScouts(const std::set<int64_t>& locations, bool createAsHint) {
    return m_impl->send(locationScoutsPacket(locations, createAsHint));
}

bool Session::sendStoryComplete() {
    return m_impl->send(statusUpdatePacket(kClientGoal));
}

void Session::handleOpen() {
    if (m_impl->stopping) {
        return;
    }
    m_impl->failedAttempts = 0;
    m_impl->data.update([](SessionSnapshot& s) { s.socketOpen = true; });
    m_impl->log("Connected to Archipelago");
}

void Session::handleClosed() {
    if (m_impl->stopping) {
        return;
    }
    m_impl->handshaking = false;
    m_impl->data.update([](SessionSnapshot& s) {
        s.socketOpen = false;
        s.authenticated = false;
    });
    ++m_impl->failedAttempts;
    m_impl->log("Error connecting to Archipelago. Failed attempts: " +
                std::to_string(m_impl->failedAttempts));
    const bool mayFallBack = !m_impl->endpoint.secure.has_value() && m_impl->secure &&
                             !m_impl->secureSucceeded &&
                             m_impl->failedAttempts >= kFallbackAfterFailures;
    if (mayFallBack) {
        m_impl->secure = false;
        m_impl->transport->setUrl(endpointUrl(m_impl->endpoint, false));
        m_impl->log("SSL connection failed. Attempting unencrypted...");
    }
}

void Session::handleMessage(const std::string& text) {
    if (m_impl->stopping) {
        return;
    }
    const json packets = json::parse(text, nullptr, false);
    if (packets.is_discarded() || !packets.is_array()) {
        m_impl->log("Ignoring a packet that is not a JSON array");
        return;
    }
    for (const json& packet : packets) {
        try {
            m_impl->dispatch(packet);
        } catch (const std::exception& e) {
            m_impl->log(std::string("Skipped a malformed packet: ") + e.what());
        }
    }
}

} // namespace gdl::archipelago::ap
