#include "game/players/ProgressionView.h"

#include "engine/archipelago/ArchipelagoClient.h"
#include "engine/archipelago/ProgressionItems.h"

namespace gdl::game {

namespace {
constexpr s32 kMostShardOrder = 15; // Relics::shards is a u16, a bit per order
}

u16 shardsSeen(const Relics& relics) {
    const archipelago::ProgressionAccess items = archipelago::ArchipelagoClient::progression();
    return items.shards ? items.shardMask : relics.shards;
}

bool shardSeen(const Relics& relics, s32 order) {
    if (order < 0 || order > kMostShardOrder) {
        return false;
    }
    return (shardsSeen(relics) & (1U << static_cast<u32>(order))) != 0;
}

Relics relicsSeen(const Relics& relics) {
    const archipelago::ProgressionAccess items = archipelago::ArchipelagoClient::progression();
    if (!items.shards) {
        return relics;
    }
    Relics seen = relics;
    seen.shards = items.shardMask;
    seen.pendingShards = static_cast<u16>(relics.pendingShards & items.shardMask);
    return seen;
}

bool addOwnedShards(Relics& relics) {
    const archipelago::ProgressionAccess items = archipelago::ArchipelagoClient::progression();
    if (!items.shards) {
        return false;
    }
    bool added = false;
    for (s32 order = 1; order <= archipelago::kShardItemCount; ++order) {
        if ((items.shardMask & (1U << static_cast<u32>(order))) != 0) {
            added = relics.addShard(order) || added;
        }
    }
    return added;
}

} // namespace gdl::game
