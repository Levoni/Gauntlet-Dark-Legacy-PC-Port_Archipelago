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
    {"Gold", {"Gold", 1, 1, 1}},  // type: kPowerup (1), subtype: kGold (1)
    {"Key", {"Key", 2, 7, 0}},  // type: kGate (7), subtype: 0 (generic key)
    {"Food", {"Food", 3, 1, 2}},  // type: kPowerup (1), subtype: 2 (food)
    {"Potion", {"Potion", 4, 1, 3}},  // type: kPowerup (1), subtype: 3 (potion)
    {"WeaponPowerUp", {"WeaponPowerUp", 5, 1, 4}},  // type: kPowerup (1), subtype: 4 (weapon)
    {"ArmorPowerUp", {"ArmorPowerUp", 6, 1, 5}},  // type: kPowerup (1), subtype: 5 (armor)
    {"Rune 1", {"Rune 1", 1000, 1, 10}},  // type: kPowerup (1), subtype: kRunestone (10)
    {"Rune 2", {"Rune 2", 1000, 1, 10}},  // type: kPowerup (1), subtype: kRunestone (10)
    {"Rune 3", {"Rune 3", 1000, 1, 10}},  // type: kPowerup (1), subtype: kRunestone (10)
    {"Rune 4", {"Rune 4", 1000, 1, 10}},  // type: kPowerup (1), subtype: kRunestone (10)
    {"Rune 5", {"Rune 5", 1000, 1, 10}},  // type: kPowerup (1), subtype: kRunestone (10)
    {"Rune 6", {"Rune 6", 1000, 1, 10}},  // type: kPowerup (1), subtype: kRunestone (10)
    {"Rune 7", {"Rune 7", 1000, 1, 10}},  // type: kPowerup (1), subtype: kRunestone (10)
    {"Rune 8", {"Rune 8", 1000, 1, 10}},  // type: kPowerup (1), subtype: kRunestone (10)
    {"Rune 9", {"Rune 9", 1000, 1, 10}},  // type: kPowerup (1), subtype: kRunestone (10)
    {"Rune 10", {"Rune 10", 1000, 1, 10}},  // type: kPowerup (1), subtype: kRunestone (10)
    {"Rune 11", {"Rune 11", 1000, 1, 10}},  // type: kPowerup (1), subtype: kRunestone (10)
    {"Rune 12", {"Rune 12", 1000, 1, 10}},  // type: kPowerup (1), subtype: kRunestone (10)
    {"Rune 13", {"Rune 13", 1000, 1, 10}},  // type: kPowerup (1), subtype: kRunestone (10)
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
