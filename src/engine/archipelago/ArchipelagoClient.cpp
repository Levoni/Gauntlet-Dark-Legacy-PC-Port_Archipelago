#include "engine/archipelago/ArchipelagoClient.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cctype>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string_view>
#include <system_error>
#include <unordered_set>
#include <utility>

#include <nlohmann/json.hpp>

#include "engine/archipelago/ApIxTransport.h"
#include "engine/archipelago/ProgressionItems.h"
#include "engine/assets/WorldLayout.h"
#include "engine/core/Log.h"

namespace gdl::archipelago {

namespace {

// ItemInfo type values (see engine/assets/WorldLayout.h).
constexpr int32_t kTypePowerup = ItemInfo::kPowerup;
constexpr int32_t kTypePlacedEnemy = ItemInfo::kPlacedEnemy;

// ItemInfo subtype values. WorldLayout.h only names gold and runestone; the rest are the
// powerup subtypes observed in the retail world.json chest contents.
constexpr int32_t kSubDefault = 0; // placed enemies carry no subtype
constexpr int32_t kSubGold = ItemInfo::kGold;
constexpr int32_t kSubKey = 2;
constexpr int32_t kSubFood = 3;
constexpr int32_t kSubPotion = 4;
constexpr int32_t kSubWeaponPowerUp = 5;
constexpr int32_t kSubArmorPowerUp = 6;
constexpr int32_t kSubSpeed = 7;
constexpr int32_t kSubSpecialPowerUp = 9;
constexpr int32_t kSubRunestone = ItemInfo::kRunestone;
constexpr int32_t kSubLegend = 13; // legend (quest) items; the record's value is the realm
constexpr int32_t kSubScroll = 14;
constexpr int32_t kSubGargoyleKey = 16; // a piece for the tower's gargoyles; value is the kind
constexpr int32_t kSubTimeBomb = 44;
constexpr int32_t kSubNoEffect = 17; // the generic Archipelago model: taken, grants nothing

// Archipelago priorities, short names for the mapping table below.
constexpr ItemPriority kFiller = ItemPriority::Filler;
constexpr ItemPriority kUseful = ItemPriority::Useful;
constexpr ItemPriority kProgression = ItemPriority::Progression;
constexpr ItemPriority kTrap = ItemPriority::Trap;

// The process-wide state behind the static entry points.
struct ClientGlobals {
    std::atomic<ArchipelagoClient*> instance{nullptr}; // the active client, for the callbacks
    ArchipelagoClient* session = nullptr; // the leaked session client once session() has run
    std::function<std::unique_ptr<ap::Transport>()> transportFactory; // TEST ONLY, game thread
    std::filesystem::path dataPackageDirOverride;                     // TEST ONLY, game thread
    std::function<void(int64_t)> detectionObserver;                   // TEST ONLY, game thread
};

// Leaked like the session client (see session()): the network thread's callbacks may read it
// until the process exits, so it must outlive static destruction.
ClientGlobals& globals() {
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    static auto* const kState = new ClientGlobals();
    return *kState;
}

std::unique_ptr<ap::Transport> makeTransport() {
    if (globals().transportFactory) {
        return globals().transportFactory();
    }
    return std::make_unique<ap::IxTransport>();
}

// Where data packages are cached: the same folder the previous library used, so existing files stay
// valid.
std::filesystem::path dataPackageDir() {
    if (!globals().dataPackageDirOverride.empty()) {
        return globals().dataPackageDirOverride;
    }
    std::error_code ec;
    return std::filesystem::current_path(ec) / ".datapkg-cache";
}

// ASCII case-insensitive string equality.
bool equalsIgnoreCase(std::string_view a, std::string_view b) {
    return std::ranges::equal(a, b, [](unsigned char x, unsigned char y) {
        return std::tolower(x) == std::tolower(y);
    });
}

// Clears the active instance only if it is client.
void clearIfActive(ArchipelagoClient* client) {
    globals().instance.compare_exchange_strong(client, nullptr);
}

// Adds entry to ids when it is an integer location id; other entries are ignored.
void addLocationId(const nlohmann::json& entry, std::unordered_set<int64_t>& ids) {
    if (entry.is_number_integer()) {
        ids.insert(entry.get<int64_t>());
    }
}

// Parses the valid-locations slot data: either an object of location name -> id (what the
// world's get_valid_locations returns) or a plain array of ids. nullopt when the text is not
// JSON or is neither form, so the seed counts as having reported no valid locations.
std::optional<std::unordered_set<int64_t>> parseValidLocations(const std::string& json) {
    const nlohmann::json root = nlohmann::json::parse(json, nullptr, false);
    if (root.is_discarded() || !(root.is_object() || root.is_array())) {
        return std::nullopt;
    }
    std::unordered_set<int64_t> ids;
    for (const auto& entry : root) { // iterates the values of an object or an array
        addLocationId(entry, ids);
    }
    return ids;
}

// One generated location row, held in static storage. The map below is filled from these in a
// loop: a brace-initialized std::map would build every std::string pair as a stack temporary,
// which overflows the stack in unoptimized builds once the table holds a few thousand rows.
struct LocationRowInfo {
    std::string_view name;
    int64_t archipelagoId;
    int64_t localGameInstanceId;
    std::string_view level;
    int32_t minPlayers;
    std::string_view realm;
    int32_t type;
};
struct LocationRow {
    std::string_view key;
    LocationRowInfo info;
};

// Every location of every level (chests, barrels, runestones, legend items): Archipelago name,
// id, level-specific instance id, level code, minimum party size, realm and type. Generated from
// assets/unpacked by tools/archipelago/gen_archipelago_locations.py; ids are level index * 500 + the
// location's place in its level, so never reorder levels. Regenerate instead of editing by hand.
constexpr auto kLocationRows = std::to_array<LocationRow>({
#include "engine/archipelago/ArchipelagoLocations.inc"
});

std::map<std::string, LocationInfo> buildLocationMap() {
    std::map<std::string, LocationInfo> locations;
    for (const auto& [key, row] : kLocationRows) {
        locations.emplace(std::string(key),
                          LocationInfo{std::string(row.name), row.archipelagoId,
                                       row.localGameInstanceId, std::string(row.level),
                                       row.minPlayers, std::string(row.realm), row.type});
    }
    return locations;
}

const std::map<std::string, LocationInfo> kLocationNameToId = buildLocationMap();

// A slot data toggle: a JSON boolean, or an integer where non-zero is on (Archipelago serializes
// Toggle options as 0 or 1). nullopt when the text is neither.
std::optional<bool> parseToggle(const std::string& json) {
    const nlohmann::json root = nlohmann::json::parse(json, nullptr, false);
    if (root.is_boolean()) {
        return root.get<bool>();
    }
    if (root.is_number_integer()) {
        return root.get<int64_t>() != 0;
    }
    return std::nullopt;
}

// Constant map of Archipelago items with their game equivalents, keyed by the item name the
// server sends. Every entry is a real item record (ItemInfo.name) that can appear as chest
// contents in the retail LEVELS/*/world.json (runestones are the one exception: they are
// floor pickups, kept so the full set can be granted; legend items are likewise floor pickups
// that only the test level's item table carries).
//
// This table is data derived from assets/unpacked/LEVELS/*/world.json; do not edit rows
// without checking that source.
//
// IDs run sequentially from 1000, assigned in table order: grouped by category (gold, keys,
// food, potions, weapon, armor, speed and special power-ups, runestones, scroll, time bomb,
// placed enemies) and roughly alphabetical by record name within a category (not strictly).
// The order carries no meaning. Once assigned, an id is the item's identity: append new items
// with the next free id and never reuse or reorder ids.
//
// Only accessed through the static accessors getItemMapping() and getAllItemMappings().
// tools/archipelago/gen_archipelago_items.py and its test find this table by name.
// NOLINTNEXTLINE(readability-identifier-naming)
const std::map<std::string, ItemMapping> ITEM_NAME_TO_MAPPING = {
    // gold treasure (type 1, subtype 1)
    {"Gold Bar", {"Gold Bar", 1000, kTypePowerup, kSubGold, "TREAS_BAR1", kFiller}},
    {"Gold Bars", {"Gold Bars", 1001, kTypePowerup, kSubGold, "TREAS_BAR2", kFiller}},
    {"Gems", {"Gems", 1002, kTypePowerup, kSubGold, "TREAS_GEMS", kFiller}},
    {"Gold", {"Gold", 1003, kTypePowerup, kSubGold, "TREAS_GOLD", kFiller}},
    {"Gold and Gems", {"Gold and Gems", 1004, kTypePowerup, kSubGold, "TREAS_GOLDGEM", kFiller}},
    {"Gold and Silver", {"Gold and Silver", 1005, kTypePowerup, kSubGold, "TREAS_GOLDSIL", kFiller}},
    {"Junk", {"Junk", 1006, kTypePowerup, kSubGold, "TREAS_JUNK", kFiller}},
    {"Silver", {"Silver", 1007, kTypePowerup, kSubGold, "TREAS_SILVER", kFiller}},
    // keys (type 1, subtype 2)
    {"Key", {"Key", 1008, kTypePowerup, kSubKey, "KEY", kFiller}},
    {"Key Ring", {"Key Ring", 1009, kTypePowerup, kSubKey, "KEYRING", kFiller}},
    // food (type 1, subtype 3)
    {"Apple", {"Apple", 1010, kTypePowerup, kSubFood, "APPLE", kFiller}},
    {"Bad Meat", {"Bad Meat", 1011, kTypePowerup, kSubFood, "BADMEAT", kTrap}},
    {"Banana", {"Banana", 1012, kTypePowerup, kSubFood, "BANANNA", kFiller}},
    {"Cherry", {"Cherry", 1013, kTypePowerup, kSubFood, "CHERRY", kFiller}},
    {"Chicken", {"Chicken", 1014, kTypePowerup, kSubFood, "CHICKEN", kFiller}},
    {"Food Plate", {"Food Plate", 1015, kTypePowerup, kSubFood, "FOODPLATE", kFiller}},
    {"Rotten Apple", {"Rotten Apple", 1016, kTypePowerup, kSubFood, "GAPPLE", kTrap}},
    {"Ham", {"Ham", 1017, kTypePowerup, kSubFood, "HAM", kFiller}},
    {"Melon", {"Melon", 1018, kTypePowerup, kSubFood, "MELLON", kFiller}},
    {"Pineapple", {"Pineapple", 1019, kTypePowerup, kSubFood, "PINEAPPLE", kFiller}},
    {"Ribs", {"Ribs", 1020, kTypePowerup, kSubFood, "RIBS", kFiller}},
    {"Steak", {"Steak", 1021, kTypePowerup, kSubFood, "STEAK", kFiller}},
    // potions (type 1, subtype 4)
    {"Blue Potion", {"Blue Potion", 1022, kTypePowerup, kSubPotion, "POT_BLU", kFiller}},
    {"Green Potion", {"Green Potion", 1023, kTypePowerup, kSubPotion, "POT_GRE", kFiller}},
    {"Red Potion", {"Red Potion", 1024, kTypePowerup, kSubPotion, "POT_RED", kFiller}},
    {"Yellow Potion", {"Yellow Potion", 1025, kTypePowerup, kSubPotion, "POT_YEL", kFiller}},
    // weapon power-ups (type 1, subtype 5)
    {"Acid Power-Up", {"Acid Power-Up", 1026, kTypePowerup, kSubWeaponPowerUp, "ACIDICON", kUseful}},
    {"Electric Power-Up", {"Electric Power-Up", 1027, kTypePowerup, kSubWeaponPowerUp, "ELECICON", kUseful}},
    {"Fire Power-Up", {"Fire Power-Up", 1028, kTypePowerup, kSubWeaponPowerUp, "FIREICON", kUseful}},
    {"Hammer Power-Up", {"Hammer Power-Up", 1029, kTypePowerup, kSubWeaponPowerUp, "HAMMER_ICON", kUseful}},
    {"Lightning Power-Up", {"Lightning Power-Up", 1030, kTypePowerup, kSubWeaponPowerUp, "LIGHTICON", kUseful}},
    {"Five-Way Shot Power-Up", {"Five-Way Shot Power-Up", 1031, kTypePowerup, kSubWeaponPowerUp, "MULTI5ICON", kUseful}},
    {"Multi-Shot Power-Up", {"Multi-Shot Power-Up", 1032, kTypePowerup, kSubWeaponPowerUp, "MULTIICON", kUseful}},
    {"Rapid Fire Power-Up", {"Rapid Fire Power-Up", 1033, kTypePowerup, kSubWeaponPowerUp, "RAPIDFIRE", kUseful}},
    {"Reflect Shot Power-Up", {"Reflect Shot Power-Up", 1034, kTypePowerup, kSubWeaponPowerUp, "REFLECTICON", kUseful}},
    {"Crossbow Power-Up", {"Crossbow Power-Up", 1035, kTypePowerup, kSubWeaponPowerUp, "XBOWICON", kUseful}},
    // armor power-ups (type 1, subtype 6)
    {"Fire Shield", {"Fire Shield", 1036, kTypePowerup, kSubArmorPowerUp, "FW_SHLD_ICON", kUseful}},
    {"Gas Mask", {"Gas Mask", 1037, kTypePowerup, kSubArmorPowerUp, "GASMASK", kUseful}},
    {"Halo", {"Halo", 1038, kTypePowerup, kSubArmorPowerUp, "HALOICON", kUseful}},
    {"Gold Invulnerability", {"Gold Invulnerability", 1039, kTypePowerup, kSubArmorPowerUp, "INVULGICON", kUseful}},
    {"Invulnerability", {"Invulnerability", 1040, kTypePowerup, kSubArmorPowerUp, "INVULICON", kUseful}},
    {"Lightning Shield", {"Lightning Shield", 1041, kTypePowerup, kSubArmorPowerUp, "L_SHLD_ICON", kUseful}},
    {"Reflect Shield", {"Reflect Shield", 1042, kTypePowerup, kSubArmorPowerUp, "RF_SHLD_ICON", kUseful}},
    // speed power-up (type 1, subtype 7)
    {"Speed Boost", {"Speed Boost", 1043, kTypePowerup, kSubSpeed, "BOOSTICON", kUseful}},
    // special power-ups (type 1, subtype 9)
    {"Acid Breath", {"Acid Breath", 1044, kTypePowerup, kSubSpecialPowerUp, "BREATHEA_ICON", kUseful}},
    {"Electric Breath", {"Electric Breath", 1045, kTypePowerup, kSubSpecialPowerUp, "BREATHEE_ICON", kUseful}},
    {"Fire Breath", {"Fire Breath", 1046, kTypePowerup, kSubSpecialPowerUp, "BREATHEF_ICON", kUseful}},
    {"Growth Potion", {"Growth Potion", 1047, kTypePowerup, kSubSpecialPowerUp, "GROWPOT", kUseful}},
    {"Invisibility", {"Invisibility", 1048, kTypePowerup, kSubSpecialPowerUp, "INVISICON", kUseful}},
    {"Levitation", {"Levitation", 1049, kTypePowerup, kSubSpecialPowerUp, "LEVITICON", kUseful}},
    {"Phoenix", {"Phoenix", 1050, kTypePowerup, kSubSpecialPowerUp, "PHOENIX_ICON", kUseful}},
    {"Pojo Egg", {"Pojo Egg", 1051, kTypePowerup, kSubSpecialPowerUp, "POJOEGG", kUseful}},
    {"Shrink Potion", {"Shrink Potion", 1052, kTypePowerup, kSubSpecialPowerUp, "SHRINKPOT", kUseful}},
    {"Time Stop", {"Time Stop", 1053, kTypePowerup, kSubSpecialPowerUp, "TIMEICON", kUseful}},
    {"Turbo", {"Turbo", 1054, kTypePowerup, kSubSpecialPowerUp, "TURBOPUP", kUseful}},
    {"X-Ray", {"X-Ray", 1055, kTypePowerup, kSubSpecialPowerUp, "XRAYICON", kUseful}},
    // runestones (type 1, subtype 10); the letter is the realm group, the digit the rune within it
    {"Rune A1", {"Rune A1", 1056, kTypePowerup, kSubRunestone, "RUNEA1", kProgression}},
    {"Rune A2", {"Rune A2", 1057, kTypePowerup, kSubRunestone, "RUNEA2", kProgression}},
    {"Rune A3", {"Rune A3", 1058, kTypePowerup, kSubRunestone, "RUNEA3", kProgression}},
    {"Rune B1", {"Rune B1", 1059, kTypePowerup, kSubRunestone, "RUNEB1", kProgression}},
    {"Rune B2", {"Rune B2", 1060, kTypePowerup, kSubRunestone, "RUNEB2", kProgression}},
    {"Rune B3", {"Rune B3", 1061, kTypePowerup, kSubRunestone, "RUNEB3", kProgression}},
    {"Rune C1", {"Rune C1", 1062, kTypePowerup, kSubRunestone, "RUNEC1", kProgression}},
    {"Rune C2", {"Rune C2", 1063, kTypePowerup, kSubRunestone, "RUNEC2", kProgression}},
    {"Rune C3", {"Rune C3", 1064, kTypePowerup, kSubRunestone, "RUNEC3", kProgression}},
    {"Rune D1", {"Rune D1", 1065, kTypePowerup, kSubRunestone, "RUNED1", kProgression}},
    {"Rune D2", {"Rune D2", 1066, kTypePowerup, kSubRunestone, "RUNED2", kProgression}},
    {"Rune D3", {"Rune D3", 1067, kTypePowerup, kSubRunestone, "RUNED3", kProgression}},
    {"Rune E1", {"Rune E1", 1068, kTypePowerup, kSubRunestone, "RUNEE1", kProgression}},
    // scroll (type 1, subtype 14)
    {"Scroll", {"Scroll", 1069, kTypePowerup, kSubScroll, "SCROLL", kUseful}},
    // time bomb (type 1, subtype 44)
    {"Time Bomb", {"Time Bomb", 1070, kTypePowerup, kSubTimeBomb, "TIMEBOMB", kTrap}},
    // placed enemy released from a chest (type 4, subtype 0)
    {"Death", {"Death", 1071, kTypePlacedEnemy, kSubDefault, "DEATH", kTrap}},
    // legend items (type 1, subtype 13), one per realm that has one, in realm order; each
    // weakens that realm's boss. Floor pickups like runestones, so their art comes from the
    // realm's item archive (see ArchipelagoItemArt.cpp).
    {"Legend Scimitar", {"Legend Scimitar", 1072, kTypePowerup, kSubLegend, "QUEST_SWORD", kUseful}},
    {"Legend Ice Axe", {"Legend Ice Axe", 1073, kTypePowerup, kSubLegend, "QUEST_ICE", kUseful}},
    {"Legend Lamp", {"Legend Lamp", 1074, kTypePowerup, kSubLegend, "QUEST_LAMP", kUseful}},
    {"Legend Bellows", {"Legend Bellows", 1075, kTypePowerup, kSubLegend, "QUEST_BELLOWS", kUseful}},
    {"Legend Savior", {"Legend Savior", 1076, kTypePowerup, kSubLegend, "QUEST_SOUL", kUseful}},
    {"Legend Book", {"Legend Book", 1077, kTypePowerup, kSubLegend, "QUEST_BOOK", kUseful}},
    {"Legend Parchment", {"Legend Parchment", 1078, kTypePowerup, kSubLegend, "QUEST_PARCH", kUseful}},
    {"Legend Lantern", {"Legend Lantern", 1079, kTypePowerup, kSubLegend, "QUEST_SLAMP", kUseful}},
    {"Legend Javelin", {"Legend Javelin", 1080, kTypePowerup, kSubLegend, "QUEST_JAV", kUseful}},
    // gargoyle keys (type 1, subtype 16): one piece each toward the tower statue of that kind
    // (the serpent wants 12, the eagle 20, the lion 28). Their art is in POWERUPS.
    {"Serpent Gargoyle Key", {"Serpent Gargoyle Key", 1081, kTypePowerup, kSubGargoyleKey, "GARGSERP", kProgression}},
    {"Eagle Gargoyle Key", {"Eagle Gargoyle Key", 1082, kTypePowerup, kSubGargoyleKey, "GARGEAGL", kProgression}},
    {"Lion Gargoyle Key", {"Lion Gargoyle Key", 1083, kTypePowerup, kSubGargoyleKey, "GARGLION", kProgression}},
};

// The progression items, standing in as Apples until they get their own art. Kept apart from
// ITEM_NAME_TO_MAPPING (the chest-content items) so that table and its tests stay as they are.
std::map<std::string, ItemMapping> buildProgressionMappings() {
    std::map<std::string, ItemMapping> mappings;
    for (const ProgressionItem& item : progressionItems()) {
        mappings.emplace(item.name, ItemMapping{item.name, item.id, kTypePowerup, kSubFood, "APPLE",
                                                kProgression});
    }
    return mappings;
}

const std::map<std::string, ItemMapping> kProgressionItemMappings = buildProgressionMappings();

} // namespace

bool ArchipelagoClient::init(const std::string& gameName, const std::string& serverUrl,
                              const std::string& playerName, const std::string& password) {
    if (m_initialized) {
        log::warn("Archipelago: Client already initialized");
        return false;
    }

    globals().instance.store(this);

    try {
        // Connection details are recorded now; no socket opens until start().
        m_session = std::make_unique<ap::Session>(makeTransport(), dataPackageDir());

        ap::Callbacks callbacks;
        callbacks.onItemsCleared = [] { ArchipelagoClient::onItemClear(); };
        callbacks.onItemReceived = [](const ap::ItemTransfer& transfer, bool notify) {
            ArchipelagoClient::onItemReceived(transfer.itemId, notify, transfer.sender.slot);
        };
        callbacks.onLocationChecked = [](int64_t locationId) {
            ArchipelagoClient::onLocationChecked(locationId);
        };
        callbacks.onLocationInfo = [](const std::vector<ap::ScoutedLocation>& locations) {
            ArchipelagoClient::onLocationInfo(locations);
        };
        callbacks.onLog = [](const std::string& message) {
            log::trace("Archipelago: {}", message);
        };
        m_session->configure({serverUrl, gameName, playerName, password}, std::move(callbacks));

        // The seed's valid locations; the library applies slot data before reaching
        // Authenticated. Handlers are registered here because shutdown() clears them.
        m_session->registerSlotData(std::string(kValidLocationsKey),
                                    ArchipelagoClient::onValidLocations);
        for (const std::string_view key :
             {kLevelUnlockItemsKey, kRealmUnlockItemsKey, kShardRandomizationKey,
              kGargoyleKeyRandomizationKey, kLegendRandomizationKey, kBarrelRandomizationKey,
              kChestRandomizationKey}) {
            m_session->registerSlotData(std::string(key), optionHandler(key));
        }

        m_initialized = true;
        log::info("Archipelago: Client initialized for game '{}' on server '{}'", gameName,
                  serverUrl);
        return true;
    } catch (const std::exception& e) {
        log::error("Archipelago: Initialization failed with exception: {}", e.what());
        m_session.reset();
        clearIfActive(this);
        return false;
    }
}

bool ArchipelagoClient::start() {
    if (!m_initialized) {
        log::error("Archipelago: Client must be initialized before starting connection");
        return false;
    }

    if (m_connected) {
        log::warn("Archipelago: Client already connected");
        return true;
    }

    try {
        m_session->start();
        m_connected = true;
        m_debugMode = true;
        m_debugInfoPrinted = false;
        log::info("Archipelago: Connection started");
        return true;
    } catch (const std::exception& e) {
        log::error("Archipelago: Failed to start connection: {}", e.what());
        return false;
    }
}

void ArchipelagoClient::shutdown() {
    if (m_initialized) {
        try {
            m_session->shutdown(); // joins the network thread: no callback runs after this
            m_session.reset();
            log::info("Archipelago: Client shutdown");
        } catch (const std::exception& e) {
            log::warn("Archipelago: Exception during shutdown: {}", e.what());
        }
        m_initialized = false;
        m_connected = false;
        m_scoutsRequested.store(false);
        clearIfActive(this);
    }
    // After the session shut down the network thread is stopped, so nothing can refill the cache.
    // Runs even when never initialized (no library calls) so a reused client has no stale data.
    clearAssignments();
    m_progression.reset();
    m_deferredShards.store(0, std::memory_order_relaxed);
    m_received = ReceivedLedger{};
    m_ledgerLoaded = false;
    m_receiptsBound.store(false);
    {
        const std::scoped_lock lock(m_inboxMutex);
        m_inbox.clear();
        m_receiptCount = 0;
    }
}

void ArchipelagoClient::clearAssignments() {
    {
        const std::lock_guard<std::mutex> lock(m_assignmentsMutex);
        m_locationAssignments.clear();
    }
    storeValidLocations({}, false);
}

void ArchipelagoClient::storeValidLocations(std::unordered_set<int64_t> ids, bool received) {
    const std::scoped_lock lock(m_validMutex);
    m_validLocations = std::move(ids);
    m_validReceived = received;
}

bool ArchipelagoClient::validLocationsReceived() const {
    const std::scoped_lock lock(m_validMutex);
    return m_validReceived;
}

bool ArchipelagoClient::gargoyleKeyRandomization() const {
    return m_gargoyleKeyRandomization.load();
}

bool ArchipelagoClient::legendRandomization() const {
    return m_legendRandomization.load();
}

bool ArchipelagoClient::barrelRandomization() const {
    return m_barrelRandomization.load();
}

bool ArchipelagoClient::chestRandomization() const {
    return m_chestRandomization.load();
}

bool ArchipelagoClient::isValidLocation(int64_t locationId) const {
    const std::scoped_lock lock(m_validMutex);
    return m_validLocations.contains(locationId);
}

std::set<int64_t> ArchipelagoClient::scoutableLocationIds() const {
    std::set<int64_t> ids;
    const bool chestsOn = m_chestRandomization.load();
    const bool keysOn = m_gargoyleKeyRandomization.load();
    const bool legendsOn = m_legendRandomization.load();
    const bool barrelsOn = m_barrelRandomization.load();
    const std::scoped_lock lock(m_validMutex);
    for (const auto& [name, info] : kLocationNameToId) {
        const bool swappable =
            (chestsOn && info.type == kLocationTypeChest) || info.type == kLocationTypeRunestone ||
            (keysOn &&
             (info.type == kLocationTypeGargoyleKey || info.type == kLocationTypeGargoyleBoss)) ||
            (legendsOn && info.type == kLocationTypeLegend) ||
            (barrelsOn && info.type == kLocationTypeBarrel);
        if (swappable && m_validLocations.contains(info.archipelagoId)) {
            ids.insert(info.archipelagoId);
        }
    }
    return ids;
}

bool ArchipelagoClient::isInitialized() const {
    return m_initialized;
}

bool ArchipelagoClient::isConnected() const {
    if (!m_initialized) {
        return false;
    }
    const ap::ConnectionStatus status = m_session->status();
    return status == ap::ConnectionStatus::Connected ||
           status == ap::ConnectionStatus::Authenticated;
}

ArchipelagoClient::ConnectState ArchipelagoClient::connectState() const {
    if (m_connectStateOverride) {
        return *m_connectStateOverride;
    }
    if (!m_initialized) {
        return ConnectState::Idle;
    }
    switch (m_session->status()) {
    case ap::ConnectionStatus::Authenticated: return ConnectState::Ready;
    case ap::ConnectionStatus::ConnectionRefused: return ConnectState::Refused;
    default: return ConnectState::Connecting;
    }
}

int ArchipelagoClient::getPlayerId() const {
    if (!isConnected()) {
        return -1;
    }
    return m_session->slot();
}

std::optional<ap::SessionSnapshot> ArchipelagoClient::serverData() const {
    if (!m_session) {
        return std::nullopt;
    }
    return m_session->snapshot();
}

std::map<int, ap::Player> ArchipelagoClient::playerList() const {
    if (!m_session) {
        return {};
    }
    return m_session->snapshot().players;
}

std::vector<ap::ItemTransfer> ArchipelagoClient::itemTransfers() const {
    return m_session ? m_session->transfers() : std::vector<ap::ItemTransfer>{};
}

std::string ArchipelagoClient::itemName(const std::string& game, int64_t itemId) const {
    return m_session ? m_session->itemName(game, itemId) : std::string{};
}

std::string ArchipelagoClient::locationName(const std::string& game, int64_t locationId) const {
    return m_session ? m_session->locationName(game, locationId) : std::string{};
}

void ArchipelagoClient::sendLocationCheck(int64_t locationId) {
    if (!isConnected()) {
        log::warn("Archipelago: Cannot send location check - client not connected");
        return;
    }

    try {
        m_session->sendLocationChecks({locationId});
        log::trace("Archipelago: Sent location check for location {}", locationId);
    } catch (const std::exception& e) {
        log::error("Archipelago: Failed to send location check: {}", e.what());
    }
}

void ArchipelagoClient::noteLocalObtain(int64_t locationId) {
    const auto found = assignment(locationId);
    if (!found || found->player != ownSlot()) {
        return; // another player's item: nothing comes back to us
    }
    if (const ItemMapping* const mapping = getItemMapping(found->itemName)) {
        m_received.noteObtained(mapping->archipelagoId);
    }
}

void ArchipelagoClient::checkLocation(int64_t locationId, bool obtained) {
    if (!m_archipelagoModeSelected || connectState() != ConnectState::Ready ||
        !isValidLocation(locationId)) {
        return;
    }
    if (!m_checked.add(locationId)) {
        return; // already sent this session
    }
    if (obtained) {
        noteLocalObtain(locationId); // before the send: the echo can never beat its credit
    }
    if (m_sendObserver) {
        m_sendObserver(locationId);
        return;
    }
    sendLocationCheck(locationId);
}

void ArchipelagoClient::setSendObserverForTest(std::function<void(int64_t)> observer) {
    m_sendObserver = std::move(observer);
}

void ArchipelagoClient::bindCheckedSession(std::string seed, int slot) {
    m_received.bindSession(seed, slot);
    m_checked.bindSession(std::move(seed), slot);
    m_receiptsBound.store(true);
}

std::string ArchipelagoClient::checkedLocationsJson() const {
    return m_checked.toJson();
}

bool ArchipelagoClient::loadCheckedLocations(const std::string& json) {
    return m_checked.loadJson(json);
}

bool ArchipelagoClient::loadReceivedLedger(const std::string& json) {
    if (m_ledgerLoaded) {
        return false; // the in-memory ledger is newer than the file
    }
    m_ledgerLoaded = true;
    return !json.empty() && m_received.loadJson(json);
}

std::string ArchipelagoClient::receivedLedgerJson() const {
    return m_received.toJson();
}

void ArchipelagoClient::pumpReceipts() {
    if (!m_receiptsBound.load() || !m_ledgerLoaded) {
        return;
    }
    std::vector<Receipt> batch;
    {
        const std::scoped_lock lock(m_inboxMutex);
        batch.swap(m_inbox);
    }
    for (const Receipt& receipt : batch) {
        m_received.process(receipt);
    }
}

std::vector<PendingItem> ArchipelagoClient::takePendingItems() {
    return m_received.takePending();
}

const ItemMapping* ArchipelagoClient::findItemMappingById(int64_t itemId) {
    static const std::unordered_map<int64_t, const ItemMapping*> kById = [] {
        std::unordered_map<int64_t, const ItemMapping*> table;
        for (const auto& [name, mapping] : getAllItemMappings()) {
            table.emplace(mapping.archipelagoId, &mapping);
        }
        for (const auto& [name, mapping] : getProgressionItemMappings()) {
            table.emplace(mapping.archipelagoId, &mapping);
        }
        return table;
    }();
    const auto found = kById.find(itemId);
    return found == kById.end() ? nullptr : found->second;
}

bool ArchipelagoClient::connectedForGoal() const {
    if (m_connectStateOverride) {
        return *m_connectStateOverride == ConnectState::Ready;
    }
    return isConnected();
}

void ArchipelagoClient::completeStory() {
    if (!connectedForGoal()) {
        log::warn("Archipelago: Cannot complete story - client not connected");
        return;
    }

    if (m_goalObserver) {
        m_goalObserver();
        return;
    }

    if (!m_session) {
        // Ready through the test override only: there is no session to send through.
        log::warn("Archipelago: Cannot complete story - no server session");
        return;
    }
    try {
        m_session->sendStoryComplete();
        log::info("Archipelago: Story marked as complete");
    } catch (const std::exception& e) {
        log::error("Archipelago: Failed to mark story as complete: {}", e.what());
    }
}

std::string ArchipelagoClient::assignedItemName(int64_t locationId) const {
    const std::lock_guard<std::mutex> lock(m_assignmentsMutex);
    const auto it = m_locationAssignments.find(locationId);
    return it == m_locationAssignments.end() ? std::string{} : it->second.itemName;
}

std::optional<LocationAssignment> ArchipelagoClient::assignment(int64_t locationId) const {
    const std::lock_guard<std::mutex> lock(m_assignmentsMutex);
    const auto it = m_locationAssignments.find(locationId);
    if (it == m_locationAssignments.end()) {
        return std::nullopt;
    }
    return it->second;
}

int ArchipelagoClient::ownSlot() const {
    int slot = -1;
    if (m_ownSlotOverride) {
        slot = *m_ownSlotOverride;
    } else if (m_initialized && m_session->status() == ap::ConnectionStatus::Authenticated) {
        slot = m_session->slot();
    }
    return slot > 0 ? slot : -1; // slot 0 is not a real player slot
}

const ItemMapping* ArchipelagoClient::resolveOverride(const LocationInfo& location, int ownSlot,
                                                      bool logSkips) const {
    const auto found = assignment(location.archipelagoId);
    if (!found) {
        if (logSkips) {
            log::trace("Archipelago: {} kept vanilla (no assignment yet)", location.name);
        }
        return nullptr;
    }
    if (found->player != ownSlot) {
        if (logSkips) {
            log::trace("Archipelago: {} kept vanilla (other player's item)", location.name);
        }
        return nullptr;
    }
    const ItemMapping* const mapping = getItemMapping(found->itemName);
    if (mapping == nullptr && logSkips) {
        log::trace("Archipelago: {} kept vanilla (unknown item name '{}')", location.name,
                   found->itemName);
    }
    return mapping;
}

void ArchipelagoClient::applyChestOverrides(std::string_view levelName,
                                           const ChestOverrideFn& applyOne) {
    applyOverrides(levelName, kLocationTypeChest, "Chest", applyOne);
}

void ArchipelagoClient::applyRunestoneOverrides(std::string_view levelName,
                                                const ChestOverrideFn& applyOne) {
    applyOverrides(levelName, kLocationTypeRunestone, "Runestone", applyOne);
}

void ArchipelagoClient::applyGargoyleKeyOverrides(std::string_view levelName,
                                                  const ChestOverrideFn& applyOne) {
    applyOverrides(levelName, kLocationTypeGargoyleKey, "Gargoyle Key", applyOne);
}

void ArchipelagoClient::applyGargoyleBossOverrides(std::string_view levelName,
                                                   const ChestOverrideFn& applyOne) {
    applyOverrides(levelName, kLocationTypeGargoyleBoss, "Gargoyle Boss", applyOne);
}
void ArchipelagoClient::applyLegendOverrides(std::string_view levelName,
                                             const ChestOverrideFn& applyOne) {
    applyOverrides(levelName, kLocationTypeLegend, "Legend", applyOne);
}

void ArchipelagoClient::applyBarrelOverrides(std::string_view levelName,
                                             const ChestOverrideFn& applyOne) {
    applyOverrides(levelName, kLocationTypeBarrel, "Barrel", applyOne);
}

void ArchipelagoClient::applyOverrides(std::string_view levelName, int32_t type,
                                       std::string_view label, const ChestOverrideFn& applyOne) {
    if (!m_archipelagoModeSelected || !applyOne || levelName.empty()) {
        return;
    }
    pollScouts(); // last-chance trigger; no-op unless initialized and authenticated

    const int slot = ownSlot();
    if (slot < 0 && !m_loggedUnknownSlot) {
        m_loggedUnknownSlot = true;
        log::info("Archipelago: Own slot unknown; swapped items stay vanilla");
    }

    int applied = 0;
    int vanilla = 0;
    forEachLevelLocation(
        levelName, type, slot, true,
        [&](const std::string& name, const LocationInfo& location, const ItemMapping* item) {
            if (item != nullptr && applyOne(location.localGameInstanceId, *item)) {
                ++applied;
                return;
            }
            if (item != nullptr) {
                log::trace("Archipelago: {} kept vanilla (not in level)", name);
            }
            ++vanilla;
        });
    log::info("Archipelago: {} overrides applied={} vanilla={}", label, applied, vanilla);
}

void ArchipelagoClient::forEachLevelLocation(
    std::string_view levelName, int32_t type, int slot, bool logSkips,
    const std::function<void(const std::string&, const LocationInfo&, const ItemMapping*)>& visit)
    const {
    for (const auto& [name, location] : kLocationNameToId) {
        if (location.type != type) {
            continue; // another kind of location; barrels are not item-swapped yet
        }
        if (!equalsIgnoreCase(location.level, levelName)) {
            continue; // belongs to another level; not counted as vanilla
        }
        if (const std::string_view reason = swapBlockedReason(type, location); !reason.empty()) {
            if (logSkips) {
                log::trace("Archipelago: {} kept vanilla ({})", name, reason);
            }
            visit(name, location, nullptr);
            continue;
        }
        visit(name, location, slot < 0 ? nullptr : resolveOverride(location, slot, logSkips));
    }
}

std::vector<std::string> ArchipelagoClient::assignedRecordNames(std::string_view levelName) const {
    std::vector<std::string> names;
    const int slot = ownSlot();
    if (!m_archipelagoModeSelected || levelName.empty() || slot < 0) {
        return names;
    }
    // Silent: this pre-pass picks the art to load; the apply passes log the outcomes.
    for (const int32_t type :
         {kLocationTypeChest, kLocationTypeRunestone, kLocationTypeGargoyleKey,
          kLocationTypeGargoyleBoss, kLocationTypeLegend, kLocationTypeBarrel}) {
        forEachLevelLocation(levelName, type, slot, false,
                             [&](const std::string&, const LocationInfo&, const ItemMapping* item) {
                                 if (item != nullptr) {
                                     names.push_back(item->recordName);
                                 }
                             });
    }
    std::ranges::sort(names);
    names.erase(std::ranges::unique(names).begin(), names.end());
    return names;
}

const ItemMapping& ArchipelagoClient::genericItemMapping() {
    static const ItemMapping kMapping{"Archipelago Item", 0,      kTypePowerup, kSubNoEffect,
                                      "ARCHIPELAGO",      kFiller};
    return kMapping;
}

std::string_view ArchipelagoClient::swapBlockedReason(int32_t type,
                                                      const LocationInfo& location) const {
    const bool listed = isValidLocation(location.archipelagoId);
    switch (type) {
    case kLocationTypeChest:
        return m_chestRandomization.load() && listed ? "" : "chest not randomized";
    case kLocationTypeRunestone: return listed ? "" : "not in this seed";
    case kLocationTypeGargoyleKey:
    case kLocationTypeGargoyleBoss:
        return m_gargoyleKeyRandomization.load() && listed ? "" : "gargoyle key not randomized";
    case kLocationTypeLegend:
        return m_legendRandomization.load() && listed ? "" : "legend not randomized";
    case kLocationTypeBarrel:
        return m_barrelRandomization.load() && listed ? "" : "barrel not randomized";
    default: return {}; // not a gated type: resolved as before
    }
}

bool ArchipelagoClient::wantsGenericArt(const LocationInfo& location, int slot) const {
    const auto found = assignment(location.archipelagoId);
    if (!found) {
        return false; // no assignment yet: the location stays vanilla for this visit
    }
    if (found->player != slot) {
        return true; // another player's item, of any game
    }
    const ItemMapping* const mapping = getItemMapping(found->itemName);
    return mapping != nullptr && isFlagItem(mapping->archipelagoId);
}

void ArchipelagoClient::forEachGenericLocation(
    std::string_view levelName, int32_t type, int slot,
    const std::function<void(const std::string&, const LocationInfo&)>& visit) const {
    static constexpr std::array kSwapTypes{kLocationTypeChest,        kLocationTypeBarrel,
                                           kLocationTypeRunestone,    kLocationTypeGargoyleKey,
                                           kLocationTypeGargoyleBoss, kLocationTypeLegend};
    if (std::ranges::find(kSwapTypes, type) == kSwapTypes.end()) {
        return; // beat-level, crystal-type and mirror-shard checks are not physical spots
    }
    for (const auto& [name, location] : kLocationNameToId) {
        if (location.type == type && equalsIgnoreCase(location.level, levelName) &&
            swapBlockedReason(type, location).empty() && wantsGenericArt(location, slot)) {
            visit(name, location);
        }
    }
}

void ArchipelagoClient::applyGenericOverrides(std::string_view levelName, int32_t type,
                                              const ChestOverrideFn& applyOne) {
    const int slot = ownSlot();
    if (!m_archipelagoModeSelected || !applyOne || levelName.empty() || slot < 0) {
        return;
    }
    int applied = 0;
    forEachGenericLocation(levelName, type, slot,
                           [&](const std::string& name, const LocationInfo& location) {
                               if (applyOne(location.localGameInstanceId, genericItemMapping())) {
                                   ++applied;
                               } else {
                                   log::trace("Archipelago: {} kept vanilla (generic model not "
                                              "placed)",
                                              name);
                               }
                           });
    log::info("Archipelago: generic model overrides (location type {}) applied={}", type, applied);
}

bool ArchipelagoClient::hasGenericItems(std::string_view levelName) const {
    const int slot = ownSlot();
    if (!m_archipelagoModeSelected || levelName.empty() || slot < 0) {
        return false;
    }
    bool found = false;
    for (const int32_t type :
         {kLocationTypeChest, kLocationTypeRunestone, kLocationTypeGargoyleKey,
          kLocationTypeGargoyleBoss, kLocationTypeLegend, kLocationTypeBarrel}) {
        forEachGenericLocation(levelName, type, slot,
                               [&](const std::string&, const LocationInfo&) { found = true; });
    }
    return found;
}

void ArchipelagoClient::storeAssignments(const std::vector<ap::ScoutedLocation>& items) {
    const std::lock_guard<std::mutex> lock(m_assignmentsMutex);
    for (const auto& item : items) {
        m_locationAssignments[item.locationId] =
            LocationAssignment{item.itemName, item.receiver.slot, item.flags};
    }
}

void ArchipelagoClient::cacheAssignmentForTest(int64_t locationId, const std::string& itemName,
                                               int player, int flags) {
    const std::lock_guard<std::mutex> lock(m_assignmentsMutex);
    m_locationAssignments[locationId] = LocationAssignment{itemName, player, flags};
}

void ArchipelagoClient::ingestLocationInfoForTest(const std::vector<ap::ScoutedLocation>& items) {
    onLocationInfo(items);
}

bool ArchipelagoClient::requestChestLocationScouts() {
    if (!isConnected()) {
        log::trace("Archipelago: Cannot scout chest locations - client not connected");
        return false;
    }

    // Only ids the seed reported: the server raises on an unknown location and drops the request.
    const std::set<int64_t> locationIds = scoutableLocationIds();
    if (locationIds.empty()) {
        log::trace("Archipelago: No valid locations to scout");
        return false;
    }

    try {
        m_session->sendLocationScouts(locationIds, false); // scout only, do not create hints
        log::info("Archipelago: Requested scouts for {} chest, runestone, gargoyle key and legend "
                  "locations",
                  locationIds.size());
        return true;
    } catch (const std::exception& e) {
        log::error("Archipelago: Failed to request location scouts: {}", e.what());
        return false;
    }
}

void ArchipelagoClient::pollScouts() {
    if (!m_initialized || m_scoutsRequested.load()) {
        return;
    }
    // Authenticated is only reached once the data package is loaded, so item names resolve.
    if (m_session->status() != ap::ConnectionStatus::Authenticated) {
        return;
    }
    // Bind the dedupe set to this connection's session identity once, now that the seed and slot
    // are known. Reset per (re)connection in onItemClear(), mirroring m_scoutsRequested.
    if (!m_sessionBound.exchange(true)) {
        const std::optional<ap::RoomInfo> room = m_session->roomInfo();
        bindCheckedSession(room ? room->seedName : std::string{}, m_session->slot());
    }
    if (m_scoutsRequested.exchange(true)) {
        return;
    }
    // Slot data is applied before Authenticated, so nothing more arrives on this connection;
    // the flag stays set until a reconnect resets it.
    if (scoutableLocationIds().empty()) {
        log::warn("Archipelago: Seed reported no valid chest, runestone, gargoyle key or legend "
                  "locations (slot data '{}'); items stay vanilla",
                  kValidLocationsKey);
        return;
    }
    if (!requestChestLocationScouts()) {
        m_scoutsRequested.store(false); // not sent; retry on the next poll
    }
}

void ArchipelagoClient::onItemClear() {
    ArchipelagoClient* const self = globals().instance.load();
    if (self == nullptr) {
        return;
    }

    log::info("Archipelago: Item list cleared");
    // The library calls this first on every Connected packet, before slot data: forget the previous
    // connection's valid locations and let pollScouts() scout again once this one authenticates.
    // Cached assignments are kept; a reconnect stays on the same seed and slot.
    self->storeValidLocations({}, false);
    self->m_scoutsRequested.store(false);
    self->m_sessionBound.store(false);
    self->m_goalReported.store(false);
    // A shard earned while offline is never reported into a new seed (Spec FR-014), so the
    // deferred bits are dropped. Say so: the shard is lost unless the seed offers it again.
    if (const uint16_t dropped =
            self->m_deferredShards.exchange(0, std::memory_order_relaxed); dropped != 0) {
        log::warn("Archipelago: {} deferred mirror shard check(s) dropped by a new item list",
                  std::popcount(dropped));
    }
    // The server replays the whole item list from position one: restart the count and forget
    // receipts not yet pumped (they come again), and hold new ones until the session is rebound.
    self->m_receiptsBound.store(false);
    {
        const std::scoped_lock lock(self->m_inboxMutex);
        self->m_inbox.clear();
        self->m_receiptCount = 0;
    }
    // Every connection starts from a clean slate: options come back with the slot data and
    // the owned items are replayed one by one.
    self->m_progression.reset();
    self->m_gargoyleKeyRandomization.store(false);
    self->m_legendRandomization.store(false);
    self->m_barrelRandomization.store(false);
    self->m_chestRandomization.store(false);
}

void ArchipelagoClient::onItemReceived(int64_t itemId, bool notifyPlayer, int senderSlot) {
    ArchipelagoClient* const self = globals().instance.load();
    if (self == nullptr) {
        return;
    }
    {
        const std::scoped_lock lock(self->m_inboxMutex);
        self->m_inbox.push_back({itemId, ++self->m_receiptCount, senderSlot});
    }
    if (self->m_progression.addItem(itemId)) {
        log::info("Archipelago: Item received - ItemID: {}, Notify: {} (progression item owned)",
                  itemId, notifyPlayer);
    } else {
        log::info("Archipelago: Item received - ItemID: {}, Notify: {}", itemId, notifyPlayer);
    }
}

void ArchipelagoClient::onLocationChecked(int64_t locationId) {
    if (globals().instance.load() == nullptr) {
        return;
    }
    log::info("Archipelago: Location checked - LocationID: {}", locationId);
    // TODO: Implement game-specific location check logic
}

void ArchipelagoClient::onValidLocations(const std::string& json) {
    ArchipelagoClient* const self = globals().instance.load();
    if (self == nullptr) {
        return;
    }
    auto ids = parseValidLocations(json);
    if (!ids) {
        log::warn("Archipelago: Slot data '{}' is not a list of location ids; chest items stay "
                  "vanilla",
                  kValidLocationsKey);
        self->storeValidLocations({}, false);
        return;
    }
    log::info("Archipelago: Seed reported {} valid locations", ids->size());
    self->storeValidLocations(std::move(*ids), true);
}

void ArchipelagoClient::ingestValidLocationsForTest(const std::string& json) {
    onValidLocations(json);
}

void ArchipelagoClient::ingestItemClearForTest() {
    onItemClear();
}

void ArchipelagoClient::applyOption(ProgressionState::Option option, std::string_view key,
                                    const std::string& json) {
    ArchipelagoClient* const self = globals().instance.load();
    if (self == nullptr) {
        return;
    }
    const std::optional<bool> enabled = parseToggle(json);
    if (!enabled) {
        log::warn("Archipelago: Slot data '{}' is not a boolean or 0/1; treated as off", key);
    }
    const bool on = enabled.value_or(false);
    self->m_progression.setOption(option, on);
    log::info("Archipelago: Slot option '{}' is {}", key, on ? "on" : "off");
}

void ArchipelagoClient::onLevelUnlockOption(const std::string& json) {
    applyOption(ProgressionState::Option::LevelUnlocks, kLevelUnlockItemsKey, json);
}

void ArchipelagoClient::onRealmUnlockOption(const std::string& json) {
    applyOption(ProgressionState::Option::RealmUnlocks, kRealmUnlockItemsKey, json);
}

void ArchipelagoClient::onShardOption(const std::string& json) {
    applyOption(ProgressionState::Option::Shards, kShardRandomizationKey, json);
}

void ArchipelagoClient::onGargoyleKeyOption(const std::string& json) {
    ArchipelagoClient* const self = globals().instance.load();
    if (self == nullptr) {
        return;
    }
    const std::optional<bool> enabled = parseToggle(json);
    if (!enabled) {
        log::warn("Archipelago: Slot data '{}' is not a boolean or 0/1; treated as off",
                  kGargoyleKeyRandomizationKey);
    }
    const bool on = enabled.value_or(false);
    self->m_gargoyleKeyRandomization.store(on);
    log::info("Archipelago: Slot option '{}' is {}", kGargoyleKeyRandomizationKey,
              on ? "on" : "off");
}

void ArchipelagoClient::onLegendOption(const std::string& json) {
    ArchipelagoClient* const self = globals().instance.load();
    if (self == nullptr) {
        return;
    }
    const std::optional<bool> enabled = parseToggle(json);
    if (!enabled) {
        log::warn("Archipelago: Slot data '{}' is not a boolean or 0/1; treated as off",
                  kLegendRandomizationKey);
    }
    const bool on = enabled.value_or(false);
    self->m_legendRandomization.store(on);
    log::info("Archipelago: Slot option '{}' is {}", kLegendRandomizationKey, on ? "on" : "off");
}

void ArchipelagoClient::onBarrelOption(const std::string& json) {
    ArchipelagoClient* const self = globals().instance.load();
    if (self == nullptr) {
        return;
    }
    const std::optional<bool> enabled = parseToggle(json);
    if (!enabled) {
        log::warn("Archipelago: Slot data '{}' is not a boolean or 0/1; treated as off",
                  kBarrelRandomizationKey);
    }
    const bool on = enabled.value_or(false);
    self->m_barrelRandomization.store(on);
    log::info("Archipelago: Slot option '{}' is {}", kBarrelRandomizationKey, on ? "on" : "off");
}

void ArchipelagoClient::onChestOption(const std::string& json) {
    ArchipelagoClient* const self = globals().instance.load();
    if (self == nullptr) {
        return;
    }
    const std::optional<bool> enabled = parseToggle(json);
    if (!enabled) {
        log::warn("Archipelago: Slot data '{}' is not a boolean or 0/1; treated as off",
                  kChestRandomizationKey);
    }
    const bool on = enabled.value_or(false);
    self->m_chestRandomization.store(on);
    log::info("Archipelago: Slot option '{}' is {}", kChestRandomizationKey, on ? "on" : "off");
}

// The one place that maps a progression toggle's slot data key to its handler.
void (*ArchipelagoClient::optionHandler(std::string_view key))(const std::string&) {
    struct Entry {
        std::string_view key;
        void (*handler)(const std::string&);
    };
    static constexpr auto kTable = std::to_array<Entry>({
        {kLevelUnlockItemsKey, &ArchipelagoClient::onLevelUnlockOption},
        {kRealmUnlockItemsKey, &ArchipelagoClient::onRealmUnlockOption},
        {kShardRandomizationKey, &ArchipelagoClient::onShardOption},
        {kGargoyleKeyRandomizationKey, &ArchipelagoClient::onGargoyleKeyOption},
        {kLegendRandomizationKey, &ArchipelagoClient::onLegendOption},
        {kBarrelRandomizationKey, &ArchipelagoClient::onBarrelOption},
        {kChestRandomizationKey, &ArchipelagoClient::onChestOption},
    });
    for (const Entry& entry : kTable) {
        if (entry.key == key) {
            return entry.handler;
        }
    }
    return nullptr;
}

bool ArchipelagoClient::ingestSlotOptionForTest(std::string_view key, const std::string& json) {
    void (*const handler)(const std::string&) = optionHandler(key);
    if (handler == nullptr) {
        log::error("Archipelago: Unknown slot option key '{}'", key);
        return false;
    }
    handler(json);
    return true;
}

void ArchipelagoClient::ingestItemReceivedForTest(int64_t itemId, int senderSlot) {
    onItemReceived(itemId, false, senderSlot);
}

void ArchipelagoClient::onLocationInfo(const std::vector<ap::ScoutedLocation>& items) {
    ArchipelagoClient* const self = globals().instance.load();
    if (self == nullptr) {
        return;
    }

    self->storeAssignments(items);

    if (items.empty()) {
        log::info("Archipelago: No location info received");
        return;
    }

    log::info("Archipelago: Location info received (Count: {})", items.size());

    // Log has no debug level; trace is the verbose tier.
    for (const auto& item : items) {
        log::trace("Archipelago: Location {} (ID: {}) -> Item {} (ID: {}), Player {} (Slot: {}), "
                   "Flags: {}",
                   item.locationName, item.locationId, item.itemName, item.itemId,
                   item.receiver.alias, item.receiver.slot, item.flags);
    }
}

const ItemMapping* ArchipelagoClient::getItemMapping(const std::string& itemName) {
    const auto it = ITEM_NAME_TO_MAPPING.find(itemName);
    if (it != ITEM_NAME_TO_MAPPING.end()) {
        return &it->second;
    }
    const auto progression = kProgressionItemMappings.find(itemName);
    return progression == kProgressionItemMappings.end() ? nullptr : &progression->second;
}

const std::map<std::string, ItemMapping>& ArchipelagoClient::getAllItemMappings() {
    return ITEM_NAME_TO_MAPPING;
}

const std::map<std::string, ItemMapping>& ArchipelagoClient::getProgressionItemMappings() {
    return kProgressionItemMappings;
}

const LocationInfo* ArchipelagoClient::findLocationById(int64_t locationId) {
    const auto found = std::ranges::find_if(kLocationNameToId, [&](const auto& entry) {
        return entry.second.archipelagoId == locationId;
    });
    return found == kLocationNameToId.end() ? nullptr : &found->second;
}

ProgressionAccess ArchipelagoClient::progression() {
    const ArchipelagoClient* const client = globals().instance.load();
    if (client == nullptr || !client->m_archipelagoModeSelected) {
        return {};
    }
    ProgressionAccess items = client->m_progression.access();
    // An Archipelago session owns shard state for the whole party. The stamp comes from the mode
    // the player chose, not from a slot option, so an outage or a seed that publishes no options
    // cannot hand shard answers back to the character saves (Spec FR-002).
    items.active = true;
    return items;
}

std::optional<int64_t> ArchipelagoClient::detectLocation(int64_t locationId) const {
    const LocationInfo* const location = findLocationById(locationId);
    if (location == nullptr) {
        return std::nullopt;
    }
    if (!isValidLocation(locationId)) {
        log::trace("Archipelago: {} is not in this seed; not detected", location->name);
        return std::nullopt;
    }
    log::info("Archipelago: Location detected - {} (ID {})", location->name, locationId);
    if (globals().detectionObserver) {
        globals().detectionObserver(locationId);
    }
    return locationId;
}

void ArchipelagoClient::setDetectionObserverForTest(std::function<void(int64_t)> observer) {
    globals().detectionObserver = std::move(observer);
}

void ArchipelagoClient::setGoalObserverForTest(std::function<void()> observer) {
    m_goalObserver = std::move(observer);
}

std::optional<int32_t> ArchipelagoClient::notifyBossDefeated(int32_t bossType) {
    constexpr int32_t kLichBossType = 41; // the town realm's boss; the only goal boss for now
    ArchipelagoClient* const client = globals().instance.load();
    if (client == nullptr || !client->m_archipelagoModeSelected || bossType != kLichBossType) {
        return std::nullopt;
    }
    if (client->m_goalReported.load()) {
        return std::nullopt; // already reported this session
    }
    if (!client->connectedForGoal()) {
        return std::nullopt; // not connected: keep the one allowed report for later
    }
    client->completeStory();
    client->m_goalReported.store(true);
    return bossType;
}

std::optional<int64_t> ArchipelagoClient::notifyLevelBeaten(int32_t realmId, int32_t levelIndex) {
    ArchipelagoClient* const client = globals().instance.load();
    const LevelUnlockRow* const row = findLevelRow(realmId, levelIndex);
    if (client == nullptr || !client->m_archipelagoModeSelected || row == nullptr) {
        return std::nullopt;
    }
    const auto detected = client->detectLocation(row->beatLocationId);
    if (detected) {
        client->checkLocation(*detected);
    }
    return detected;
}

std::optional<int64_t> ArchipelagoClient::notifyCrystalTypeComplete(int32_t gate) {
    ArchipelagoClient* const client = globals().instance.load();
    const int64_t locationId = crystalLocationId(gate);
    if (client == nullptr || !client->m_archipelagoModeSelected || locationId == 0) {
        return std::nullopt;
    }
    const auto detected = client->detectLocation(locationId);
    if (detected) {
        client->checkLocation(*detected);
    }
    return detected;
}

bool ArchipelagoClient::grantShard(int32_t order) {
    ArchipelagoClient* const client = globals().instance.load();
    if (client == nullptr || !client->m_archipelagoModeSelected) {
        return false;
    }
    if (!client->m_progression.grantShard(order)) {
        return false;
    }
    log::info("Archipelago: Mirror shard granted by the game (order {})", order);
    return true;
}

std::optional<int64_t> ArchipelagoClient::notifyShardEarned(int32_t order) {
    ArchipelagoClient* const client = globals().instance.load();
    if (client == nullptr || !client->m_archipelagoModeSelected) {
        return std::nullopt;
    }
    const int64_t locationId = shardLocationId(order);
    if (locationId == 0) {
        return std::nullopt; // the tower and the battlefield have no mirror shard
    }
    if (!client->isValidLocation(locationId)) {
        grantShard(order); // the seed never offered this shard: the game keeps its own
        return std::nullopt;
    }
    if (client->connectState() != ConnectState::Ready) {
        // The seed does offer this location, so the shard must come back as an item. Report it
        // when the connection returns (Spec FR-008); granting it here would hand out an item the
        // server still owes.
        client->m_deferredShards.fetch_or(static_cast<uint16_t>(1U << order),
                                          std::memory_order_relaxed);
        log::info("Archipelago: Mirror shard check deferred until the connection is ready "
                  "(location {})",
                  locationId);
        return std::nullopt;
    }
    const auto detected = client->detectLocation(locationId);
    if (detected) {
        client->checkLocation(*detected);
    }
    return detected;
}

const LocationInfo* ArchipelagoClient::findLocation(std::string_view levelName,
                                                    int64_t instanceId) {
    const auto found = std::ranges::find_if(kLocationNameToId, [&](const auto& entry) {
        return entry.second.localGameInstanceId == instanceId &&
               equalsIgnoreCase(entry.second.level, levelName);
    });
    return found == kLocationNameToId.end() ? nullptr : &found->second;
}

void ArchipelagoClient::reportDeferredShards() {
    const uint16_t deferred = m_deferredShards.exchange(0, std::memory_order_relaxed);
    if (deferred == 0) {
        return;
    }
    if (connectState() != ConnectState::Ready) {
        m_deferredShards.fetch_or(deferred, std::memory_order_relaxed); // still offline
        return;
    }
    int reported = 0;
    for (int32_t order = 1; order <= kShardItemCount; ++order) {
        if ((deferred & static_cast<uint16_t>(1U << order)) == 0) {
            continue;
        }
        const auto detected = detectLocation(shardLocationId(order));
        if (!detected) {
            // No checkable location for this order on the current seed. The bit is dropped, not
            // re-queued: re-queueing would retry it every frame forever.
            log::warn("Archipelago: Deferred mirror shard {} has no checkable location on this "
                      "seed",
                      order);
            continue;
        }
        checkLocation(*detected);
        ++reported;
    }
    log::info("Archipelago: Deferred mirror shard checks resolved ({})", reported);
}

void ArchipelagoClient::updateDebugInfo() {
    if (!m_initialized) {
        return;
    }
    pollScouts();
    pumpReceipts();
    reportDeferredShards();
    if (m_debugInfoPrinted || m_session->status() != ap::ConnectionStatus::Authenticated) {
        return;
    }
    {
        const std::lock_guard<std::mutex> lock(m_assignmentsMutex);
        if (m_locationAssignments.empty()) {
            return; // scouts not answered yet
        }
    }
    m_debugInfoPrinted = true;
    for (const auto& [name, location] : kLocationNameToId) {
        if (const auto found = assignment(location.archipelagoId)) {
            log::info("Archipelago: {} -> {} (player {})", name, found->itemName, found->player);
        }
    }
}

void ArchipelagoClient::markActive() {
    globals().instance.store(this);
}

ArchipelagoClient& ArchipelagoClient::session() {
    // Deliberately leaked (see the header): the network thread's callbacks may touch the
    // client until the process exits, so it is never destroyed; shutdownSession() stops it.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    static auto* const kInstance = new ArchipelagoClient();
    globals().session = kInstance;
    kInstance->markActive();
    return *kInstance;
}

void ArchipelagoClient::shutdownSession() {
    if (globals().session != nullptr) {
        globals().session->shutdown();
    }
}

void ArchipelagoClient::setTransportFactoryForTest(
    std::function<std::unique_ptr<ap::Transport>()> factory) {
    globals().transportFactory = std::move(factory);
}

void ArchipelagoClient::setDataPackageDirForTest(std::filesystem::path dir) {
    globals().dataPackageDirOverride = std::move(dir);
}

void ArchipelagoClient::resetSessionForTest() {
    if (globals().session != nullptr) {
        globals().session->shutdown();
        globals().session->setArchipelagoModeSelected(false);
        globals().session->setConnectStateForTest(std::nullopt);
        clearIfActive(globals().session);
    }
}

ArchipelagoClient* ArchipelagoClient::current() {
    return globals().instance.load();
}

ArchipelagoClient::~ArchipelagoClient() {
    // Stop the network thread first so no callback can reach this object while it is destroyed.
    shutdown();
    clearIfActive(this);
}

} // namespace gdl::archipelago
