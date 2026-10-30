#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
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
    int64_t localGameInstanceId; // Local game instance ID (repeats across levels)
    std::string level;          // Level the chest instance belongs to, e.g. "LEVELG1"; matched
                                // case-insensitively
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
 * The item the server placed at one of our locations, plus the slot that owns it. The owner is
 * kept because another player's item (possibly from a different game) can share a name with one
 * of ours, e.g. "Key".
 */
struct LocationAssignment {
    std::string itemName;
    int player = -1; // slot that owns the item; -1 = unknown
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
     * Shuts down the Archipelago client, resets its state and clears the cached location
     * assignments. Safe to call repeatedly and on a never-initialized client (APCpp is only
     * touched when initialized). Also invoked by the destructor.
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
     * Updates the debug connection state - should be called periodically (once per frame, game
     * thread). Drives pollScouts() and, once authenticated and assignments have arrived, logs
     * the cached assignments once. A no-op when not initialized.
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
     * The process-wide client that outlives the title scene. Created on first use, marked as the
     * active client on every call, and intentionally never destroyed: a function-local static
     * would run ~ArchipelagoClient (-> AP_Shutdown) during static destruction, possibly after
     * APCpp's own globals are gone. Call shutdownSession() from the application teardown instead.
     * Game thread only.
     */
    static ArchipelagoClient& session();

    /** Shuts down the session client if one was created (stops the APCpp thread). Idempotent. */
    static void shutdownSession();

    /**
     * TEST ONLY: returns the session client, if any, to a pristine state (shut down, mode off,
     * not the active client) so tests can assume no active client.
     */
    static void resetSessionForTest();

    /**
     * Whether Archipelago was chosen as the game mode at the start menu.
     * @return true if Archipelago mode was selected, false otherwise
     */
    bool archipelagoModeSelected() const { return m_archipelagoModeSelected; }

    /** Records that Archipelago was chosen as the game mode at the start menu. */
    void setArchipelagoModeSelected(bool selected) { m_archipelagoModeSelected = selected; }

    /**
     * Gets the name of the item Archipelago assigned to a location, as cached from scouting.
     * Thread-safe (the cache is filled from the APCpp network thread).
     * @param locationId Archipelago location id (LocationInfo::archipelagoId)
     * @return The assigned item name, or an empty string if nothing has been cached yet
     */
    std::string assignedItemName(int64_t locationId) const;

    /**
     * Scouts (non-hint) every known chest location so the server reports the item placed at
     * each one; replies arrive asynchronously via onLocationInfo and fill the cache read by
     * assignedItemName(). Sends a single AP_SendLocationScouts with create_as_hint = 0.
     *
     * Prefer pollScouts(): calling this before the connection is Authenticated yields item names
     * the data package cannot resolve yet.
     * @return true only if AP_SendLocationScouts was called and did not throw; false when not
     *         connected or the send failed
     */
    bool requestChestLocationScouts();

    /**
     * Sends the chest scouts once per started client. Checks, in order, that the client is
     * initialized and that AP_GetConnectionStatus() == Authenticated (APCpp only reaches that
     * state after the data package is loaded, so item names in the replies resolve); otherwise
     * does nothing. If the send fails (requestChestLocationScouts() returns false) the one-shot
     * flag is reset so a later poll retries; after a successful send it never sends again until
     * shutdown(). Must be called periodically (e.g. once per frame) from the game thread, e.g.
     * alongside updateDebugInfo(); it is not thread-safe against shutdown().
     */
    void pollScouts();

    /**
     * Gets the full cached assignment (item name and owning player) for a location.
     * Thread-safe.
     * @return The assignment, or std::nullopt if nothing has been cached yet
     */
    std::optional<LocationAssignment> assignment(int64_t locationId) const;

    /**
     * Applies one resolved override: replace the chest whose ItemInstance id is
     * instanceId with item. Returns true if a chest was changed.
     */
    using ChestOverrideFn = std::function<bool(int64_t instanceId, const ItemMapping& item)>;

    /**
     * When Archipelago mode is selected, resolves every mapped chest location of the level
     * levelName (LocationInfo::level, compared case-insensitively, e.g. "LEVELG1" or
     * "levelg1") that has a cached assignment belonging to this player and calls applyOne for
     * each. Chests
     * without an assignment, with an unrecognised item name, or with an item belonging to
     * another player are skipped and keep their vanilla contents. If our own slot is unknown
     * (not authenticated, or slot id <= 0) nothing is applied. No-op when the mode is not
     * selected, levelName is empty or applyOne is empty. Locations of other levels are
     * ignored silently (not counted as vanilla). Results do not depend on application order.
     */
    void applyChestOverrides(std::string_view levelName, const ChestOverrideFn& applyOne);

    /**
     * The sorted, de-duplicated in-game record names (ItemMapping::recordName) of the items
     * assigned to our own chests in levelName, resolved exactly as applyChestOverrides does
     * (mapped names of this player's slot only). Empty when the mode is not selected, the
     * level name is empty or our own slot is unknown. Has no side effects.
     */
    std::vector<std::string> assignedRecordNames(std::string_view levelName) const;

    /** Own slot used by the TEST-ONLY tests; the default player of cacheAssignmentForTest. */
    static constexpr int kTestOwnSlot = 1;

    /** TEST ONLY: injects a location assignment without a live server. */
    void cacheAssignmentForTest(int64_t locationId, const std::string& itemName,
                                int player = kTestOwnSlot);

    /**
     * TEST ONLY: overrides the own slot normally derived from the connection. Slots <= 0
     * are treated as unknown, like a real unauthenticated client.
     */
    void setOwnSlotForTest(int slot) { m_ownSlotOverride = slot; }

    /** TEST ONLY: feeds items through the same handler as the APCpp location-info callback. */
    static void ingestLocationInfoForTest(const std::vector<AP_NetworkItem>& items);

private:
    bool m_initialized = false;
    bool m_connected = false;
    bool m_debugMode = false;  // Track if we're in debug print mode
    bool m_debugInfoPrinted = false;  // Track if we've already printed info
    bool m_archipelagoModeSelected = false; // game thread only
    std::atomic<bool> m_scoutsRequested{false}; // one-shot guard for pollScouts()

    // location id -> assigned item name; written on the network thread, read on the game thread
    mutable std::mutex m_assignmentsMutex;
    std::unordered_map<int64_t, LocationAssignment> m_locationAssignments;
    std::optional<int> m_ownSlotOverride; // TEST ONLY, game thread only
    bool m_loggedUnknownSlot = false; // game thread only

    // Own slot for chest matching: -1 (unknown) unless Authenticated and the id is > 0.
    // getPlayerId() itself is unchanged (APCpp reads 0 before the Connected packet).
    int ownSlot() const;
    // Resolves one location to the item to place, or nullptr (logs the reason at trace level).
    const ItemMapping* resolveOverride(const LocationInfo& location, int ownSlot) const;
    // Visits every location of levelName (case-insensitive) with its resolved item (nullptr when
    // vanilla or slot < 0); the one resolution shared by applyChestOverrides and
    // assignedRecordNames.
    void forEachLevelLocation(std::string_view levelName, int slot,
                              const std::function<void(const std::string&, const LocationInfo&,
                                                       const ItemMapping*)>& visit) const;

    // Stores a batch under a single lock acquisition.
    void storeAssignments(const std::vector<AP_NetworkItem>& items);
    void clearAssignments();

    // APCpp callback handlers
    static void onItemClear();
    static void onItemReceived(int64_t itemId, bool notifyPlayer);
    static void onLocationChecked(int64_t locationId);
    static void onLocationInfo(const std::vector<AP_NetworkItem>& items);
};

} // namespace gdl::archipelago
