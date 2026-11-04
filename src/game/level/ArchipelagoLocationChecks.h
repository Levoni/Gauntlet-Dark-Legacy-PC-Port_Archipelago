#pragma once

#include <cstdint>
#include <string_view>

namespace gdl::game {

/** Resolves (levelName, layout instanceId) to its Archipelago location and reports it checked,
 * enforcing the location type's randomization toggle. No-op when there is no active client, no
 * matching location, the type's toggle is off, or ArchipelagoClient::checkLocation refuses it
 * (mode off / not Ready / not a valid seed location / already checked). Game thread only. */
void checkLevelLocation(std::string_view levelName, int64_t instanceId);

} // namespace gdl::game
