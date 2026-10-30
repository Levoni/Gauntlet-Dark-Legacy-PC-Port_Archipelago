#pragma once

#include <string_view>

namespace gdl::game {

/** The item archive (relative to the unpacked root, such as "ITEMS/LEVELB") holding the figure of
 * an Archipelago table record the POWERUPS archive lacks, or an empty view when POWERUPS (or no
 * pickup art at all, as for CHEST, DEATH and TIMEBOMB) already serves it. Only the 13 runestones
 * need one; each is taken from the smallest retail archive that holds its tree. */
std::string_view archipelagoArtArchive(std::string_view recordName);

/** Test seam: serves @p recordName from @p archive instead (an empty one for no art at all). */
void setArchipelagoArtArchiveForTest(std::string_view recordName, std::string_view archive);
/** Test seam: drops every override set by setArchipelagoArtArchiveForTest. */
void resetArchipelagoArtArchivesForTest();

} // namespace gdl::game
