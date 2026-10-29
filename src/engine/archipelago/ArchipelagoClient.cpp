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

// Constant map of Archipelago items with their game equivalents
const std::map<std::string, ItemMapping> ITEM_NAME_TO_MAPPING = {
    // Record names come from the retail item records (ItemInfo.name) seen in chest contents of
    // every LEVELS/*/world.json. Generic entries use one representative record of their category.
    {"Gold", {"Gold", 1, 1, 1, "TREAS_GOLD"}},
    {"Key", {"Key", 2, 7, 0, "KEY"}},
    {"Food", {"Food", 3, 1, 2, "HAM"}},
    {"Potion", {"Potion", 4, 1, 3, "POT_RED"}},
    {"WeaponPowerUp",
     {"WeaponPowerUp", 5, 1, 4, "FIREICON"}},
    {"ArmorPowerUp",
     {"ArmorPowerUp", 6, 1, 5, "L_SHLD_ICON"}},
    {"Rune 1", {"Rune 1", 1000, 1, 10, "RUNEA1"}},
    {"Rune 2", {"Rune 2", 1000, 1, 10, "RUNEA2"}},
    {"Rune 3", {"Rune 3", 1000, 1, 10, "RUNEA3"}},
    {"Rune 4", {"Rune 4", 1000, 1, 10, "RUNEB1"}},
    {"Rune 5", {"Rune 5", 1000, 1, 10, "RUNEB2"}},
    {"Rune 6", {"Rune 6", 1000, 1, 10, "RUNEB3"}},
    {"Rune 7", {"Rune 7", 1000, 1, 10, "RUNEC1"}},
    {"Rune 8", {"Rune 8", 1000, 1, 10, "RUNEC2"}},
    {"Rune 9", {"Rune 9", 1000, 1, 10, "RUNEC3"}},
    {"Rune 10", {"Rune 10", 1000, 1, 10, "RUNED1"}},
    {"Rune 11", {"Rune 11", 1000, 1, 10, "RUNED2"}},
    {"Rune 12", {"Rune 12", 1000, 1, 10, "RUNED3"}},
    {"Rune 13", {"Rune 13", 1000, 1, 10, "RUNEE1"}},
    // gold treasure (type 1, subtype 1)
    {"TREAS_JUNK", {"TREAS_JUNK", 7, 1, 1, "TREAS_JUNK"}},
    {"TREAS_SILVER", {"TREAS_SILVER", 8, 1, 1, "TREAS_SILVER"}},
    {"TREAS_GOLDSIL", {"TREAS_GOLDSIL", 9, 1, 1, "TREAS_GOLDSIL"}},
    {"TREAS_GEMS", {"TREAS_GEMS", 10, 1, 1, "TREAS_GEMS"}},
    {"TREAS_GOLDGEM", {"TREAS_GOLDGEM", 11, 1, 1, "TREAS_GOLDGEM"}},
    {"TREAS_BAR1", {"TREAS_BAR1", 12, 1, 1, "TREAS_BAR1"}},
    {"TREAS_BAR2", {"TREAS_BAR2", 13, 1, 1, "TREAS_BAR2"}},
    // key ring (chest with count > 1) (type 1, subtype 2)
    {"KEYRING", {"KEYRING", 14, 1, 2, "KEYRING"}},
    // food (type 1, subtype 3)
    {"APPLE", {"APPLE", 15, 1, 3, "APPLE"}},
    {"BADMEAT", {"BADMEAT", 16, 1, 3, "BADMEAT"}},
    {"BANANNA", {"BANANNA", 17, 1, 3, "BANANNA"}},
    {"CHERRY", {"CHERRY", 18, 1, 3, "CHERRY"}},
    {"CHICKEN", {"CHICKEN", 19, 1, 3, "CHICKEN"}},
    {"FOODPLATE", {"FOODPLATE", 20, 1, 3, "FOODPLATE"}},
    {"GAPPLE", {"GAPPLE", 21, 1, 3, "GAPPLE"}},
    {"MELLON", {"MELLON", 22, 1, 3, "MELLON"}},
    {"PINEAPPLE", {"PINEAPPLE", 23, 1, 3, "PINEAPPLE"}},
    {"RIBS", {"RIBS", 24, 1, 3, "RIBS"}},
    {"STEAK", {"STEAK", 25, 1, 3, "STEAK"}},
    // potion (type 1, subtype 4)
    {"POT_BLU", {"POT_BLU", 26, 1, 4, "POT_BLU"}},
    {"POT_GRE", {"POT_GRE", 27, 1, 4, "POT_GRE"}},
    {"POT_YEL", {"POT_YEL", 28, 1, 4, "POT_YEL"}},
    // weapon power-up (type 1, subtype 5)
    {"ACIDICON", {"ACIDICON", 29, 1, 5, "ACIDICON"}},
    {"ELECICON", {"ELECICON", 30, 1, 5, "ELECICON"}},
    {"HAMMER_ICON", {"HAMMER_ICON", 31, 1, 5, "HAMMER_ICON"}},
    {"LIGHTICON", {"LIGHTICON", 32, 1, 5, "LIGHTICON"}},
    {"MULTI5ICON", {"MULTI5ICON", 33, 1, 5, "MULTI5ICON"}},
    {"MULTIICON", {"MULTIICON", 34, 1, 5, "MULTIICON"}},
    {"RAPIDFIRE", {"RAPIDFIRE", 35, 1, 5, "RAPIDFIRE"}},
    {"REFLECTICON", {"REFLECTICON", 36, 1, 5, "REFLECTICON"}},
    {"XBOWICON", {"XBOWICON", 37, 1, 5, "XBOWICON"}},
    // armor power-up (type 1, subtype 6)
    {"FW_SHLD_ICON", {"FW_SHLD_ICON", 38, 1, 6, "FW_SHLD_ICON"}},
    {"GASMASK", {"GASMASK", 39, 1, 6, "GASMASK"}},
    {"HALOICON", {"HALOICON", 40, 1, 6, "HALOICON"}},
    {"INVULGICON", {"INVULGICON", 41, 1, 6, "INVULGICON"}},
    {"INVULICON", {"INVULICON", 42, 1, 6, "INVULICON"}},
    {"RF_SHLD_ICON", {"RF_SHLD_ICON", 43, 1, 6, "RF_SHLD_ICON"}},
    // speed power-up (type 1, subtype 7)
    {"BOOSTICON", {"BOOSTICON", 44, 1, 7, "BOOSTICON"}},
    // special power-up (type 1, subtype 9)
    {"BREATHEA_ICON", {"BREATHEA_ICON", 45, 1, 9, "BREATHEA_ICON"}},
    {"BREATHEE_ICON", {"BREATHEE_ICON", 46, 1, 9, "BREATHEE_ICON"}},
    {"BREATHEF_ICON", {"BREATHEF_ICON", 47, 1, 9, "BREATHEF_ICON"}},
    {"GROWPOT", {"GROWPOT", 48, 1, 9, "GROWPOT"}},
    {"INVISICON", {"INVISICON", 49, 1, 9, "INVISICON"}},
    {"LEVITICON", {"LEVITICON", 50, 1, 9, "LEVITICON"}},
    {"PHOENIX_ICON", {"PHOENIX_ICON", 51, 1, 9, "PHOENIX_ICON"}},
    {"POJOEGG", {"POJOEGG", 52, 1, 9, "POJOEGG"}},
    {"SHRINKPOT", {"SHRINKPOT", 53, 1, 9, "SHRINKPOT"}},
    {"TIMEICON", {"TIMEICON", 54, 1, 9, "TIMEICON"}},
    {"TURBOPUP", {"TURBOPUP", 55, 1, 9, "TURBOPUP"}},
    {"XRAYICON", {"XRAYICON", 56, 1, 9, "XRAYICON"}},
    // scroll (type 1, subtype 14)
    {"SCROLL", {"SCROLL", 57, 1, 14, "SCROLL"}},
    // time bomb (type 1, subtype 44)
    {"TIMEBOMB", {"TIMEBOMB", 58, 1, 44, "TIMEBOMB"}},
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
