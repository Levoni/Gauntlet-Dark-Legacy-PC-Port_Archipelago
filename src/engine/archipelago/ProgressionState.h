#pragma once

#include <cstdint>
#include <mutex>

namespace gdl::archipelago {

/**
 * A copy of what the seed turned on and what the player owns, safe to read on any thread and
 * cheap to pass around. Everything is off and empty unless the client is in Archipelago mode
 * (ArchipelagoClient::progression() returns a default one otherwise).
 */
struct ProgressionAccess {
    // Level portals and realm doors need their unlock items. Never stored by ProgressionState:
    // ArchipelagoClient::progression() sets both for every Archipelago session (the server
    // always places these items), and they stay false outside one.
    bool levelUnlocks = false;
    bool realmUnlocks = false;
    // The world's `shard_item_randomization` slot option. Logged for support only; it must not
    // decide shard behaviour (Spec FR-003).
    bool shards = false;
    // True while the running session is an Archipelago game. Stamped by
    // ArchipelagoClient::progression(), never by ProgressionState. Every shard reader uses this
    // instead of an option flag: the seed decides which shards are locations, not the client
    // (Spec FR-002).
    bool active = false;
    uint16_t realmMask = 0;    ///< bit g (1 to 8): the realm door of crystal gate g is owned
    uint16_t shardMask = 0;    ///< bit o (1 to 10): the shard of tower order o is owned
    uint64_t levelMask = 0;    ///< bit k: the unlock of level slot k (levelRows order) is owned
    uint32_t revision = 0;     ///< changes whenever any of the above does

    /** Whether the unlock item of the level at (realm id, place in realm) is owned. */
    bool levelOwned(int32_t realmId, int32_t index) const;
    /** Whether the realm-door item of crystal gate `gate` (1 to 8) is owned. */
    bool realmOwned(int32_t gate) const;
    bool operator==(const ProgressionAccess&) const = default;
};

/** The mutable, mutex-guarded source of ProgressionAccess snapshots. */
class ProgressionState {
public:
    enum class Option { Shards };

    void setOption(Option option, bool enabled);
    /** Records an owned item. False for ids outside the progression blocks and for repeats. */
    bool addItem(int64_t itemId);
    // Grants one of the game's own mirror shards into the session set (Spec FR-010): used when
    // the seed does not offer that realm's mirror shard location, and by the developer console.
    // `order` is the tower's shard order, 1 to archipelago::kShardItemCount. True when the bit
    // was new.
    bool grantShard(int32_t order);
    /** Forgets the owned items; the options stay. */
    void clearItems();
    /** Forgets the owned items and turns every option off. */
    void reset();
    ProgressionAccess access() const;

private:
    mutable std::mutex m_mutex;
    ProgressionAccess m_access;
};

} // namespace gdl::archipelago
