#pragma once

#include <span>
#include <string_view>

#include "engine/assets/WorldLayout.h"
#include "engine/core/Types.h"

namespace gdl::game {

/** The item records Archipelago mode appends to a level's item table: one per mapped
 * Archipelago item plus the CHEST and CHESTEXP containers, sorted by record name.
 *
 * The values are baked from LEVELT2's item table (the first record of each name), so a chest
 * can hold any mapped item whatever level it stands in. Names are unique and no record is a
 * choice list. The span stays valid for the life of the program. */
std::span<const ItemInfo> archipelagoItemInfos();

/** The index into archipelagoItemInfos() of the record called @p name, or -1 when the table
 * has none. Names are the upper-case record names, such as "TREAS_GOLD". */
s32 findArchipelagoItem(std::string_view name);

} // namespace gdl::game
