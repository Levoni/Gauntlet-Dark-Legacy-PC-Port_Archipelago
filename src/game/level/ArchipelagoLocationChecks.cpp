#include "game/level/ArchipelagoLocationChecks.h"

#include "engine/archipelago/ArchipelagoClient.h"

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

} // namespace gdl::game
