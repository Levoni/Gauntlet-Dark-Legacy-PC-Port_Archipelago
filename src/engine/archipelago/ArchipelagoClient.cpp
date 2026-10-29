#include "engine/archipelago/ArchipelagoClient.h"

#include <Archipelago.h>
#include <atomic>
#include <map>

#include "engine/core/Log.h"

namespace gdl::archipelago {

namespace {

// Static instance for callback access
std::atomic<ArchipelagoClient*> g_instance{nullptr};

// Clears the active instance only if it is client.
void clearIfActive(ArchipelagoClient* client) {
    g_instance.compare_exchange_strong(client, nullptr);
}

// Constant map of Archipelago locations with their IDs and local game instance IDs
const std::map<std::string, LocationInfo> LOCATION_NAME_TO_ID = {
    {"Chest 1", {"Chest 1", 1, 31}},
    {"Chest 2", {"Chest 2", 2, 34}},
    {"Chest 3", {"Chest 3", 3, 36}},
    {"Chest 4", {"Chest 4", 4, 42}},
    {"Chest 5", {"Chest 5", 5, 43}},
    {"Chest 6", {"Chest 6", 6, 44}},
    {"Chest 7", {"Chest 7", 7, 45}},
    {"Chest 8", {"Chest 8", 8, 459}},
    {"Chest 9", {"Chest 9", 9, 460}},
    {"Chest 10", {"Chest 10", 10, 462}},
};

// Constant map of Archipelago items with their game equivalents, keyed by the item name the
// server sends. Every entry is a real item record (ItemInfo.name) that can appear as chest
// contents in the retail LEVELS/*/world.json (runestones are the one exception: they are
// floor pickups, kept so the full set can be granted).
//
// IDs run sequentially from 1000. They are assigned grouped by category (gold, keys, food,
// potions, weapon, armor, speed and special power-ups, runestones, scroll, time bomb, placed
// enemies), then alphabetically by record name. New items MUST be appended with the next free
// id; ids must never be reused or reordered, as they are part of the multiworld data package.
const std::map<std::string, ItemMapping> ITEM_NAME_TO_MAPPING = {
    // gold treasure (type 1, subtype 1)
    {"Gold Bar", {"Gold Bar", 1000, 1, 1, "TREAS_BAR1"}},
    {"Gold Bars", {"Gold Bars", 1001, 1, 1, "TREAS_BAR2"}},
    {"Gems", {"Gems", 1002, 1, 1, "TREAS_GEMS"}},
    {"Gold", {"Gold", 1003, 1, 1, "TREAS_GOLD"}},
    {"Gold and Gems", {"Gold and Gems", 1004, 1, 1, "TREAS_GOLDGEM"}},
    {"Gold and Silver", {"Gold and Silver", 1005, 1, 1, "TREAS_GOLDSIL"}},
    {"Junk", {"Junk", 1006, 1, 1, "TREAS_JUNK"}},
    {"Silver", {"Silver", 1007, 1, 1, "TREAS_SILVER"}},
    // keys (type 1, subtype 2)
    {"Key", {"Key", 1008, 1, 2, "KEY"}},
    {"Key Ring", {"Key Ring", 1009, 1, 2, "KEYRING"}},
    // food (type 1, subtype 3)
    {"Apple", {"Apple", 1010, 1, 3, "APPLE"}},
    {"Bad Meat", {"Bad Meat", 1011, 1, 3, "BADMEAT"}},
    {"Banana", {"Banana", 1012, 1, 3, "BANANNA"}},
    {"Cherry", {"Cherry", 1013, 1, 3, "CHERRY"}},
    {"Chicken", {"Chicken", 1014, 1, 3, "CHICKEN"}},
    {"Food Plate", {"Food Plate", 1015, 1, 3, "FOODPLATE"}},
    {"Rotten Apple", {"Rotten Apple", 1016, 1, 3, "GAPPLE"}},
    {"Ham", {"Ham", 1017, 1, 3, "HAM"}},
    {"Melon", {"Melon", 1018, 1, 3, "MELLON"}},
    {"Pineapple", {"Pineapple", 1019, 1, 3, "PINEAPPLE"}},
    {"Ribs", {"Ribs", 1020, 1, 3, "RIBS"}},
    {"Steak", {"Steak", 1021, 1, 3, "STEAK"}},
    // potions (type 1, subtype 4)
    {"Blue Potion", {"Blue Potion", 1022, 1, 4, "POT_BLU"}},
    {"Green Potion", {"Green Potion", 1023, 1, 4, "POT_GRE"}},
    {"Red Potion", {"Red Potion", 1024, 1, 4, "POT_RED"}},
    {"Yellow Potion", {"Yellow Potion", 1025, 1, 4, "POT_YEL"}},
    // weapon power-ups (type 1, subtype 5)
    {"Acid Power-Up", {"Acid Power-Up", 1026, 1, 5, "ACIDICON"}},
    {"Electric Power-Up", {"Electric Power-Up", 1027, 1, 5, "ELECICON"}},
    {"Fire Power-Up", {"Fire Power-Up", 1028, 1, 5, "FIREICON"}},
    {"Hammer Power-Up", {"Hammer Power-Up", 1029, 1, 5, "HAMMER_ICON"}},
    {"Lightning Power-Up", {"Lightning Power-Up", 1030, 1, 5, "LIGHTICON"}},
    {"Five-Way Shot Power-Up", {"Five-Way Shot Power-Up", 1031, 1, 5, "MULTI5ICON"}},
    {"Multi-Shot Power-Up", {"Multi-Shot Power-Up", 1032, 1, 5, "MULTIICON"}},
    {"Rapid Fire Power-Up", {"Rapid Fire Power-Up", 1033, 1, 5, "RAPIDFIRE"}},
    {"Reflect Shot Power-Up", {"Reflect Shot Power-Up", 1034, 1, 5, "REFLECTICON"}},
    {"Crossbow Power-Up", {"Crossbow Power-Up", 1035, 1, 5, "XBOWICON"}},
    // armor power-ups (type 1, subtype 6)
    {"Fire Shield", {"Fire Shield", 1036, 1, 6, "FW_SHLD_ICON"}},
    {"Gas Mask", {"Gas Mask", 1037, 1, 6, "GASMASK"}},
    {"Halo", {"Halo", 1038, 1, 6, "HALOICON"}},
    {"Gold Invulnerability", {"Gold Invulnerability", 1039, 1, 6, "INVULGICON"}},
    {"Invulnerability", {"Invulnerability", 1040, 1, 6, "INVULICON"}},
    {"Lightning Shield", {"Lightning Shield", 1041, 1, 6, "L_SHLD_ICON"}},
    {"Reflect Shield", {"Reflect Shield", 1042, 1, 6, "RF_SHLD_ICON"}},
    // speed power-up (type 1, subtype 7)
    {"Speed Boost", {"Speed Boost", 1043, 1, 7, "BOOSTICON"}},
    // special power-ups (type 1, subtype 9)
    {"Acid Breath", {"Acid Breath", 1044, 1, 9, "BREATHEA_ICON"}},
    {"Electric Breath", {"Electric Breath", 1045, 1, 9, "BREATHEE_ICON"}},
    {"Fire Breath", {"Fire Breath", 1046, 1, 9, "BREATHEF_ICON"}},
    {"Growth Potion", {"Growth Potion", 1047, 1, 9, "GROWPOT"}},
    {"Invisibility", {"Invisibility", 1048, 1, 9, "INVISICON"}},
    {"Levitation", {"Levitation", 1049, 1, 9, "LEVITICON"}},
    {"Phoenix", {"Phoenix", 1050, 1, 9, "PHOENIX_ICON"}},
    {"Pojo Egg", {"Pojo Egg", 1051, 1, 9, "POJOEGG"}},
    {"Shrink Potion", {"Shrink Potion", 1052, 1, 9, "SHRINKPOT"}},
    {"Time Stop", {"Time Stop", 1053, 1, 9, "TIMEICON"}},
    {"Turbo", {"Turbo", 1054, 1, 9, "TURBOPUP"}},
    {"X-Ray", {"X-Ray", 1055, 1, 9, "XRAYICON"}},
    // runestones (type 1, subtype 10); the letter is the realm group, the digit the rune within it
    {"Rune A1", {"Rune A1", 1056, 1, 10, "RUNEA1"}},
    {"Rune A2", {"Rune A2", 1057, 1, 10, "RUNEA2"}},
    {"Rune A3", {"Rune A3", 1058, 1, 10, "RUNEA3"}},
    {"Rune B1", {"Rune B1", 1059, 1, 10, "RUNEB1"}},
    {"Rune B2", {"Rune B2", 1060, 1, 10, "RUNEB2"}},
    {"Rune B3", {"Rune B3", 1061, 1, 10, "RUNEB3"}},
    {"Rune C1", {"Rune C1", 1062, 1, 10, "RUNEC1"}},
    {"Rune C2", {"Rune C2", 1063, 1, 10, "RUNEC2"}},
    {"Rune C3", {"Rune C3", 1064, 1, 10, "RUNEC3"}},
    {"Rune D1", {"Rune D1", 1065, 1, 10, "RUNED1"}},
    {"Rune D2", {"Rune D2", 1066, 1, 10, "RUNED2"}},
    {"Rune D3", {"Rune D3", 1067, 1, 10, "RUNED3"}},
    {"Rune E1", {"Rune E1", 1068, 1, 10, "RUNEE1"}},
    // scroll (type 1, subtype 14)
    {"Scroll", {"Scroll", 1069, 1, 14, "SCROLL"}},
    // time bomb (type 1, subtype 44)
    {"Time Bomb", {"Time Bomb", 1070, 1, 44, "TIMEBOMB"}},
    // placed enemy released from a chest (type 4, subtype 0)
    {"Death", {"Death", 1071, 4, 0, "DEATH"}},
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
        clearIfActive(this);
    }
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
    if (g_instance.load() == nullptr) {
        return;
    }

    if (items.empty()) {
        log::info("Archipelago: No location info received");
        return;
    }

    log::info("Archipelago: ========== LOCATION INFO (Count: {}) ==========", items.size());

    for (const auto& item : items) {
        log::info("Archipelago: Location: {} (ID: {})", item.locationName, item.location);
        log::info("Archipelago:   Item: {} (ID: {})", item.itemName, item.item);
        log::info("Archipelago:   Player: {} (Slot: {})", item.playerName, item.player);
        log::info("Archipelago:   Flags: {}", item.flags);
        log::info("Archipelago: ---");
    }

    log::info("Archipelago: ========== LOCATION INFO DEBUG END ==========");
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

void ArchipelagoClient::updateDebugInfo() {} // TEMP-STUB-VERIFY

void ArchipelagoClient::markActive() {
    g_instance.store(this);
}

ArchipelagoClient* ArchipelagoClient::current() {
    return g_instance.load();
}

ArchipelagoClient::~ArchipelagoClient() {
    clearIfActive(this);
}

} // namespace gdl::archipelago
