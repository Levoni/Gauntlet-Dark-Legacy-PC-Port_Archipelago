#include "game/level/ArchipelagoLocationChecks.h"

#include "engine/archipelago/ArchipelagoClient.h"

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
    case kLocationTypeGargoyleKey: return client.gargoyleKeyRandomization();
    case kLocationTypeRunestone: return true; // no separate toggle
    default: return false;
    }
}
} // namespace

void checkLevelLocation(std::string_view levelName, int64_t instanceId, bool obtained) {
    auto* const client = archipelago::ArchipelagoClient::current();
    if (client == nullptr) {
        return;
    }
    const auto* const location =
        archipelago::ArchipelagoClient::findLocation(levelName, instanceId);
    if (location != nullptr && typeRandomizationOn(*client, *location)) {
        // Every caller hands the player the location's item (a pickup, a spawned trap), so the
        // server's echo of it must not be applied a second time.
        client->checkLocation(location->archipelagoId, obtained);
    }
}

void checkTakenPickupLocation(std::string_view levelName, const Chests& chests,
                              const Breakables& barrels, usize item, int64_t placedInstance,
                              bool granted) {
    if (const auto chest = chests.instanceHolding(item)) {
        // A chest's item reports the chest's location.
        checkLevelLocation(levelName, *chest, granted);
        return;
    }
    if (const auto barrel = barrels.instanceReleasing(item)) {
        checkLevelLocation(levelName, *barrel, granted && barrels.swapped(*barrel));
        return;
    }
    checkLevelLocation(levelName, placedInstance, granted);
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

} // namespace gdl::game
