#pragma once
#include <map>
#include <string>
#include <string_view>

#include "engine/archipelago/ApTypes.h"
#include "engine/archipelago/ArchipelagoClient.h"
#include "engine/archipelago/ItemPriority.h"

#include "game/hud/ItemMessagePanel.h"

namespace gdl::game {

/** The players of the multiworld by slot, as ArchipelagoClient::playerList() returns them. */
using PlayerRoster = std::map<int, archipelago::ap::Player>;

/** How a message names a slot: the player's alias, else their slot name, else "Player {slot}";
 * "Another player" when there is no slot at all (-1). */
std::string playerLabel(const PlayerRoster& players, int slot);

/**
 * The message for an item the local party just collected: the Gauntlet player (`ownSlot`) is the
 * sender and the owner of the item (`assignment.player`) the receiver. An item of our own world
 * takes its priority from the game's item table; any other item, or one the table does not know,
 * from the scout flags.
 */
ItemMessagePanel::Message pickupMessage(const archipelago::LocationAssignment& assignment,
                                        int ownSlot, const PlayerRoster& players);

/** The message for an item the server sent the Gauntlet player (`ownSlot`) from `senderSlot`. */
ItemMessagePanel::Message receivedMessage(int senderSlot, std::string_view itemName,
                                          archipelago::ItemPriority priority, int ownSlot,
                                          const PlayerRoster& players);

} // namespace gdl::game
