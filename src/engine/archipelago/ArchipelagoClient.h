#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

// Forward declaration
struct AP_NetworkItem;

namespace gdl::archipelago {

/**
 * Structure to hold location information for Archipelago items.
 */
struct LocationInfo {
    std::string name;           // Location name (e.g., "Chest 1")
    int64_t archipelagoId;      // Location ID in Archipelago
    int64_t localGameInstanceId; // Local game instance ID
};

/**
 * Structure to hold item mapping between Archipelago and the game.
 */
struct ItemMapping {
    std::string name;           // Item name (e.g., "Apple")
    int64_t archipelagoId;      // Archipelago item ID
    int32_t gameItemType;       // ItemInfo type: 1 = kPowerup, 4 = kPlacedEnemy (see engine/assets/WorldLayout.h)
    int32_t gameItemSubId;      // ItemInfo subtype within the type (e.g., kGold = 1, kRunestone = 10); 0 for placed enemies
    std::string recordName;     // In-game item record/model name used to load the figure
};

/**
 * Wrapper for the APCpp Archipelago client library.
 * Provides a simplified interface with logging and callback management.
 */
class ArchipelagoClient {
public:
    /** Special members: default-constructible, non-copyable; the destructor unregisters the active instance. */
    ArchipelagoClient() = default;
    ArchipelagoClient(const ArchipelagoClient&) = delete;
    ArchipelagoClient& operator=(const ArchipelagoClient&) = delete;
    ~ArchipelagoClient();

    /**
     * Initializes the Archipelago client.
     * @param gameName Name of the game in the Archipelago multiworld
     * @param serverUrl URL of the Archipelago server
     * @param playerName Name of the player in the multiworld
     * @param password Optional password for the server
     * @return true if initialization succeeded, false otherwise
     */
    bool init(const std::string& gameName, const std::string& serverUrl,
              const std::string& playerName, const std::string& password = "");

    /**
     * Starts the connection to the Archipelago server.
     * Must call init() first.
     * @return true if connection started successfully, false otherwise
     */
    bool start();

    /**
     * Shuts down the Archipelago client and resets its state.
     */
    void shutdown();

    /**
     * Checks if the client is initialized.
     * @return true if initialized, false otherwise
     */
    bool isInitialized() const;

    /**
     * Checks if the client is connected and authenticated.
     * @return true if connected, false otherwise
     */
    bool isConnected() const;

    /**
     * Gets the current player ID.
     * @return Player ID, or -1 if not connected
     */
    int getPlayerId() const;

    /**
     * Sends a location check to the server.
     * @param locationId The ID of the location being checked
     */
    void sendLocationCheck(int64_t locationId);

    /**
     * Marks the story as complete on the server.
     */
    void completeStory();

    /**
     * Updates the debug connection state - should be called periodically.
     * Waits for full authentication before printing location info.
     */
    void updateDebugInfo();

    /**
     * Gets an item mapping by name.
     * @param itemName The name of the item (e.g., "Gold", "Key")
     * @return Pointer to ItemMapping if found, nullptr otherwise. The pointer is valid for the
     *         lifetime of the program and must not be freed.
     */
    static const ItemMapping* getItemMapping(const std::string& itemName);

    /**
     * Gets all available item mappings.
     * @return Map of item name to ItemMapping
     */
    static const std::map<std::string, ItemMapping>& getAllItemMappings();

    /** Marks this client as the active, session-wide instance returned by current(). */
    void markActive();

    /**
     * Gets the active client registered via markActive().
     * @return The active client, or nullptr if none
     */
    static ArchipelagoClient* current();

    /**
     * Whether Archipelago was chosen as the game mode at the start menu.
     * @return true if Archipelago mode was selected, false otherwise
     */
    bool archipelagoModeSelected() const { return m_archipelagoModeSelected; }

    /** Records that Archipelago was chosen as the game mode at the start menu. */
    void setArchipelagoModeSelected(bool selected) { m_archipelagoModeSelected = selected; }

private:
    bool m_initialized = false;
    bool m_connected = false;
    bool m_debugMode = false;  // Track if we're in debug print mode
    bool m_debugInfoPrinted = false;  // Track if we've already printed info
    bool m_archipelagoModeSelected = false;

    // APCpp callback handlers
    static void onItemClear();
    static void onItemReceived(int64_t itemId, bool notifyPlayer);
    static void onLocationChecked(int64_t locationId);
    static void onLocationInfo(const std::vector<AP_NetworkItem>& items);
};

} // namespace gdl::archipelago
