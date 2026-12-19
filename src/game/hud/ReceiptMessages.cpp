#include "game/hud/ReceiptMessages.h"

namespace gdl::game {

std::string playerLabel(const PlayerRoster& players, int slot) {
    if (slot < 0) {
        return "Another player";
    }
    const auto found = players.find(slot);
    if (found != players.end()) {
        if (!found->second.alias.empty()) {
            return found->second.alias;
        }
        if (!found->second.name.empty()) {
            return found->second.name;
        }
    }
    return "Player " + std::to_string(slot);
}

ItemMessagePanel::Message pickupMessage(const archipelago::LocationAssignment& assignment,
                                        int ownSlot, const PlayerRoster& players) {
    archipelago::ItemPriority priority = archipelago::priorityFromFlags(assignment.flags);
    if (ownSlot >= 0 && assignment.player == ownSlot) {
        if (const auto* const mapping =
                archipelago::ArchipelagoClient::getItemMapping(assignment.itemName)) {
            priority = mapping->priority;
        }
    }
    return {playerLabel(players, ownSlot), playerLabel(players, assignment.player),
            assignment.itemName, priority};
}

ItemMessagePanel::Message receivedMessage(int senderSlot, std::string_view itemName,
                                          archipelago::ItemPriority priority, int ownSlot,
                                          const PlayerRoster& players) {
    return {playerLabel(players, senderSlot), playerLabel(players, ownSlot), std::string(itemName),
            priority};
}

} // namespace gdl::game
