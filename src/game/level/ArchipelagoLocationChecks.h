#pragma once

#include <cstdint>
#include <string_view>

namespace gdl::game {

/** Resolves (levelName, layout instanceId) to its Archipelago location and reports it checked,
 * enforcing the location type's randomization toggle. No-op when there is no active client, no
 * matching location, the type's toggle is off, or ArchipelagoClient::checkLocation refuses it
 * (mode off / not Ready / not a valid seed location / already checked). Callers report a
 * location only when its item was just handed to the player in-game, so the check also records
 * an expected echo of that item (see ArchipelagoClient::checkLocation). Pass obtained = false
 * for a location reported without handing over its item (a chest destroyed with its item
 * still inside). Game thread only. */
void checkLevelLocation(std::string_view levelName, int64_t instanceId, bool obtained = true);

} // namespace gdl::game
