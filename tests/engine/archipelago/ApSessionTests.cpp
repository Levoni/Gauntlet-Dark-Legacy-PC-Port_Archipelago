#include <filesystem>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>
#include <nlohmann/json.hpp>

#include "engine/archipelago/ApSession.h"
#include "engine/archipelago/ApTestSupport.h"

using nlohmann::json;
namespace ap = gdl::archipelago::ap;
using ap::testing::connectedPacket;
using ap::testing::dataPackagePacket;
using ap::testing::FakeTransport;
using ap::testing::roomInfoPacket;
namespace fs = std::filesystem;

namespace {

constexpr const char* kChecksums = R"({"Gauntlet":"g1","Other":"o1"})";

/** A Session on a FakeTransport, with every callback recorded in order. */
struct Harness {
    FakeTransport* transport = nullptr;
    fs::path cacheDir;
    bool ownsCacheDir = false;
    std::unique_ptr<ap::Session> session;
    std::vector<std::string> events;
    std::vector<ap::ItemTransfer> items;
    std::vector<bool> notifies;
    std::vector<ap::ScoutedLocation> scouts;
    std::vector<std::string> logs;
    std::map<std::string, std::string> slotValues;

    explicit Harness(const std::string& address = "127.0.0.1:38281", fs::path dir = {})
        : ownsCacheDir(dir.empty()) {
        cacheDir = ownsCacheDir ? ap::testing::makeTempDir() : std::move(dir);
        auto fake = std::make_unique<FakeTransport>();
        transport = fake.get();
        session = std::make_unique<ap::Session>(std::move(fake), cacheDir);

        ap::Callbacks callbacks;
        callbacks.onItemsCleared = [this] { events.emplace_back("clear"); };
        callbacks.onItemReceived = [this](const ap::ItemTransfer& transfer, bool notify) {
            items.push_back(transfer);
            notifies.push_back(notify);
            events.push_back("item:" + std::to_string(transfer.itemId));
        };
        callbacks.onLocationChecked = [this](int64_t id) {
            events.push_back("checked:" + std::to_string(id));
        };
        callbacks.onLocationInfo = [this](const std::vector<ap::ScoutedLocation>& found) {
            scouts.insert(scouts.end(), found.begin(), found.end());
        };
        callbacks.onLog = [this](const std::string& message) { logs.push_back(message); };
        session->configure({address, "Gauntlet", "tester", ""}, std::move(callbacks));
        for (const std::string key : {"valid_locations", "chest_randomization"}) {
            // NOLINTNEXTLINE(bugprone-exception-escape): only a failed allocation throws here
            session->registerSlotData(key, [this, key](const std::string& value) {
                events.push_back("slot:" + key);
                slotValues[key] = value;
            });
        }
        session->start();
    }

    Harness(const Harness&) = delete;
    Harness& operator=(const Harness&) = delete;
    Harness(Harness&&) = delete;
    Harness& operator=(Harness&&) = delete;

    // NOLINTNEXTLINE(bugprone-exception-escape): only a failed allocation throws here
    ~Harness() {
        session.reset();
        if (ownsCacheDir) {
            std::error_code ec;
            fs::remove_all(cacheDir, ec);
        }
    }

    /** Connects with no data packages to fetch, so Authenticated follows Connected at once. */
    void handshakeWithoutPackages() {
        transport->openSocket();
        transport->receive(roomInfoPacket());
        transport->receive(connectedPacket());
    }

    /** Connects and loads both data packages from the (empty) cache via the server. */
    void handshakeWithPackages() {
        transport->openSocket();
        transport->receive(roomInfoPacket(kChecksums));
        transport->receive(connectedPacket());
        transport->receive(dataPackagePacket());
    }
};

} // namespace

TEST_CASE("RoomInfo makes the library send the Connect packet", "[archipelago][ap][session]") {
    const Harness h;
    CHECK(h.session->status() == ap::ConnectionStatus::Disconnected);
    h.transport->openSocket();
    CHECK(h.session->status() == ap::ConnectionStatus::Connected);
    h.transport->receive(roomInfoPacket());
    REQUIRE(h.transport->sent.size() == 1);
    const json connect = h.transport->sentJson(0);
    CHECK(connect["cmd"] == "Connect");
    CHECK(connect["game"] == "Gauntlet");
    CHECK(connect["name"] == "tester");
    CHECK(connect["password"].get<std::string>().empty());
    CHECK(connect["items_handling"] == 7);
    CHECK(connect["tags"].empty());
    CHECK(connect["uuid"].is_string());
    CHECK(connect["version"] ==
          json({{"major", 0}, {"minor", 5}, {"build", 1}, {"class", "Version"}}));
}

TEST_CASE("Connected delivers clear, checked locations, then slot data, then Sync",
          "[archipelago][ap][session]") {
    Harness h;
    h.handshakeWithoutPackages();
    // Slot data keys arrive in the JSON object's key order (alphabetical).
    CHECK(h.events == std::vector<std::string>{"clear", "checked:100", "slot:chest_randomization",
                                               "slot:valid_locations"});
    CHECK(h.slotValues["valid_locations"] == "[100,101]");
    CHECK(h.slotValues["chest_randomization"] == "1");
    REQUIRE(h.transport->sent.size() == 2);
    CHECK(h.transport->sentJson(1)["cmd"] == "Sync");
    CHECK(h.session->status() == ap::ConnectionStatus::Authenticated);
    CHECK(h.session->slot() == 2);
}

TEST_CASE("an unmapped slot data key is logged and skipped", "[archipelago][ap][session]") {
    Harness h;
    h.handshakeWithoutPackages();
    bool logged = false;
    for (const std::string& line : h.logs) {
        logged = logged || line.contains("Unmapped slot data key 'unused'");
    }
    CHECK(logged);
}

TEST_CASE("Authenticated waits for the data packages", "[archipelago][ap][session]") {
    const Harness h;
    h.transport->openSocket();
    h.transport->receive(roomInfoPacket(kChecksums));
    h.transport->receive(connectedPacket());
    CHECK(h.session->status() == ap::ConnectionStatus::Connected);
    REQUIRE(h.transport->sent.size() == 2);
    const json request = h.transport->sentJson(1);
    CHECK(request["cmd"] == "GetDataPackage");
    CHECK(request["games"] == json::array({"Gauntlet", "Other"}));

    h.transport->receive(dataPackagePacket());
    CHECK(h.session->status() == ap::ConnectionStatus::Authenticated);
    CHECK(h.transport->lastSentJson()["cmd"] == "Sync");
    CHECK(h.session->itemName("Gauntlet", 1010) == "Apple");
    CHECK(h.session->locationName("Other", 7000) == "Cave");
    CHECK(fs::exists(h.cacheDir / "Gauntlet-g1.json"));
    CHECK(fs::exists(h.cacheDir / "Other-o1.json"));
}

TEST_CASE("cached data packages are not requested again", "[archipelago][ap][session]") {
    Harness first;
    first.handshakeWithPackages();
    const Harness second("127.0.0.1:38281", first.cacheDir);
    second.transport->openSocket();
    second.transport->receive(roomInfoPacket(kChecksums));
    second.transport->receive(connectedPacket());
    CHECK(second.transport->sentJson(1)["cmd"] == "Sync");
    CHECK(second.session->status() == ap::ConnectionStatus::Authenticated);
    CHECK(second.session->itemName("Gauntlet", 1010) == "Apple");
}

TEST_CASE("data packages are requested at most three games at a time",
          "[archipelago][ap][session]") {
    const Harness h;
    h.transport->openSocket();
    h.transport->receive(roomInfoPacket(R"({"A":"1","B":"2","C":"3","D":"4"})"));
    h.transport->receive(connectedPacket());
    CHECK(h.transport->sentJson(1)["games"] == json::array({"A", "B", "C"}));

    const auto game = [](const char* checksum) {
        return json{{"checksum", checksum},
                    {"item_name_to_id", json::object()},
                    {"location_name_to_id", json::object()}};
    };
    const json first = {
        {"cmd", "DataPackage"},
        {"data", {{"games", {{"A", game("1")}, {"B", game("2")}, {"C", game("3")}}}}}};
    h.transport->receive(json::array({first}).dump());
    CHECK(h.transport->lastSentJson()["games"] == json::array({"D"}));
    CHECK(h.session->status() == ap::ConnectionStatus::Connected);

    const json second = {{"cmd", "DataPackage"}, {"data", {{"games", {{"D", game("4")}}}}}};
    h.transport->receive(json::array({second}).dump());
    CHECK(h.transport->lastSentJson()["cmd"] == "Sync");
    CHECK(h.session->status() == ap::ConnectionStatus::Authenticated);
}

TEST_CASE("a refused connection stores the reasons", "[archipelago][ap][session]") {
    const Harness h;
    h.transport->openSocket();
    h.transport->receive(roomInfoPacket());
    h.transport->receive(R"([{"cmd":"ConnectionRefused","errors":["InvalidPassword"]}])");
    CHECK(h.session->status() == ap::ConnectionStatus::ConnectionRefused);
    CHECK(h.session->refusalReasons() == std::vector<std::string>{"InvalidPassword"});
}

TEST_CASE("room info, players, location lists and slot data are stored",
          "[archipelago][ap][session]") {
    Harness h;
    h.handshakeWithPackages();
    const auto room = h.session->roomInfo();
    REQUIRE(room.has_value());
    CHECK(room->seedName == "SEED123");
    CHECK(room->hintCost == 10);
    CHECK(room->locationCheckPoints == 1);
    CHECK(room->version.minor == 5);
    CHECK(room->passwordRequired == false);
    CHECK(room->permissions.at("release") == 6);
    CHECK(room->games == std::vector<std::string>{"Gauntlet", "Other"});
    CHECK(room->datapackageChecksums.at("Gauntlet") == "g1");

    const ap::SessionSnapshot data = h.session->snapshot();
    CHECK(data.slot == 2);
    CHECK(data.team == 0);
    CHECK(data.players.size() == 3); // the server (slot 0) plus two players
    CHECK(data.players.at(1).name == "Alice");
    CHECK(data.players.at(1).game == "Other");
    CHECK(data.players.at(2).alias == "Tester");
    CHECK(data.checkedLocations == std::set<int64_t>{100});
    CHECK(data.missingLocations == std::set<int64_t>{300, 301});
    CHECK(json::parse(data.slotDataJson)["valid_locations"] == json::array({100, 101}));
}

TEST_CASE("a socket drop disconnects, and the next Connected resets the stored data",
          "[archipelago][ap][session]") {
    Harness h;
    h.handshakeWithPackages();
    h.transport->receive(
        R"([{"cmd":"ReceivedItems","index":0,"items":[{"item":1010,"location":100,"player":2,"flags":0}]}])");
    REQUIRE(h.session->snapshot().receivedItems.size() == 1);

    h.transport->drop();
    CHECK(h.session->status() == ap::ConnectionStatus::Disconnected);

    h.events.clear();
    h.transport->openSocket();
    h.transport->receive(roomInfoPacket(kChecksums));
    CHECK(h.transport->lastSentJson()["cmd"] == "Connect");
    h.transport->receive(connectedPacket());
    CHECK(h.events.front() == "clear");
    CHECK(h.session->snapshot().receivedItems.empty());
    CHECK(h.session->status() == ap::ConnectionStatus::Authenticated);
}

TEST_CASE("an address without a scheme falls back from wss to ws after three failures",
          "[archipelago][ap][session]") {
    const Harness h("example.org");
    CHECK(h.transport->urls.back() == "wss://example.org:38281");
    h.transport->drop();
    h.transport->drop();
    CHECK(h.transport->urls.back() == "wss://example.org:38281");
    h.transport->drop();
    CHECK(h.transport->urls.back() == "ws://example.org:38281");
}

TEST_CASE("an explicit scheme never falls back", "[archipelago][ap][session]") {
    const Harness h("wss://example.org:1");
    for (int i = 0; i < 6; ++i) {
        h.transport->drop();
    }
    CHECK(h.transport->urls.size() == 1);
    CHECK(h.transport->urls.back() == "wss://example.org:1");
}

TEST_CASE("a wss connection that authenticated is not downgraded", "[archipelago][ap][session]") {
    Harness h("example.org");
    h.handshakeWithoutPackages();
    for (int i = 0; i < 4; ++i) {
        h.transport->drop();
    }
    CHECK(h.transport->urls.back() == "wss://example.org:38281");
}

TEST_CASE("shutdown stops the transport, clears the data, and is safe to repeat",
          "[archipelago][ap][session]") {
    Harness h;
    h.handshakeWithoutPackages();
    h.session->shutdown();
    CHECK(h.transport->stopCount == 1);
    CHECK(h.session->status() == ap::ConnectionStatus::Disconnected);
    CHECK(h.session->slot() == -1);
    h.events.clear();
    h.transport->receive(connectedPacket()); // a late packet is ignored
    CHECK(h.events.empty());
    h.session->shutdown();
    CHECK(h.transport->stopCount == 1);
}

TEST_CASE("a session that was never configured can be shut down", "[archipelago][ap][session]") {
    ap::Session session(std::make_unique<FakeTransport>(), ap::testing::makeTempDir());
    session.shutdown();
    session.shutdown();
    CHECK(session.status() == ap::ConnectionStatus::Disconnected);
    CHECK(session.slot() == -1);
}

TEST_CASE("location checks, scouts and the goal reach the server in protocol form",
          "[archipelago][ap][session]") {
    Harness h;
    h.handshakeWithoutPackages();

    CHECK(h.session->sendLocationChecks({101, 100}));
    json packet = h.transport->lastSentJson();
    CHECK(packet["cmd"] == "LocationChecks");
    CHECK(packet["locations"] == json::array({100, 101}));

    CHECK(h.session->sendLocationScouts({100}, false));
    packet = h.transport->lastSentJson();
    CHECK(packet["cmd"] == "LocationScouts");
    CHECK(packet["create_as_hint"] == 0);

    CHECK(h.session->sendStoryComplete());
    packet = h.transport->lastSentJson();
    CHECK(packet["cmd"] == "StatusUpdate");
    CHECK(packet["status"] == 30);
}

TEST_CASE("sends fail and log while the socket is closed", "[archipelago][ap][session]") {
    Harness h;
    h.handshakeWithoutPackages();
    h.transport->drop();
    const size_t sentBefore = h.transport->sent.size();
    CHECK_FALSE(h.session->sendLocationChecks({100}));
    CHECK_FALSE(h.session->sendLocationScouts({100}, false));
    CHECK_FALSE(h.session->sendStoryComplete());
    CHECK(h.transport->sent.size() == sentBefore);
    CHECK(h.logs.back() == "Not connected. Send will fail.");
}

namespace {

constexpr const char* kReceivedFirst = R"([{"cmd":"ReceivedItems","index":0,"items":[)"
                                       R"({"item":1010,"location":100,"player":2,"flags":0},)"
                                       R"({"item":1008,"location":7000,"player":1,"flags":1}]}])";

} // namespace

TEST_CASE("received items name their sender and receiver", "[archipelago][ap][session]") {
    Harness h;
    h.handshakeWithPackages();
    h.events.clear();
    h.transport->receive(kReceivedFirst);

    REQUIRE(h.items.size() == 2);
    CHECK(h.events == std::vector<std::string>{"item:1010", "item:1008"});
    CHECK(h.notifies == std::vector<bool>{false, false}); // the initial replay

    const ap::ItemTransfer& own = h.items[0];
    CHECK(own.direction == ap::TransferDirection::Own);
    CHECK(own.itemName == "Apple");
    CHECK(own.locationName == "Chest 1");
    CHECK(own.sender.slot == 2);
    CHECK(own.sender.name == "tester");
    CHECK(own.receiver.slot == 2);
    CHECK(own.index == 0);

    const ap::ItemTransfer& fromAlice = h.items[1];
    CHECK(fromAlice.direction == ap::TransferDirection::Received);
    CHECK(fromAlice.itemName == "Key");      // named in our game (the receiver's)
    CHECK(fromAlice.locationName == "Cave"); // named in Alice's game (the sender's)
    CHECK(fromAlice.sender.slot == 1);
    CHECK(fromAlice.sender.name == "Alice");
    CHECK(fromAlice.sender.game == "Other");
    CHECK(fromAlice.receiver.name == "tester");
    CHECK(fromAlice.flags == 1);
    CHECK(fromAlice.index == 1);

    CHECK(h.session->snapshot().receivedItems.size() == 2);
    CHECK(h.session->transfers(ap::TransferDirection::Own).size() == 1);
    CHECK(h.session->transfers(ap::TransferDirection::Received).size() == 1);
}

TEST_CASE("a replayed item list is not delivered twice", "[archipelago][ap][session]") {
    Harness h;
    h.handshakeWithPackages();
    h.transport->receive(kReceivedFirst);
    h.transport->receive(kReceivedFirst); // the reply to Sync repeats the list
    CHECK(h.items.size() == 2);

    h.transport->receive(
        R"([{"cmd":"ReceivedItems","index":2,"items":[{"item":1010,"location":101,"player":1,"flags":0}]}])");
    REQUIRE(h.items.size() == 3);
    CHECK(h.notifies.back()); // a live item
    CHECK(h.items.back().index == 2);
}

TEST_CASE("a gap in the item list asks the server to sync again", "[archipelago][ap][session]") {
    Harness h;
    h.handshakeWithPackages();
    h.transport->receive(kReceivedFirst);
    h.transport->receive(
        R"([{"cmd":"ReceivedItems","index":9,"items":[{"item":1010,"location":101,"player":1,"flags":0}]}])");
    CHECK(h.items.size() == 2);
    CHECK(h.transport->lastSentJson()["cmd"] == "Sync");
}

TEST_CASE("after a reconnect the item list is delivered again", "[archipelago][ap][session]") {
    Harness h;
    h.handshakeWithPackages();
    h.transport->receive(kReceivedFirst);
    h.transport->drop();
    h.transport->openSocket();
    h.transport->receive(roomInfoPacket(kChecksums));
    h.transport->receive(connectedPacket());
    h.transport->receive(kReceivedFirst);
    CHECK(h.items.size() == 4);
}

TEST_CASE("an unknown sender slot or item id leaves names empty", "[archipelago][ap][session]") {
    Harness h;
    h.handshakeWithPackages();
    h.transport->receive(
        R"([{"cmd":"ReceivedItems","index":0,"items":[{"item":9999,"location":55,"player":9,"flags":0}]}])");
    REQUIRE(h.items.size() == 1);
    CHECK(h.items[0].sender.slot == 9);
    CHECK(h.items[0].sender.name.empty());
    CHECK(h.items[0].itemName.empty());
    CHECK(h.items[0].locationName.empty());
    CHECK(h.items[0].itemId == 9999);
    CHECK(h.items[0].direction == ap::TransferDirection::Received);
}

TEST_CASE("an item we send to another player is recorded with both ends",
          "[archipelago][ap][session]") {
    Harness h;
    h.handshakeWithPackages();
    h.transport->receive(R"([{"cmd":"PrintJSON","type":"ItemSend","data":[],"receiving":1,)"
                         R"("item":{"item":5000,"location":101,"player":2,"flags":1}}])");

    const auto sent = h.session->transfers(ap::TransferDirection::Sent);
    REQUIRE(sent.size() == 1);
    CHECK(sent[0].itemName == "Sword");       // named in the receiver's game
    CHECK(sent[0].locationName == "Chest 2"); // named in the sender's (our) game
    CHECK(sent[0].sender.slot == 2);
    CHECK(sent[0].sender.name == "tester");
    CHECK(sent[0].receiver.slot == 1);
    CHECK(sent[0].receiver.name == "Alice");
    CHECK(sent[0].receiver.game == "Other");
    CHECK(sent[0].flags == 1);
    CHECK(h.items.empty()); // not an item for us
}

TEST_CASE("item announcements that are not ours to record are ignored",
          "[archipelago][ap][session]") {
    Harness h;
    h.handshakeWithPackages();
    // Alice finds an item for us: it arrives through ReceivedItems, so the print is skipped.
    h.transport->receive(R"([{"cmd":"PrintJSON","type":"ItemSend","data":[],"receiving":2,)"
                         R"("item":{"item":1008,"location":7000,"player":1,"flags":0}}])");
    // Alice finds an item for herself.
    h.transport->receive(R"([{"cmd":"PrintJSON","type":"ItemSend","data":[],"receiving":1,)"
                         R"("item":{"item":5000,"location":7000,"player":1,"flags":0}}])");
    // Chat is not an item announcement.
    h.transport->receive(
        R"([{"cmd":"PrintJSON","type":"Chat","data":[],"message":"hi","slot":1}])");
    CHECK(h.session->transfers().empty());
}

TEST_CASE("scouted locations name the receiving player and the owner",
          "[archipelago][ap][session]") {
    Harness h;
    h.handshakeWithPackages();
    h.transport->receive(R"([{"cmd":"LocationInfo","locations":[)"
                         R"({"item":5000,"location":100,"player":1,"flags":2},)"
                         R"({"item":1010,"location":101,"player":2,"flags":0}]}])");

    REQUIRE(h.scouts.size() == 2);
    CHECK(h.scouts[0].itemName == "Sword");
    CHECK(h.scouts[0].locationName == "Chest 1");
    CHECK(h.scouts[0].receiver.name == "Alice");
    CHECK(h.scouts[0].owner.slot == 2);
    CHECK(h.scouts[0].flags == 2);
    CHECK(h.scouts[1].itemName == "Apple");
    CHECK(h.scouts[1].receiver.slot == 2);
    CHECK(h.session->snapshot().scouted.size() == 2);
    CHECK(h.session->transfers().empty()); // a scout is not a transfer
}

TEST_CASE("RoomUpdate reports newly checked locations and alias changes",
          "[archipelago][ap][session]") {
    Harness h;
    h.handshakeWithPackages();
    h.events.clear();
    h.transport->receive(R"([{"cmd":"RoomUpdate","checked_locations":[102,103],)"
                         R"("players":[{"team":0,"slot":1,"alias":"Al","name":"Alice"}]}])");
    CHECK(h.events == std::vector<std::string>{"checked:102", "checked:103"});
    const ap::SessionSnapshot data = h.session->snapshot();
    CHECK(data.checkedLocations.contains(102));
    CHECK(data.checkedLocations.contains(103));
    CHECK(data.players.at(1).alias == "Al");
    CHECK(data.players.at(1).name == "Alice");
}

TEST_CASE("malformed packets are skipped and the session keeps working",
          "[archipelago][ap][session]") {
    Harness h;
    h.handshakeWithPackages();
    h.transport->receive("this is not json");
    h.transport->receive(R"({"cmd":"Connected"})");       // not an array
    h.transport->receive(R"([{"cmd":5}])");               // wrong type
    h.transport->receive(R"([{"cmd":"ReceivedItems"}])"); // missing fields
    h.transport->receive(R"([{"cmd":"SomethingNew"}])");  // unknown command
    h.transport->receive(R"([42])");                      // not an object
    CHECK(h.session->status() == ap::ConnectionStatus::Authenticated);
    CHECK(h.items.empty());

    h.transport->receive(kReceivedFirst);
    CHECK(h.items.size() == 2);
}

TEST_CASE("a malformed item rejects the whole ReceivedItems packet", "[archipelago][ap][session]") {
    Harness h;
    h.handshakeWithPackages();
    h.transport->receive(R"([{"cmd":"ReceivedItems","index":0,"items":[)"
                         R"({"item":1010,"location":100,"player":2,"flags":0},)"
                         R"({"item":"oops","location":7000,"player":1}]}])");
    CHECK(h.items.empty());
    CHECK(h.session->snapshot().receivedItems.empty());

    // The server's next replay delivers both items: nothing was half-stored.
    h.transport->receive(R"([{"cmd":"ReceivedItems","index":0,"items":[)"
                         R"({"item":1010,"location":100,"player":2,"flags":0},)"
                         R"({"item":1008,"location":7000,"player":1,"flags":1}]}])");
    CHECK(h.items.size() == 2);
}

TEST_CASE("a slot data handler that throws does not stop the handshake",
          "[archipelago][ap][session]") {
    Harness h;
    h.session->registerSlotData("valid_locations",
                                [](const std::string&) { throw std::runtime_error("bad option"); });
    h.handshakeWithoutPackages();
    CHECK(h.session->status() == ap::ConnectionStatus::Authenticated);
    CHECK(h.slotValues["chest_randomization"] == "1");
}

TEST_CASE("a malformed DataPackage reply still finishes the handshake",
          "[archipelago][ap][session]") {
    const Harness h;
    h.transport->openSocket();
    h.transport->receive(roomInfoPacket(kChecksums));
    h.transport->receive(connectedPacket());
    h.transport->receive(R"([{"cmd":"DataPackage","data":"not an object"}])");
    CHECK(h.session->status() == ap::ConnectionStatus::Authenticated);
    CHECK(h.transport->lastSentJson()["cmd"] == "Sync");
    CHECK(h.session->itemName("Gauntlet", 1010).empty());
}
