#include "game/level/ArchipelagoLocationChecks.h"

#include "engine/archipelago/ArchipelagoClient.h"

#include "game/hud/PartyHud.h"
#include "game/hud/ReceiptMessages.h"
#include "game/level/Breakables.h"
#include "game/level/Chests.h"

namespace gdl::game {

namespace {
// Mirrors ArchipelagoClient::forEachLevelLocation: a toggle-gated type must have its toggle on;
// runestones have no toggle (valid-locations membership is their only gate). Beat/crystal/shard
// locations do not flow through this resolver. Unknown/other types are not sent here.
bool typeRandomizationOn(const archipelago::ArchipelagoClient& client,
                         const archipelago::LocationInfo& location) {
    using namespace archipelago;
    switch (location.type) {
    case kLocationTypeChest: return client.chestRandomization();
    case kLocationTypeBarrel: return client.barrelRandomization();
    case kLocationTypeLegend: return client.legendRandomization();
    case kLocationTypeGargoyleKey:
    case kLocationTypeGargoyleBoss: return client.gargoyleKeyRandomization();
    case kLocationTypeRunestone: return true; // no separate toggle
    default: return false;
    }
}

// What a taken pickup stands for: the layout instance whose Archipelago location it reports,
// and whether the seed's item actually changed hands there.
struct StoodFor {
    int64_t instance = -1;
    bool obtained = false;
};

StoodFor stoodFor(const Chests& chests, const Breakables& barrels, usize item,
                  int64_t placedInstance, bool granted) {
    if (const auto chest = chests.instanceHolding(item)) {
        return {*chest, granted}; // a chest's item reports the chest's location
    }
    if (const auto barrel = barrels.instanceReleasing(item)) {
        return {*barrel, granted && barrels.swapped(*barrel)};
    }
    return {placedInstance, granted};
}

// The Archipelago location a layout instance stands for, gates included: null with no client,
// no matching location, or the type's randomization toggle off.
const archipelago::LocationInfo* locationOf(std::string_view levelName, int64_t instanceId) {
    auto* const client = archipelago::ArchipelagoClient::current();
    if (client == nullptr) {
        return nullptr;
    }
    const auto* const location =
        archipelago::ArchipelagoClient::findLocation(levelName, instanceId);
    return location != nullptr && typeRandomizationOn(*client, *location) ? location : nullptr;
}
} // namespace

void checkLevelLocation(std::string_view levelName, int64_t instanceId, bool obtained) {
    const auto* const location = locationOf(levelName, instanceId);
    if (location == nullptr) {
        return;
    }
    // Every caller hands the player the location's item (a pickup, a spawned trap), so the
    // server's echo of it must not be applied a second time.
    archipelago::ArchipelagoClient::current()->checkLocation(location->archipelagoId, obtained);
}

void checkTakenPickupLocation(std::string_view levelName, const Chests& chests,
                              const Breakables& barrels, usize item, int64_t placedInstance,
                              bool granted) {
    const StoodFor stood = stoodFor(chests, barrels, item, placedInstance, granted);
    // stood.instance may be -1: findLocation matches no location for it, as before.
    checkLevelLocation(levelName, stood.instance, stood.obtained);
}

void checkBarrelEnemyRelease(std::string_view levelName, const Breakables& barrels,
                             usize barrelIndex) {
    if (barrelIndex >= barrels.size()) {
        return;
    }
    const auto& barrel = barrels.barrel(barrelIndex);
    if (barrel.kind != BreakableStrike::Kind::Holding) {
        return;
    }
    // Death is no pickup and not the seed's item: report the barrel now (nothing will be taken
    // later) and leave the server's item to arrive by echo.
    checkLevelLocation(levelName, barrel.instance, /*obtained=*/false);
}

void logTakenPickupReceipt(PartyHud& hud, s32 player, std::string_view levelName,
                           const Chests& chests, const Breakables& barrels, usize item,
                           int64_t placedInstance) {
    const StoodFor stood = stoodFor(chests, barrels, item, placedInstance, /*granted=*/true);
    if (stood.instance < 0 || !stood.obtained) {
        return; // nothing of the seed's changed hands: the echo path will log it, if it ever does
    }
    const auto* const location = locationOf(levelName, stood.instance);
    if (location == nullptr) {
        return;
    }
    const auto* const client = archipelago::ArchipelagoClient::current();
    const auto assigned = client->assignment(location->archipelagoId);
    if (!assigned || assigned->itemName.empty()) {
        return; // not scouted yet, so not randomized from this client's knowledge either
    }
    hud.receipts().record(player, assigned->itemName, 1);
    hud.messages().record(pickupMessage(*assigned, client->localSlot(), client->playerList()));
}

} // namespace gdl::game
