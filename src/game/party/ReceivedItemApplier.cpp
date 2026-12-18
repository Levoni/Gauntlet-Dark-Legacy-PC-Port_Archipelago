#include "game/party/ReceivedItemApplier.h"

#include <optional>

#include "engine/archipelago/ArchipelagoClient.h"
#include "engine/core/Log.h"

#include "game/hud/ReceiptMessages.h"
#include "game/level/ArchipelagoItemTable.h"
#include "game/players/ItemPickup.h"

namespace gdl::game {

namespace {

constexpr int64_t kTimeBombItemId = 1070;
constexpr int64_t kDeathItemId = 1071;
constexpr std::string_view kPoisonApple = "GAPPLE"; ///< the Rotten Apple record
constexpr std::string_view kFlagItemCard = "FRUIT"; ///< the Apple art the flag items stand in as

/** The pickup a received item stands for, or nullopt when the table has no such record. A
 * Death or Time Bomb from another player is a Rotten Apple instead of a spawned trap. */
std::optional<ItemOffer> offerFor(const archipelago::ItemMapping& mapping) {
    const bool trap =
        mapping.archipelagoId == kTimeBombItemId || mapping.archipelagoId == kDeathItemId;
    const std::string_view record = trap ? kPoisonApple : std::string_view{mapping.recordName};
    const s32 index = findArchipelagoItem(record);
    if (index < 0) {
        return std::nullopt;
    }
    const ItemInfo& info = archipelagoItemInfos()[static_cast<usize>(index)];
    return ItemOffer{info.subtype, info.value, info.properties, static_cast<f32>(info.activeOn)};
}

bool skipsFallen(const ItemOffer& offer) {
    return offer.kind == static_cast<s32>(ItemKind::Food);
}

} // namespace

ReceivedApplication applyReceivedItem(std::span<const ReceivedRecipient> recipients,
                                      const archipelago::PendingItem& item,
                                      const ClassDataSet& classes, bool autoActivate) {
    ReceivedApplication result;
    const auto* const mapping = archipelago::ArchipelagoClient::findItemMappingById(item.itemId);
    if (mapping == nullptr) {
        log::warn("Archipelago: received unknown item {}; ignored", item.itemId);
        return result;
    }
    result.name = mapping->name; // the name the receipt log shows
    result.priority = mapping->priority;
    if (item.flagOnly) {
        result.card = kFlagItemCard; // the flag itself is already set; only the card is left
        for (usize i = 0; i < recipients.size(); ++i) {
            result.carded.push_back(i);
            result.taken.push_back(i); // the flag is shared: it reaches everyone
        }
        return result;
    }
    const auto offer = offerFor(*mapping);
    if (!offer) {
        log::warn("Archipelago: no pickup record for item {} ({}); ignored", item.itemId,
                  mapping->name);
        return result;
    }
    const bool showsCard = mapping->priority == archipelago::ItemPriority::Progression;
    for (usize i = 0; i < recipients.size(); ++i) {
        const ReceivedRecipient& recipient = recipients[i];
        if (recipient.save == nullptr || (skipsFallen(*offer) && !recipient.standing)) {
            ++result.dropped;
            continue;
        }
        const ClassStats* const stats = classes.stats(recipient.save->character);
        const ItemTaking taking = takeItem(
            *recipient.save, *offer, stats != nullptr ? stats->powerupTime : 1.0f, autoActivate);
        if (!taking.took()) {
            ++result.dropped;
            log::trace("Archipelago: player {} could not take item {}", recipient.player,
                       mapping->name);
            continue;
        }
        ++result.applied;
        result.taken.push_back(i);
        if (recipient.entry != nullptr && !skipsFallen(*offer)) {
            // Permanent items also reach the level-start image so a fall or an abandoned
            // level cannot undo them. Food is only a health change, never stored there.
            takeItem(*recipient.entry, *offer, stats != nullptr ? stats->powerupTime : 1.0f,
                     autoActivate);
        }
        if (showsCard) {
            result.carded.push_back(i);
            result.card = taking.card;
        }
    }
    return result;
}

void applyPendingReceipts(std::span<PlayerRuntime> players, PartyHud& hud,
                          const ClassDataSet& classes, bool autoActivate) {
    auto* const client = archipelago::ArchipelagoClient::current();
    if (client == nullptr) {
        return;
    }
    std::vector<ReceivedRecipient> recipients;
    for (PlayerRuntime& runtime : players) {
        if (!runtime.departed) {
            recipients.push_back({&runtime.actor.save(), runtime.actor.player(),
                                  runtime.life == PlayerLife::Standing, &runtime.entrySave});
        }
    }
    if (recipients.empty()) {
        return; // nobody to give it to: the items stay queued
    }
    const auto pending = client->takePendingItems();
    // One copy of the player list serves every item applied this frame.
    const PlayerRoster roster = pending.empty() ? PlayerRoster{} : client->playerList();
    for (const archipelago::PendingItem& item : pending) {
        const ReceivedApplication done = applyReceivedItem(recipients, item, classes, autoActivate);
        for (const usize index : done.carded) {
            hud.pickups().addCard(recipients[index].player, done.card);
        }
        for (const usize index : done.taken) {
            hud.receipts().record(recipients[index].player, done.name, 1);
        }
        if (!done.taken.empty()) {
            // The shared panel says it once, however many members took it.
            hud.messages().record(receivedMessage(item.senderSlot, done.name, done.priority,
                                                  client->localSlot(), roster));
        }
    }
}

} // namespace gdl::game
