#pragma once

#include <span>
#include <string_view>
#include <vector>

#include "engine/archipelago/ItemPriority.h"
#include "engine/archipelago/ReceivedLedger.h"
#include "engine/core/Types.h"

#include "game/characters/CharacterSave.h"
#include "game/characters/ClassData.h"
#include "game/hud/PartyHud.h"
#include "game/party/PlayerRuntime.h"

namespace gdl::game {

/** One character an Archipelago item can go to. */
struct ReceivedRecipient {
    CharacterSave* save = nullptr;
    s32 player = 0;       ///< the HUD box that shows the card
    bool standing = true; ///< false for a fallen member
    /** The member's level-start image, which a fallen member (or anyone, if the level is
     * abandoned) is restored from. A received item is permanent, so it goes there too. */
    CharacterSave* entry = nullptr;
};

/** What applying one item did. */
struct ReceivedApplication {
    std::vector<usize> carded; ///< indices of the recipients whose pickup card should show
    std::string_view card;     ///< the card texture, when `carded` is not empty
    usize applied = 0;         ///< recipients the item went to
    usize dropped = 0;         ///< recipients it could not go to: consumed and logged
    /**
     * The item's own Archipelago name, for the receipt log. Empty for an id the item table does
     * not know.
     */
    std::string_view name;
    /** The item's priority from the item table; Filler for an id the table does not know. */
    archipelago::ItemPriority priority = archipelago::ItemPriority::Filler;
    /** Indices into `recipients` of everyone the item actually reached, in order: the fallen
     * they skip and the ones who could not take it are not here. A flag-only item reaches
     * everyone. */
    std::vector<usize> taken;
};

/**
 * Applies one received item to every recipient by the pickup rules (takeItem). Food, a Death
 * or a Time Bomb (both come as a Rotten Apple) skip fallen members. A recipient who cannot take
 * the item (keys full, health full, a rune already held) loses it. Only progression-priority
 * items ask for a card; a flag-only item (shard, realm or level unlock) asks for one for
 * everyone and changes no save.
 */
ReceivedApplication applyReceivedItem(std::span<const ReceivedRecipient> recipients,
                                      const archipelago::PendingItem& item,
                                      const ClassDataSet& classes, bool autoActivate);

/** Drains the active Archipelago client's pending items and applies each to every member of
 * the party who has not departed, showing their cards. A no-op without a client or items. */
void applyPendingReceipts(std::span<PlayerRuntime> players, PartyHud& hud,
                          const ClassDataSet& classes, bool autoActivate);

} // namespace gdl::game
