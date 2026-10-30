#include "engine/archipelago/ArchipelagoClient.h"

#include <Archipelago.h>
#include <algorithm>
#include <atomic>
#include <cctype>
#include <map>
#include <set>
#include <string_view>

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
constexpr int32_t kSubScroll = 14;
constexpr int32_t kSubTimeBomb = 44;

// Static instance for callback access
std::atomic<ArchipelagoClient*> g_instance{nullptr};

// The leaked session client once session() has run (game thread only).
ArchipelagoClient* g_session = nullptr;

// ASCII case-insensitive string equality.
bool equalsIgnoreCase(std::string_view a, std::string_view b) {
    return std::ranges::equal(a, b, [](unsigned char x, unsigned char y) {
        return std::tolower(x) == std::tolower(y);
    });
}

// Clears the active instance only if it is client.
void clearIfActive(ArchipelagoClient* client) {
    g_instance.compare_exchange_strong(client, nullptr);
}

// Constant map of Archipelago locations with their IDs, local game instance IDs and level.
// Instance ids repeat across levels; these 10 ids are all chests only in LEVELG1 (derived from
// assets/unpacked/LEVELS/*/world.json), so every location belongs to LEVELG1.
const std::map<std::string, LocationInfo> LOCATION_NAME_TO_ID = {
    {"Chest 1", {"Chest 1", 1, 31, "LEVELG1"}},
    {"Chest 2", {"Chest 2", 2, 34, "LEVELG1"}},
    {"Chest 3", {"Chest 3", 3, 36, "LEVELG1"}},
    {"Chest 4", {"Chest 4", 4, 42, "LEVELG1"}},
    {"Chest 5", {"Chest 5", 5, 43, "LEVELG1"}},
    {"Chest 6", {"Chest 6", 6, 44, "LEVELG1"}},
    {"Chest 7", {"Chest 7", 7, 45, "LEVELG1"}},
    {"Chest 8", {"Chest 8", 8, 459, "LEVELG1"}},
    {"Chest 9", {"Chest 9", 9, 460, "LEVELG1"}},
    {"Chest 10", {"Chest 10", 10, 462, "LEVELG1"}},
};

// Constant map of Archipelago items with their game equivalents, keyed by the item name the
// server sends. Every entry is a real item record (ItemInfo.name) that can appear as chest
// contents in the retail LEVELS/*/world.json (runestones are the one exception: they are
// floor pickups, kept so the full set can be granted).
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
const std::map<std::string, ItemMapping> ITEM_NAME_TO_MAPPING = {
    // gold treasure (type 1, subtype 1)
    {"Gold Bar", {"Gold Bar", 1000, kTypePowerup, kSubGold, "TREAS_BAR1"}},
    {"Gold Bars", {"Gold Bars", 1001, kTypePowerup, kSubGold, "TREAS_BAR2"}},
    {"Gems", {"Gems", 1002, kTypePowerup, kSubGold, "TREAS_GEMS"}},
    {"Gold", {"Gold", 1003, kTypePowerup, kSubGold, "TREAS_GOLD"}},
    {"Gold and Gems", {"Gold and Gems", 1004, kTypePowerup, kSubGold, "TREAS_GOLDGEM"}},
    {"Gold and Silver", {"Gold and Silver", 1005, kTypePowerup, kSubGold, "TREAS_GOLDSIL"}},
    {"Junk", {"Junk", 1006, kTypePowerup, kSubGold, "TREAS_JUNK"}},
    {"Silver", {"Silver", 1007, kTypePowerup, kSubGold, "TREAS_SILVER"}},
    // keys (type 1, subtype 2)
    {"Key", {"Key", 1008, kTypePowerup, kSubKey, "KEY"}},
    {"Key Ring", {"Key Ring", 1009, kTypePowerup, kSubKey, "KEYRING"}},
    // food (type 1, subtype 3)
    {"Apple", {"Apple", 1010, kTypePowerup, kSubFood, "APPLE"}},
    {"Bad Meat", {"Bad Meat", 1011, kTypePowerup, kSubFood, "BADMEAT"}},
    {"Banana", {"Banana", 1012, kTypePowerup, kSubFood, "BANANNA"}},
    {"Cherry", {"Cherry", 1013, kTypePowerup, kSubFood, "CHERRY"}},
    {"Chicken", {"Chicken", 1014, kTypePowerup, kSubFood, "CHICKEN"}},
    {"Food Plate", {"Food Plate", 1015, kTypePowerup, kSubFood, "FOODPLATE"}},
    {"Rotten Apple", {"Rotten Apple", 1016, kTypePowerup, kSubFood, "GAPPLE"}},
    {"Ham", {"Ham", 1017, kTypePowerup, kSubFood, "HAM"}},
    {"Melon", {"Melon", 1018, kTypePowerup, kSubFood, "MELLON"}},
    {"Pineapple", {"Pineapple", 1019, kTypePowerup, kSubFood, "PINEAPPLE"}},
    {"Ribs", {"Ribs", 1020, kTypePowerup, kSubFood, "RIBS"}},
    {"Steak", {"Steak", 1021, kTypePowerup, kSubFood, "STEAK"}},
    // potions (type 1, subtype 4)
    {"Blue Potion", {"Blue Potion", 1022, kTypePowerup, kSubPotion, "POT_BLU"}},
    {"Green Potion", {"Green Potion", 1023, kTypePowerup, kSubPotion, "POT_GRE"}},
    {"Red Potion", {"Red Potion", 1024, kTypePowerup, kSubPotion, "POT_RED"}},
    {"Yellow Potion", {"Yellow Potion", 1025, kTypePowerup, kSubPotion, "POT_YEL"}},
    // weapon power-ups (type 1, subtype 5)
    {"Acid Power-Up", {"Acid Power-Up", 1026, kTypePowerup, kSubWeaponPowerUp, "ACIDICON"}},
    {"Electric Power-Up", {"Electric Power-Up", 1027, kTypePowerup, kSubWeaponPowerUp, "ELECICON"}},
    {"Fire Power-Up", {"Fire Power-Up", 1028, kTypePowerup, kSubWeaponPowerUp, "FIREICON"}},
    {"Hammer Power-Up", {"Hammer Power-Up", 1029, kTypePowerup, kSubWeaponPowerUp, "HAMMER_ICON"}},
    {"Lightning Power-Up", {"Lightning Power-Up", 1030, kTypePowerup, kSubWeaponPowerUp, "LIGHTICON"}},
    {"Five-Way Shot Power-Up", {"Five-Way Shot Power-Up", 1031, kTypePowerup, kSubWeaponPowerUp, "MULTI5ICON"}},
    {"Multi-Shot Power-Up", {"Multi-Shot Power-Up", 1032, kTypePowerup, kSubWeaponPowerUp, "MULTIICON"}},
    {"Rapid Fire Power-Up", {"Rapid Fire Power-Up", 1033, kTypePowerup, kSubWeaponPowerUp, "RAPIDFIRE"}},
    {"Reflect Shot Power-Up", {"Reflect Shot Power-Up", 1034, kTypePowerup, kSubWeaponPowerUp, "REFLECTICON"}},
    {"Crossbow Power-Up", {"Crossbow Power-Up", 1035, kTypePowerup, kSubWeaponPowerUp, "XBOWICON"}},
    // armor power-ups (type 1, subtype 6)
    {"Fire Shield", {"Fire Shield", 1036, kTypePowerup, kSubArmorPowerUp, "FW_SHLD_ICON"}},
    {"Gas Mask", {"Gas Mask", 1037, kTypePowerup, kSubArmorPowerUp, "GASMASK"}},
    {"Halo", {"Halo", 1038, kTypePowerup, kSubArmorPowerUp, "HALOICON"}},
    {"Gold Invulnerability", {"Gold Invulnerability", 1039, kTypePowerup, kSubArmorPowerUp, "INVULGICON"}},
    {"Invulnerability", {"Invulnerability", 1040, kTypePowerup, kSubArmorPowerUp, "INVULICON"}},
    {"Lightning Shield", {"Lightning Shield", 1041, kTypePowerup, kSubArmorPowerUp, "L_SHLD_ICON"}},
    {"Reflect Shield", {"Reflect Shield", 1042, kTypePowerup, kSubArmorPowerUp, "RF_SHLD_ICON"}},
    // speed power-up (type 1, subtype 7)
    {"Speed Boost", {"Speed Boost", 1043, kTypePowerup, kSubSpeed, "BOOSTICON"}},
    // special power-ups (type 1, subtype 9)
    {"Acid Breath", {"Acid Breath", 1044, kTypePowerup, kSubSpecialPowerUp, "BREATHEA_ICON"}},
    {"Electric Breath", {"Electric Breath", 1045, kTypePowerup, kSubSpecialPowerUp, "BREATHEE_ICON"}},
    {"Fire Breath", {"Fire Breath", 1046, kTypePowerup, kSubSpecialPowerUp, "BREATHEF_ICON"}},
    {"Growth Potion", {"Growth Potion", 1047, kTypePowerup, kSubSpecialPowerUp, "GROWPOT"}},
    {"Invisibility", {"Invisibility", 1048, kTypePowerup, kSubSpecialPowerUp, "INVISICON"}},
    {"Levitation", {"Levitation", 1049, kTypePowerup, kSubSpecialPowerUp, "LEVITICON"}},
    {"Phoenix", {"Phoenix", 1050, kTypePowerup, kSubSpecialPowerUp, "PHOENIX_ICON"}},
    {"Pojo Egg", {"Pojo Egg", 1051, kTypePowerup, kSubSpecialPowerUp, "POJOEGG"}},
    {"Shrink Potion", {"Shrink Potion", 1052, kTypePowerup, kSubSpecialPowerUp, "SHRINKPOT"}},
    {"Time Stop", {"Time Stop", 1053, kTypePowerup, kSubSpecialPowerUp, "TIMEICON"}},
    {"Turbo", {"Turbo", 1054, kTypePowerup, kSubSpecialPowerUp, "TURBOPUP"}},
    {"X-Ray", {"X-Ray", 1055, kTypePowerup, kSubSpecialPowerUp, "XRAYICON"}},
    // runestones (type 1, subtype 10); the letter is the realm group, the digit the rune within it
    {"Rune A1", {"Rune A1", 1056, kTypePowerup, kSubRunestone, "RUNEA1"}},
    {"Rune A2", {"Rune A2", 1057, kTypePowerup, kSubRunestone, "RUNEA2"}},
    {"Rune A3", {"Rune A3", 1058, kTypePowerup, kSubRunestone, "RUNEA3"}},
    {"Rune B1", {"Rune B1", 1059, kTypePowerup, kSubRunestone, "RUNEB1"}},
    {"Rune B2", {"Rune B2", 1060, kTypePowerup, kSubRunestone, "RUNEB2"}},
    {"Rune B3", {"Rune B3", 1061, kTypePowerup, kSubRunestone, "RUNEB3"}},
    {"Rune C1", {"Rune C1", 1062, kTypePowerup, kSubRunestone, "RUNEC1"}},
    {"Rune C2", {"Rune C2", 1063, kTypePowerup, kSubRunestone, "RUNEC2"}},
    {"Rune C3", {"Rune C3", 1064, kTypePowerup, kSubRunestone, "RUNEC3"}},
    {"Rune D1", {"Rune D1", 1065, kTypePowerup, kSubRunestone, "RUNED1"}},
    {"Rune D2", {"Rune D2", 1066, kTypePowerup, kSubRunestone, "RUNED2"}},
    {"Rune D3", {"Rune D3", 1067, kTypePowerup, kSubRunestone, "RUNED3"}},
    {"Rune E1", {"Rune E1", 1068, kTypePowerup, kSubRunestone, "RUNEE1"}},
    // scroll (type 1, subtype 14)
    {"Scroll", {"Scroll", 1069, kTypePowerup, kSubScroll, "SCROLL"}},
    // time bomb (type 1, subtype 44)
    {"Time Bomb", {"Time Bomb", 1070, kTypePowerup, kSubTimeBomb, "TIMEBOMB"}},
    // placed enemy released from a chest (type 4, subtype 0)
    {"Death", {"Death", 1071, kTypePlacedEnemy, kSubDefault, "DEATH"}},
};

} // namespace

bool ArchipelagoClient::init(const std::string& gameName, const std::string& serverUrl,
                              const std::string& playerName, const std::string& password) {
    if (m_initialized) {
        log::warn("Archipelago: Client already initialized");
        return false;
    }

    g_instance.store(this);

    try {
        // Initialize APCpp with server connection details
        // Parameter order: server URL, game name, player name, password
        AP_Init(serverUrl.c_str(), gameName.c_str(), playerName.c_str(), password.c_str());

        // Note: AP_IsInit() only returns true after AP_Start() is called,
        // so we can't use it to check if AP_Init() succeeded. If we got here
        // without an exception, initialization succeeded.

        // Register required callbacks
        AP_SetItemClearCallback(ArchipelagoClient::onItemClear);
        AP_SetItemRecvCallback(ArchipelagoClient::onItemReceived);
        AP_SetLocationCheckedCallback(ArchipelagoClient::onLocationChecked);

        // Optional: Set up logging callback to route to engine logging
        AP_SetLoggingCallback([](std::string message) {
            log::trace("Archipelago: {}", message);
        });

        m_initialized = true;
        log::info("Archipelago: Client initialized for game '{}' on server '{}'", gameName,
                  serverUrl);
        return true;
    } catch (const std::exception& e) {
        log::error("Archipelago: Initialization failed with exception: {}", e.what());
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
        // Register location info callback for debug printing
        AP_SetLocationInfoCallback(ArchipelagoClient::onLocationInfo);

        AP_Start();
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
            AP_Shutdown();
            log::info("Archipelago: Client shutdown");
        } catch (const std::exception& e) {
            log::warn("Archipelago: Exception during shutdown: {}", e.what());
        }
        m_initialized = false;
        m_connected = false;
        m_scoutsRequested.store(false);
        clearIfActive(this);
    }
    // After AP_Shutdown() the network thread is stopped, so nothing can refill the cache.
    // Runs even when never initialized (no APCpp calls) so a reused client has no stale data.
    clearAssignments();
}

void ArchipelagoClient::clearAssignments() {
    const std::lock_guard<std::mutex> lock(m_assignmentsMutex);
    m_locationAssignments.clear();
}

bool ArchipelagoClient::isInitialized() const {
    return m_initialized;
}

bool ArchipelagoClient::isConnected() const {
    if (!m_initialized) {
        return false;
    }
    AP_ConnectionStatus status = AP_GetConnectionStatus();
    return status == AP_ConnectionStatus::Connected || status == AP_ConnectionStatus::Authenticated;
}

int ArchipelagoClient::getPlayerId() const {
    if (!isConnected()) {
        return -1;
    }
    return AP_GetPlayerID();
}

void ArchipelagoClient::sendLocationCheck(int64_t locationId) {
    if (!isConnected()) {
        log::warn("Archipelago: Cannot send location check - client not connected");
        return;
    }

    try {
        AP_SendItem(locationId);
        log::trace("Archipelago: Sent location check for location {}", locationId);
    } catch (const std::exception& e) {
        log::error("Archipelago: Failed to send location check: {}", e.what());
    }
}

void ArchipelagoClient::completeStory() {
    if (!isConnected()) {
        log::warn("Archipelago: Cannot complete story - client not connected");
        return;
    }

    try {
        AP_StoryComplete();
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
    } else if (m_initialized && AP_GetConnectionStatus() == AP_ConnectionStatus::Authenticated) {
        slot = AP_GetPlayerID();
    }
    return slot > 0 ? slot : -1; // slot 0 is not a real player slot
}

const ItemMapping* ArchipelagoClient::resolveOverride(const LocationInfo& location,
                                                      int ownSlot) const {
    const auto found = assignment(location.archipelagoId);
    if (!found) {
        log::trace("Archipelago: {} kept vanilla (no assignment yet)", location.name);
        return nullptr;
    }
    if (found->player != ownSlot) {
        log::trace("Archipelago: {} kept vanilla (other player's item)", location.name);
        return nullptr;
    }
    const ItemMapping* const mapping = getItemMapping(found->itemName);
    if (mapping == nullptr) {
        log::trace("Archipelago: {} kept vanilla (unknown item name '{}')", location.name,
                   found->itemName);
    }
    return mapping;
}

void ArchipelagoClient::applyChestOverrides(std::string_view levelName,
                                           const ChestOverrideFn& applyOne) {
    if (!m_archipelagoModeSelected || !applyOne || levelName.empty()) {
        return;
    }
    pollScouts(); // last-chance trigger; no-op unless initialized and authenticated

    const int slot = ownSlot();
    if (slot < 0 && !m_loggedUnknownSlot) {
        m_loggedUnknownSlot = true;
        log::info("Archipelago: Own slot unknown; chest items stay vanilla");
    }

    int applied = 0;
    int vanilla = 0;
    forEachLevelLocation(levelName, slot,
                         [&](const std::string& name, const LocationInfo& location,
                             const ItemMapping* item) {
                             if (item != nullptr &&
                                 applyOne(location.localGameInstanceId, *item)) {
                                 ++applied;
                                 return;
                             }
                             if (item != nullptr) {
                                 log::trace("Archipelago: {} kept vanilla (chest not in level)",
                                            name);
                             }
                             ++vanilla;
                         });
    log::info("Archipelago: Chest overrides applied={} vanilla={}", applied, vanilla);
}

void ArchipelagoClient::forEachLevelLocation(
    std::string_view levelName, int slot,
    const std::function<void(const std::string&, const LocationInfo&, const ItemMapping*)>& visit)
    const {
    for (const auto& [name, location] : LOCATION_NAME_TO_ID) {
        if (!equalsIgnoreCase(location.level, levelName)) {
            continue; // belongs to another level; not counted as vanilla
        }
        visit(name, location, slot < 0 ? nullptr : resolveOverride(location, slot));
    }
}

std::vector<std::string> ArchipelagoClient::assignedRecordNames(std::string_view levelName) const {
    std::vector<std::string> names;
    const int slot = ownSlot();
    if (!m_archipelagoModeSelected || levelName.empty() || slot < 0) {
        return names;
    }
    forEachLevelLocation(levelName, slot,
                         [&](const std::string&, const LocationInfo&, const ItemMapping* item) {
                             if (item != nullptr) {
                                 names.push_back(item->recordName);
                             }
                         });
    std::ranges::sort(names);
    names.erase(std::ranges::unique(names).begin(), names.end());
    return names;
}

void ArchipelagoClient::storeAssignments(const std::vector<AP_NetworkItem>& items) {
    const std::lock_guard<std::mutex> lock(m_assignmentsMutex);
    for (const auto& item : items) {
        m_locationAssignments[item.location] = LocationAssignment{item.itemName, item.player};
    }
}

void ArchipelagoClient::cacheAssignmentForTest(int64_t locationId, const std::string& itemName,
                                               int player) {
    const std::lock_guard<std::mutex> lock(m_assignmentsMutex);
    m_locationAssignments[locationId] = LocationAssignment{itemName, player};
}

void ArchipelagoClient::ingestLocationInfoForTest(const std::vector<AP_NetworkItem>& items) {
    onLocationInfo(items);
}

bool ArchipelagoClient::requestChestLocationScouts() {
    if (!isConnected()) {
        log::trace("Archipelago: Cannot scout chest locations - client not connected");
        return false;
    }

    std::set<int64_t> locationIds;
    for (const auto& [name, info] : LOCATION_NAME_TO_ID) {
        locationIds.insert(info.archipelagoId);
    }

    try {
        AP_SendLocationScouts(locationIds, 0); // 0 = scout only, do not create hints
        log::info("Archipelago: Requested scouts for {} chest locations", locationIds.size());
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
    if (AP_GetConnectionStatus() != AP_ConnectionStatus::Authenticated) {
        return;
    }
    if (m_scoutsRequested.exchange(true)) {
        return;
    }
    if (!requestChestLocationScouts()) {
        m_scoutsRequested.store(false); // not sent; retry on the next poll
    }
}

void ArchipelagoClient::onItemClear() {
    if (g_instance.load() == nullptr) {
        return;
    }

    log::info("Archipelago: Item list cleared");
    // TODO: Implement game-specific item clear logic
}

void ArchipelagoClient::onItemReceived(int64_t itemId, bool notifyPlayer) {
    if (g_instance.load() == nullptr) {
        return;
    }
    log::info("Archipelago: Item received - ItemID: {}, Notify: {}", itemId, notifyPlayer);
    // TODO: Implement game-specific item receive logic
}

void ArchipelagoClient::onLocationChecked(int64_t locationId) {
    if (g_instance.load() == nullptr) {
        return;
    }
    log::info("Archipelago: Location checked - LocationID: {}", locationId);
    // TODO: Implement game-specific location check logic
}

void ArchipelagoClient::onLocationInfo(const std::vector<AP_NetworkItem>& items) {
    ArchipelagoClient* const self = g_instance.load();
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
                   item.locationName, item.location, item.itemName, item.item, item.playerName,
                   item.player, item.flags);
    }
}

const ItemMapping* ArchipelagoClient::getItemMapping(const std::string& itemName) {
    auto it = ITEM_NAME_TO_MAPPING.find(itemName);
    if (it != ITEM_NAME_TO_MAPPING.end()) {
        return &it->second;
    }
    return nullptr;
}

const std::map<std::string, ItemMapping>& ArchipelagoClient::getAllItemMappings() {
    return ITEM_NAME_TO_MAPPING;
}

void ArchipelagoClient::updateDebugInfo() {
    if (!m_initialized) {
        return;
    }
    pollScouts();
    if (m_debugInfoPrinted || AP_GetConnectionStatus() != AP_ConnectionStatus::Authenticated) {
        return;
    }
    {
        const std::lock_guard<std::mutex> lock(m_assignmentsMutex);
        if (m_locationAssignments.empty()) {
            return; // scouts not answered yet
        }
    }
    m_debugInfoPrinted = true;
    for (const auto& [name, location] : LOCATION_NAME_TO_ID) {
        if (const auto found = assignment(location.archipelagoId)) {
            log::info("Archipelago: {} -> {} (player {})", name, found->itemName, found->player);
        }
    }
}

void ArchipelagoClient::markActive() {
    g_instance.store(this);
}

ArchipelagoClient& ArchipelagoClient::session() {
    // Deliberately leaked (see the header): APCpp worker threads and callbacks may touch the
    // client until the process exits, so it is never destroyed; shutdownSession() stops it.
    // NOLINTNEXTLINE(cppcoreguidelines-owning-memory)
    static ArchipelagoClient* const instance = new ArchipelagoClient();
    g_session = instance;
    instance->markActive();
    return *instance;
}

void ArchipelagoClient::shutdownSession() {
    if (g_session != nullptr) {
        g_session->shutdown();
    }
}

void ArchipelagoClient::resetSessionForTest() {
    if (g_session != nullptr) {
        g_session->shutdown();
        g_session->setArchipelagoModeSelected(false);
        clearIfActive(g_session);
    }
}

ArchipelagoClient* ArchipelagoClient::current() {
    return g_instance.load();
}

ArchipelagoClient::~ArchipelagoClient() {
    // Stop the APCpp thread first so no callback can reach this object while it is destroyed.
    shutdown();
    clearIfActive(this);
}

} // namespace gdl::archipelago
