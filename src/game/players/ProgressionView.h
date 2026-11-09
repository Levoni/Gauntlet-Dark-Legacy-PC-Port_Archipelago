#pragma once

#include "engine/core/Types.h"

#include "game/characters/Relics.h"

namespace gdl::game {

/**
 * How readers of a character's shards see them. With the seed's shard randomization on, the
 * shards are the owned Archipelago shard items (one set for the whole party); otherwise they are
 * the ones the character earned. The tower's window ceremony, the HUD, the inventory panel,
 * Sumner's hints and the rune meter all read through these.
 */
u16 shardsSeen(const Relics& relics);

/** Whether the shard of tower order `order` (0 to 15) is seen. */
bool shardSeen(const Relics& relics, s32 order);

/** A copy of `relics` whose shards, and pending shards, are the seen ones. */
Relics relicsSeen(const Relics& relics);

/**
 * With shard randomization on, adds every owned shard the character lacks as newly earned
 * (so the window ceremony plays on the next return to the tower). True if any was added;
 * always false with the option off.
 */
bool addOwnedShards(Relics& relics);

} // namespace gdl::game
