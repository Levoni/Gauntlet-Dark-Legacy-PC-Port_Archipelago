#pragma once

#include "engine/core/Types.h"

#include "game/characters/Relics.h"

namespace gdl::game {

/**
 * How readers of a character's shards see them. In an Archipelago session the shards are the
 * session's one set for the whole party, whatever the seed's shard option says; in a local or
 * netplay game they are the ones the character earned. The tower's window ceremony, the HUD,
 * the inventory panel, Sumner's hints, the rune meter and the console all read through these.
 */
u16 shardsSeen(const Relics& relics);

/** Whether the shard of tower order `order` (0 to 15) is seen. */
bool shardSeen(const Relics& relics, s32 order);

/** A copy of `relics` whose shards, and pending shards, are the seen ones. */
Relics relicsSeen(const Relics& relics);

/**
 * In an Archipelago session, adds every shard the session holds that the character lacks, as
 * newly earned (so the window ceremony plays on the next return to the tower). True if any was
 * added; always false in a local or netplay game.
 */
bool addOwnedShards(Relics& relics);

} // namespace gdl::game
