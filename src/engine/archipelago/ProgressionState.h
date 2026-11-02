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
    bool levelUnlocks = false; ///< slot option: level portals need their unlock items
    bool realmUnlocks = false; ///< slot option: realm doors need their unlock items
    bool shards = false;       ///< slot option: shard readers use the owned shard items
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
    enum class Option { LevelUnlocks, RealmUnlocks, Shards };

    void setOption(Option option, bool enabled);
    /** Records an owned item. False for ids outside the progression blocks and for repeats. */
    bool addItem(int64_t itemId);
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
