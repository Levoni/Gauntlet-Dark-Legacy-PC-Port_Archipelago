#pragma once

#include <cstdint>
#include <string_view>

#include "engine/core/Types.h"

namespace gdl::game {

class Breakables;
class Chests;
class PartyHud;

/** Resolves (levelName, layout instanceId) to its Archipelago location and reports it checked,
 * enforcing the location type's randomization toggle. No-op when there is no active client, no
 * matching location, the type's toggle is off, or ArchipelagoClient::checkLocation refuses it
 * (mode off / not Ready / not a valid seed location / already checked). Callers report a
 * location only when its item was just handed to the player in-game, so the check also records
 * an expected echo of that item (see ArchipelagoClient::checkLocation). Pass obtained = false
 * for a location reported without handing over its item (a chest destroyed with its item
 * still inside). Game thread only. */
void checkLevelLocation(std::string_view levelName, int64_t instanceId, bool obtained = true);

/** Reports the location a taken pickup stands for. @p item is the placed item number taken.
 * It stands for the chest that holds it, else the barrel that dropped it (the seed's item was
 * handed over only if the barrel was swapped to it; a listed barrel that kept its vanilla
 * contents leaves the server's item to arrive by echo), else the floor location whose layout
 * instance is @p placedInstance (-1 for a pickup that is not a layout instance). A pickup that
 * is no location sends nothing. @p granted is false for a pickup that handed the player nothing
 * (the generic Archipelago model): the check is then reported without recording an expected
 * echo, so the server's item still arrives. Game thread only. */
void checkTakenPickupLocation(std::string_view levelName, const Chests& chests,
                              const Breakables& barrels, usize item, int64_t placedInstance,
                              bool granted = true);

/** Reports the location of the item-holding barrel at roster @p barrelIndex when breaking it
 * let an enemy out (Death) instead of placing a pickup, so no later pickup will report it.
 * The barrel's item was not handed to the player, so the server's echo of it is still applied.
 * No-op for an out-of-range index, a barrel that holds no item, or any gate
 * checkLevelLocation enforces. Game thread only. */
void checkBarrelEnemyRelease(std::string_view levelName, const Breakables& barrels,
                             usize barrelIndex);

/** Records what a taken pickup handed the player into the HUD's receipt log: the Archipelago
 * name of the item at the location the pickup stands for, in `player`'s box, and the shared
 * message panel's "{Gauntlet player} sent {item} to {its owner}" line. Records nothing
 * when the pickup stands for no location, when its type's randomization is off, when the barrel
 * kept its vanilla contents or otherwise handed over nothing (the seed's item still arrives by
 * echo, and that path logs it), when the item has not been scouted yet, or when there is no
 * client. Game thread only. */
void logTakenPickupReceipt(PartyHud& hud, s32 player, std::string_view levelName,
                           const Chests& chests, const Breakables& barrels, usize item,
                           int64_t placedInstance);

} // namespace gdl::game
