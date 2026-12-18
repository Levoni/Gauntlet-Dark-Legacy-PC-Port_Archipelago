#pragma once

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "engine/archipelago/ApSession.h"
#include "engine/archipelago/CheckedLocations.h"
#include "engine/archipelago/ItemPriority.h"
#include "engine/archipelago/ProgressionItems.h"
#include "engine/archipelago/ProgressionState.h"
#include "engine/archipelago/ReceivedLedger.h"

// Forward declaration

namespace gdl::archipelago {

/** LocationInfo::type values. Chests and runestones take part in item swapping; the rest are
 * table-only.
 * Types 5 (beat level), 6 (crystal type) and 8 (mirror shard) are in ProgressionItems.h. */
inline constexpr int32_t kLocationTypeChest = 1;
inline constexpr int32_t kLocationTypeBarrel = 2;
inline constexpr int32_t kLocationTypeRunestone = 3;
inline constexpr int32_t kLocationTypeLegend = 4;
inline constexpr int32_t kLocationTypeGargoyleKey = 7; ///< a gargoyle key floor pickup
inline constexpr int32_t kLocationTypeGargoyleBoss = 9; ///< the key a Gargoyle mini-boss drops

/**
 * Structure to hold location information for Archipelago items.
 */
struct LocationInfo {
    std::string name;           // "{realm} - {level} - Chest {n}" (e.g., "Town - Fields - Chest 1")
    int64_t archipelagoId;      // Location ID in Archipelago (each level starts 500 after the last)
    int64_t localGameInstanceId; // Level-specific ItemInstance index (repeats across levels)
    std::string level;          // Level the chest instance belongs to, e.g. "LEVELG1"; matched
                                // case-insensitively
    int32_t minPlayers = 0;     // Smallest party that sees the chest (> 10 encodes an exact size)
    std::string realm;          // wdata file the level is stored in, without extension (e.g. "TOWN")
    int32_t type = kLocationTypeChest; // one of the kLocationType* values above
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
    ItemPriority priority = ItemPriority::Filler; // Archipelago classification of the item
};

/**
 * The item the server placed at one of our locations, plus the slot that owns it. The owner is
 * kept because another player's item (possibly from a different game) can share a name with one
 * of ours, e.g. "Key".
 */
struct LocationAssignment {
    std::string itemName;
    int player = -1; // slot that owns the item; -1 = unknown
    int flags = 0;   // the server's classification bits for the item (see ItemPriority.h)
};

/**
 * Game-side Archipelago client: owns the game logic and drives an ap::Session.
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
     * assignments. Safe to call repeatedly and on a never-initialized client (the library is only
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

    /** Where the connection is on its way to being usable; see connectState(). */
    enum class ConnectState { Idle, Connecting, Ready, Refused };

    /**
     * The connection progress, for holding the title screen until slot data has arrived.
     * Idle: the client is not initialized (no connection was started). Connecting: initialized
     * and the status is Disconnected or Connected (slot data may not have arrived yet). Ready:
     * the status is Authenticated (the library applies slot data before that). Refused: the server
     * refused the connection. Game thread only.
     */
    ConnectState connectState() const;

    /**
     * Gets the current player ID.
     * @return Player ID, or -1 if not connected
     */
    int getPlayerId() const;

    /** The local slot: the authenticated one (or the test override), else the slot the
     * received-items ledger was last bound to, so a brief reconnect still names the Gauntlet
     * player; -1 when neither is known. Game thread only. */
    int localSlot() const {
        const int slot = ownSlot();
        return slot >= 0 ? slot : m_received.slot();
    }

    /** The players of this connection by slot; empty when not initialized. A copy; thread-safe. */
    std::map<int, ap::Player> playerList() const;

    /**
     * Everything the server has sent on this connection: room info, players, slot data, checked
     * and missing locations, received items, scouted locations and item transfers. Empty when
     * the client is not initialized. Returns a copy; thread-safe.
     */
    std::optional<ap::SessionSnapshot> serverData() const;

    /** Every item transfer of this connection with its sender and receiver, in arrival order.
     * Empty when the client is not initialized. Thread-safe. */
    std::vector<ap::ItemTransfer> itemTransfers() const;

    /** Item and location names from the data package; empty when unknown or not initialized. */
    std::string itemName(const std::string& game, int64_t itemId) const;
    std::string locationName(const std::string& game, int64_t locationId) const;

    /**
     * Sends a location check to the server.
     * @param locationId The ID of the location being checked
     */
    void sendLocationCheck(int64_t locationId);

    /**
     * The single guarded entry point for reporting a visited location. No-op unless Archipelago
     * mode is selected, the connection is authenticated (connectState() == Ready), and
     * locationId is a valid location in the seed. Sends at most once per session: a
     * CheckedLocations set (bound to the connection's seed/slot and persisted) dedupes, and the
     * id is recorded before the send so a checkpoint rewind cannot double-send. Game thread only.
     *
     * `obtained` is true only when the player was just handed this location's item in-game (it
     * was picked up, or a trap spawned). The first such check of a location whose assigned item
     * is one of ours records an expected echo of that item, before the send, so the server's
     * echo is not applied a second time. A check that does not hand over its item (a visit, a
     * beaten level) leaves `obtained` false and its item is applied when it arrives.
     */
    void checkLocation(int64_t locationId, bool obtained = false);

    /** Binds the dedupe set to the given session identity (seed + slot). Game thread only. */
    void bindCheckedSession(std::string seed, int slot);

    /** The checked-locations set as JSON, for the game layer to persist. Game thread only. */
    std::string checkedLocationsJson() const;

    /** Loads a persisted checked-locations payload; ignored unless it matches the bound
     * session. Returns true when applied. Game thread only. */
    bool loadCheckedLocations(const std::string& json);

    /**
     * Loads the persisted received-items ledger. Only the first call per process counts (the
     * in-memory ledger is newer than any file), and it marks the ledger loaded even when the
     * file was missing or foreign, which releases the held receipts. An empty or foreign
     * payload leaves a fresh ledger. Returns true when a payload was applied. Call after the
     * session is bound. Game thread only.
     */
    bool loadReceivedLedger(const std::string& json);

    /** The received-items ledger as JSON, for the game layer to persist. Game thread only. */
    std::string receivedLedgerJson() const;

    /**
     * Feeds the receipts queued by the network thread through the ledger. Does nothing until
     * the connection's session is bound and the ledger is loaded; receipts arriving earlier
     * are held in order. Called once per frame from updateDebugInfo. Game thread only.
     */
    void pumpReceipts();

    /** The items waiting to be applied to the party, in receipt order; empties the queue. They
     * stay queued (and persisted) while no scene asks for them. Game thread only. */
    std::vector<PendingItem> takePendingItems();

    /** The item mapping with Archipelago id itemId (chest-content or progression), or nullptr.
     * The pointer stays valid for the lifetime of the program. */
    static const ItemMapping* findItemMappingById(int64_t itemId);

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

    /**
     * The chest location of level levelName (compared case-insensitively) whose
     * ItemInstance index is instanceId, or nullptr when that instance is not a location.
     * The pointer stays valid for the lifetime of the program.
     */
    static const LocationInfo* findLocation(std::string_view levelName, int64_t instanceId);

    /** The location with Archipelago id locationId (any kind), or nullptr. Valid for the life of
     * the program. */
    static const LocationInfo* findLocationById(int64_t locationId);

    /** Slot data keys of the three progression toggles. Each value is a JSON boolean or an
     * integer where non-zero means on. Anything else, or no value, means off. */
    static constexpr std::string_view kLevelUnlockItemsKey = "level_unlock_items";
    static constexpr std::string_view kRealmUnlockItemsKey = "realm_unlock_items";
    static constexpr std::string_view kShardRandomizationKey = "shard_item_randomization";

    /** Slot data key for the gargoyle key location randomization toggle. Same encoding as the
     * other toggles (JSON boolean or non-zero integer); absent/invalid means off. Unlike the
     * three progression toggles it does not feed ProgressionState: it only gates gargoyle key
     * scouting and in-level replacement. */
    static constexpr std::string_view kGargoyleKeyRandomizationKey = "gargoyle_key_randomization";

    /** Slot data key for the legend item location randomization toggle. Same encoding as the
     * other toggles (JSON boolean or non-zero integer); absent/invalid means off. Like the
     * gargoyle key toggle it does not feed ProgressionState: it only gates legend item
     * scouting and in-level replacement. */
    static constexpr std::string_view kLegendRandomizationKey = "legend_randomization";

    /** Slot data key for the barrel item location randomization toggle. Same encoding as the
     * other toggles (JSON boolean or non-zero integer); absent/invalid means off. Like the
     * gargoyle key and legend toggles it does not feed ProgressionState: it only gates barrel
     * location scouting and in-level replacement. */
    static constexpr std::string_view kBarrelRandomizationKey = "barrel_randomization";

    /** Slot data key for the chest item location randomization toggle. Same encoding as the
     * other toggles (JSON boolean or non-zero integer); absent/invalid means off. Unlike the
     * three progression toggles it does not feed ProgressionState: it only gates chest
     * location scouting and in-level placement. Note: unlike other location types, chests
     * were historically randomized unconditionally; this toggle makes them opt-in. */
    static constexpr std::string_view kChestRandomizationKey = "chest_randomization";

    /**
     * The 69 progression items (shards, realm unlocks, level unlocks) keyed by name. They are not
     * part of getAllItemMappings() (the chest-content items); getItemMapping() finds both.
     */
    static const std::map<std::string, ItemMapping>& getProgressionItemMappings();

    /**
     * What the seed turned on and what the player owns, as a copy. All off and empty when there
     * is no active client or Archipelago mode was not selected. Cheap enough to call every
     * frame. Game thread only (it reads the mode flag).
     *
     * While a connection is (re)starting, options and owned items are briefly reset and then
     * refilled; the revision changes on both. Consumers must tolerate a revision change (the
     * tower poll only ever opens things).
     */
    static ProgressionAccess progression();

    /**
     * A level was just beaten (realm id and place in the realm, as recordLevelBeaten gets
     * them). When Archipelago mode is selected and the seed has that location, logs the
     * detection, sends the "beat level" location check (via checkLocation: deduped per session,
     * and only once the connection is Ready), and returns its location id; otherwise nullopt.
     */
    static std::optional<int64_t> notifyLevelBeaten(int32_t realmId, int32_t levelIndex);

    /**
     * A character's count of crystal gate `gate` just reached its threshold. For gates 2 to 8,
     * under the same conditions as notifyLevelBeaten, logs the detection, sends the "crystal type
     * complete" location check (via checkLocation: deduped per session, only when Ready) and
     * returns its location id; nullopt for gate 1 and anything else.
     */
    static std::optional<int64_t> notifyCrystalTypeComplete(int32_t gate);

    // Called when a realm boss falls. The seed decides: if this seed offers that realm's mirror
    // shard location the check is reported and the shard comes back as an item; if it does not,
    // the game grants its own mirror shard into the session set and nothing is reported. The
    // world's shard option decides nothing. Orders with no mirror shard (the tower, the
    // battlefield) are ignored. Returns the reported location id, if any (Spec FR-007, FR-009).
    static std::optional<int64_t> notifyShardEarned(int32_t order);

    // Grants one of the game's own mirror shards into the session set. False outside an
    // Archipelago session, for an order with no shard, or when the shard is already held.
    static bool grantShard(int32_t order);

    /**
     * A boss was just defeated (its WorldLayout bossType). When Archipelago mode is selected,
     * the client is connected, the boss is a goal boss (currently only the Lich, bossType 41),
     * and the goal has not already been reported this session, reports goal completion via
     * completeStory() (the CLIENT_GOAL status update), sets the once-per-session guard, and
     * returns the bossType. Returns nullopt in every other case; a defeat while not connected does
     * not use up the guard. The guard is reset on each (re)connection, so a reconnect can report
     * again. Game thread only.
     */
    static std::optional<int32_t> notifyBossDefeated(int32_t bossType);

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
     * would run ~ArchipelagoClient (-> the session shutdown) during static destruction, possibly
     * after the library's own state is gone. Call shutdownSession() from the application teardown
     * instead. Game thread only.
     */
    static ArchipelagoClient& session();

    /** Shuts down the session client if one was created (stops the network thread). Idempotent. */
    static void shutdownSession();

    /**
     * TEST ONLY: returns the session client, if any, to a pristine state (shut down, mode off,
     * not the active client) so tests can assume no active client.
     */
    static void resetSessionForTest();
    /**
     * TEST ONLY: the transport init() hands to the library. An empty function restores the
     * default (a real WebSocket). Game thread only.
     */
    static void setTransportFactoryForTest(std::function<std::unique_ptr<ap::Transport>()> factory);
    /** TEST ONLY: the folder init() gives the library for its data package cache. An empty path
     * restores the default (.datapkg-cache in the working directory). Game thread only. */
    static void setDataPackageDirForTest(std::filesystem::path dir);

    /**
     * Whether Archipelago was chosen as the game mode at the start menu.
     * @return true if Archipelago mode was selected, false otherwise
     */
    bool archipelagoModeSelected() const { return m_archipelagoModeSelected; }

    /** Records that Archipelago was chosen as the game mode at the start menu. */
    void setArchipelagoModeSelected(bool selected) { m_archipelagoModeSelected = selected; }

    /**
     * Gets the name of the item Archipelago assigned to a location, as cached from scouting.
     * Thread-safe (the cache is filled from the network thread).
     * @param locationId Archipelago location id (LocationInfo::archipelagoId)
     * @return The assigned item name, or an empty string if nothing has been cached yet
     */
    std::string assignedItemName(int64_t locationId) const;

    /** Slot data key under which the world lists the location ids that exist in the seed. */
    static constexpr std::string_view kValidLocationsKey = "valid_locations";

    /**
     * Scouts (non-hint) the chest and runestone locations that exist in the seed
     * (scoutableLocationIds()) so
     * the server reports the item placed at each one; replies arrive asynchronously via
     * onLocationInfo and fill the cache read by assignedItemName(). Sends a single
     * a location scout with create_as_hint off. Never scouts an id the seed did not report
     * as valid: the server raises on unknown locations and drops the whole request.
     *
     * Prefer pollScouts(): calling this before the connection is Authenticated yields item names
     * the data package cannot resolve yet.
     * @return true only if the scout was sent without throwing; false when not
     *         connected, when there is nothing valid to scout, or when the send failed
     */
    bool requestChestLocationScouts();

    /**
     * Sends the chest scouts once per connection. Checks, in order, that the client is
     * initialized and that the connection status is Authenticated (the library only reaches that
     * state after the data package is loaded and after slot data has been applied, so item
     * names resolve and the valid locations are known); otherwise does nothing. When the seed
     * reported no valid locations, logs one warning and sends nothing, so chests stay vanilla.
     * If the send fails (requestChestLocationScouts() returns false) the one-shot flag is reset
     * so a later poll retries. Every (re)connection resets the flag (see onItemClear), so a
     * reconnect scouts again. Must be called periodically (e.g. once per frame) from the game
     * thread, e.g. alongside updateDebugInfo(); it is not thread-safe against shutdown().
     */
    void pollScouts();

    /**
     * The location ids to scout: the seed's valid locations (slot data kValidLocationsKey)
     * that are also known chest or runestone locations. Empty when the seed reported none.
     * Thread-safe.
     */
    std::set<int64_t> scoutableLocationIds() const;

    /** True once this connection's slot data provided a usable valid-location list. Thread-safe. */
    bool validLocationsReceived() const;

    /** Whether the seed turned on gargoyle key location randomization. Thread-safe. */
    bool gargoyleKeyRandomization() const;

    /** Whether the seed turned on legend item location randomization. Thread-safe. */
    bool legendRandomization() const;

    /** Whether the seed turned on barrel item location randomization. Thread-safe. */
    bool barrelRandomization() const;

    /** Whether the seed turned on chest item location randomization. Thread-safe. */
    bool chestRandomization() const;

    /** True when the seed reported locationId as valid on this connection. Thread-safe. */
    bool isValidLocation(int64_t locationId) const;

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
     * Like applyChestOverrides, for the standing runestones of levelName. Only runestone
     * locations the seed reported as valid are resolved; any other stays vanilla. Calls applyOne
     * with the runestone's ItemInstance id and the item to put there.
     */
    void applyRunestoneOverrides(std::string_view levelName, const ChestOverrideFn& applyOne);

    /**
     * Like applyRunestoneOverrides, for the standing gargoyle key pickups of levelName. Resolves
     * a location only when gargoyle key randomization is on and the seed reported the location as
     * valid; any other stays vanilla. Calls applyOne with the pickup's ItemInstance id and the
     * item to put there.
     */
    void applyGargoyleKeyOverrides(std::string_view levelName, const ChestOverrideFn& applyOne);
    /**
     * Like applyGargoyleKeyOverrides, for the Gargoyle mini-bosses of levelName that leave a
     * Gargoyle key. Resolves a location only when gargoyle key randomization is on and the seed
     * reported the location as valid; any other stays vanilla. Calls applyOne with the
     * mini-boss's ItemInstance id (its layout index) and the item it should drop.
     */
    void applyGargoyleBossOverrides(std::string_view levelName, const ChestOverrideFn& applyOne);

    /**
     * Like applyGargoyleKeyOverrides, for the standing legend items of levelName. Resolves a
     * location only when legend randomization is on and the seed reported the location as valid;
     * any other stays vanilla. Calls applyOne with the legend item's ItemInstance id and the item
     * to put there.
     */
    void applyLegendOverrides(std::string_view levelName, const ChestOverrideFn& applyOne);

    /**
     * Like applyLegendOverrides, for the item-holding barrels of levelName. Resolves a location
     * only when barrel randomization is on and the seed reported the location as valid; any other
     * stays vanilla. Calls applyOne with the barrel's ItemInstance id and the item to put there.
     */
    void applyBarrelOverrides(std::string_view levelName, const ChestOverrideFn& applyOne);

    /**
     * The stand-in applyGenericOverrides hands its callback: the generic Archipelago model, a
     * pickup of record "ARCHIPELAGO" that is taken and grants nothing. It has Archipelago item
     * id 0 and is in no mapping table (getItemMapping and findItemMappingById never return it).
     */
    static const ItemMapping& genericItemMapping();

    /**
     * Visits the locations of levelName and the given type (kLocationTypeChest, Barrel,
     * Runestone, GargoyleKey or Legend) whose item has no in-game equivalent: another player's
     * item, and the player's own shard, realm unlock and level unlock items (flag items). The
     * same gates apply as for the apply*Overrides passes: the mode, a known own slot, the
     * type's randomization setting and the seed's valid locations. Calls applyOne with the
     * location's ItemInstance id and genericItemMapping(); a false return keeps the location
     * vanilla. Does nothing for an empty levelName or applyOne. Game thread only.
     */
    void applyGenericOverrides(std::string_view levelName, int32_t type,
                               const ChestOverrideFn& applyOne);

    /** Whether any chest, barrel, runestone, legend or gargoyle key location of levelName
     * would be visited by applyGenericOverrides now, so the level knows to load the model.
     * Has no side effects. */
    bool hasGenericItems(std::string_view levelName) const;

    /**
     * The sorted, de-duplicated in-game record names (ItemMapping::recordName) of the items
     * assigned to our own chests and valid runestones in levelName, resolved exactly as the
     * apply passes do
     * (mapped names of this player's slot only). Empty when the mode is not selected, the
     * level name is empty or our own slot is unknown. Has no side effects.
     */
    std::vector<std::string> assignedRecordNames(std::string_view levelName) const;

    /** Own slot used by the TEST-ONLY tests; the default player of cacheAssignmentForTest. */
    static constexpr int kTestOwnSlot = 1;

    /** TEST ONLY: injects a location assignment without a live server. */
    void cacheAssignmentForTest(int64_t locationId, const std::string& itemName,
                                int player = kTestOwnSlot, int flags = 0);

    /**
     * TEST ONLY: overrides the own slot normally derived from the connection. Slots <= 0
     * are treated as unknown, like a real unauthenticated client.
     */
    void setOwnSlotForTest(int slot) { m_ownSlotOverride = slot; }

    /**
     * TEST ONLY: makes connectState() return state instead of the real connection progress;
     * std::nullopt restores the real value. Game thread only.
     */
    void setConnectStateForTest(std::optional<ConnectState> state) {
        m_connectStateOverride = state;
    }

    /** TEST ONLY: feeds items through the same handler as the library's location-info callback. */
    static void ingestLocationInfoForTest(const std::vector<ap::ScoutedLocation>& items);

    /** TEST ONLY: feeds raw slot data JSON through the valid-locations slot data handler. */
    static void ingestValidLocationsForTest(const std::string& json);

    /** TEST ONLY: runs the handler the library calls at the start of every (re)connection. */
    static void ingestItemClearForTest();

    // TEST ONLY: runs the deferred mirror shard pass a game frame would run. Tests use it instead
    // of waiting for updateDebugInfo.
    void drainDeferredShardsForTest() { reportDeferredShards(); }

    /** TEST ONLY: feeds one progression toggle (raw JSON text) through its slot data handler. */
    static bool ingestSlotOptionForTest(std::string_view key, const std::string& json);

    /** TEST ONLY: runs the handler the library calls for every item the player owns. */
    static void ingestItemReceivedForTest(int64_t itemId, int senderSlot = -1);

    /** TEST ONLY: calls observer with the id of each location a notify... call detects; an
     * empty function removes it. Nothing is stored. */
    static void setDetectionObserverForTest(std::function<void(int64_t)> observer);

    /** TEST ONLY: whether pollScouts() considers this connection's scouts handled. */
    bool scoutsRequestedForTest() const { return m_scoutsRequested.load(); }

    /** TEST ONLY: marks this connection's scouts as handled, as a completed poll would. */
    void markScoutsRequestedForTest() { m_scoutsRequested.store(true); }

    /** TEST ONLY: observes every id checkLocation would send (instead of sending it to the server).
     */
    void setSendObserverForTest(std::function<void(int64_t)> observer);

    /** TEST ONLY: observes every goal report completeStory() would make (instead of sending
     * it to the server). An empty function removes it. */
    void setGoalObserverForTest(std::function<void()> observer);

private:
    // Reports mirror shard checks that were deferred while the connection was down.
    void reportDeferredShards();

    bool m_initialized = false;
    std::unique_ptr<ap::Session> m_session; // set while initialized; game thread only
    bool m_connected = false;
    bool m_debugMode = false;  // Track if we're in debug print mode
    bool m_debugInfoPrinted = false;  // Track if we've already printed info
    bool m_archipelagoModeSelected = false; // game thread only
    // One-shot guard for pollScouts(); reset on the network thread at every (re)connection.
    std::atomic<bool> m_scoutsRequested{false};

    // Location ids the seed reported in slot data; written on the network thread (slot data
    // and item-clear callbacks), read on the game thread.
    mutable std::mutex m_validMutex;
    std::unordered_set<int64_t> m_validLocations;
    bool m_validReceived = false; // guarded by m_validMutex
    std::atomic<bool> m_gargoyleKeyRandomization{false}; // network-written, read anywhere
    std::atomic<bool> m_legendRandomization{false};      // network-written, read anywhere
    std::atomic<bool> m_barrelRandomization{false};      // network-written, read anywhere
    std::atomic<bool> m_chestRandomization{false};       // network-written, read anywhere

    // Mirror shard orders earned while the connection was down, by tower order. Set on the game
    // thread when a boss falls, cleared on the network thread when a new session's Connected
    // packet wipes the session, drained on the game thread (Spec FR-008, FR-014).
    std::atomic<uint16_t> m_deferredShards{0};

    // location id -> assigned item name; written on the network thread, read on the game thread
    mutable std::mutex m_assignmentsMutex;
    std::unordered_map<int64_t, LocationAssignment> m_locationAssignments;
    ProgressionState m_progression; // options and owned items; written on the network thread
    CheckedLocations m_checked;     // game thread only
    ReceivedLedger m_received;      // game thread only
    bool m_ledgerLoaded = false;    // game thread only
    // Receipts from the network thread, in server order. The position is counted since the
    // connection's item-clear, which reproduces the slot's append-only list.
    std::mutex m_inboxMutex;
    std::vector<Receipt> m_inbox;
    int64_t m_receiptCount = 0; // guarded by m_inboxMutex
    // Set on the game thread when the session is bound, reset on the network thread at every
    // (re)connection (onItemClear), like m_sessionBound.
    std::atomic<bool> m_receiptsBound{false};
    std::function<void(int64_t)> m_sendObserver; // TEST ONLY, game thread only
    std::function<void()> m_goalObserver;        // TEST ONLY, game thread only
    // One-shot bind-on-connect guard; set on the game thread (pollScouts), reset on the network
    // thread at every (re)connection (onItemClear), like m_scoutsRequested.
    std::atomic<bool> m_sessionBound{false};
    // One-shot guard for notifyBossDefeated(); set on the game thread after a connected report,
    // reset on the network thread at every (re)connection (onItemClear), like m_scoutsRequested.
    std::atomic<bool> m_goalReported{false};
    // isConnected(), except that a TEST-ONLY connect state override (Ready = connected) wins.
    bool connectedForGoal() const;
    std::optional<int> m_ownSlotOverride; // TEST ONLY, game thread only
    std::optional<ConnectState> m_connectStateOverride; // TEST ONLY, game thread only
    bool m_loggedUnknownSlot = false;                   // game thread only

    // Own slot for chest matching: -1 (unknown) unless Authenticated and the id is > 0.
    // getPlayerId() itself is unchanged (the library reads -1 before the Connected packet).
    int ownSlot() const;
    // Resolves one location to the item to place, or nullptr. When logSkips is set the reason is
    // logged at trace level (only the apply pass sets it, so a level start logs once).
    const ItemMapping* resolveOverride(const LocationInfo& location, int ownSlot,
                                       bool logSkips) const;
    // Visits every location of levelName and the given type (case-insensitive) with its resolved
    // item (nullptr when vanilla or slot < 0); the one resolution shared by the apply passes and
    // assignedRecordNames. A runestone the seed did not list resolves to nullptr.
    void forEachLevelLocation(std::string_view levelName, int32_t type, int slot, bool logSkips,
                              const std::function<void(const std::string&, const LocationInfo&,
                                                       const ItemMapping*)>& visit) const;
    // The apply pass shared by chests and runestones; label names the kind in the summary log.
    void applyOverrides(std::string_view levelName, int32_t type, std::string_view label,
                        const ChestOverrideFn& applyOne);

    // Why a location of the given type cannot be swapped (its randomization setting is off, or
    // the seed does not list it), or an empty view when it can. forEachLevelLocation and the
    // generic pass both use it, so the gates exist once.
    std::string_view swapBlockedReason(int32_t type, const LocationInfo& location) const;
    // Whether the location's assigned item has no in-game equivalent (see applyGenericOverrides).
    bool wantsGenericArt(const LocationInfo& location, int slot) const;
    void forEachGenericLocation(
        std::string_view levelName, int32_t type, int slot,
        const std::function<void(const std::string&, const LocationInfo&)>& visit) const;

    // Stores a batch under a single lock acquisition.
    void storeAssignments(const std::vector<ap::ScoutedLocation>& items);
    void clearAssignments();

    // Replaces the valid-location set (received = true) or clears it (received = false).
    void storeValidLocations(std::unordered_set<int64_t> ids, bool received);

    // Library callback handlers
    // Records the expected echo of the item this location holds, when it is one of ours.
    void noteLocalObtain(int64_t locationId);
    static void onItemClear();
    static void onValidLocations(const std::string& json);
    static void onLevelUnlockOption(const std::string& json);
    static void onRealmUnlockOption(const std::string& json);
    static void onShardOption(const std::string& json);
    static void onGargoyleKeyOption(const std::string& json);
    static void onLegendOption(const std::string& json);
    static void onBarrelOption(const std::string& json);
    static void onChestOption(const std::string& json);
    // The handler for a progression toggle's slot data key, or nullptr for an unknown key. The
    // single key -> handler mapping, used by init() and ingestSlotOptionForTest().
    static void (*optionHandler(std::string_view key))(const std::string&);
    static void applyOption(ProgressionState::Option option, std::string_view key,
                            const std::string& json);
    // Logs and returns locationId when it is a known location the seed has; else nullopt.
    std::optional<int64_t> detectLocation(int64_t locationId) const;
    static void onItemReceived(int64_t itemId, bool notifyPlayer, int senderSlot = -1);
    static void onLocationChecked(int64_t locationId);
    static void onLocationInfo(const std::vector<ap::ScoutedLocation>& items);
};

} // namespace gdl::archipelago
