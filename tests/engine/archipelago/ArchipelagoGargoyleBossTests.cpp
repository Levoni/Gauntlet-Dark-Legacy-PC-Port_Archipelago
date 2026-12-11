#include <algorithm>
#include <cstdint>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "engine/archipelago/ArchipelagoClient.h"

using gdl::archipelago::ArchipelagoClient;
using gdl::archipelago::ItemMapping;
namespace ap = gdl::archipelago;

namespace {
constexpr int64_t kBoss = 601; // "Town - Town - Gargoyle 1": LEVELG2, layout instance 74
constexpr int64_t kBossInstance = 74;
constexpr int kOtherPlayer = 2;

/** A client in Archipelago mode with a known own slot, the Gargoyle key toggle as asked and
 * the listed locations valid. */
struct BossSession {
    ArchipelagoClient client;
    explicit BossSession(bool toggle = true, const std::string& valid = "[601]") {
        ArchipelagoClient::resetSessionForTest();
        client.markActive();
        client.setArchipelagoModeSelected(true);
        client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
        if (toggle) {
            ArchipelagoClient::ingestSlotOptionForTest(
                ArchipelagoClient::kGargoyleKeyRandomizationKey, "true");
        }
        ArchipelagoClient::ingestValidLocationsForTest(valid);
    }
    ~BossSession() { ArchipelagoClient::resetSessionForTest(); }
    BossSession(const BossSession&) = delete;
    BossSession& operator=(const BossSession&) = delete;

    /** What applyGargoyleBossOverrides hands its callback for LEVELG2. */
    std::vector<std::pair<int64_t, std::string>> applied() {
        std::vector<std::pair<int64_t, std::string>> out;
        client.applyGargoyleBossOverrides("LEVELG2",
                                          [&](int64_t instance, const ItemMapping& item) {
                                              out.emplace_back(instance, item.name);
                                              return true;
                                          });
        return out;
    }
};
} // namespace

TEST_CASE("gargoyle mini-boss locations follow the floor keys and carry their layout instance",
          "[archipelago][gargoyle-boss]") {
    CHECK(ap::kLocationTypeGargoyleBoss == 9);
    const auto* boss = ArchipelagoClient::findLocationById(kBoss);
    REQUIRE(boss != nullptr);
    CHECK(boss->name == "Town - Town - Gargoyle 1");
    CHECK(boss->level == "LEVELG2");
    CHECK(boss->realm == "TOWN");
    CHECK(boss->localGameInstanceId == kBossInstance);
    CHECK(boss->minPlayers == 1);
    CHECK(boss->type == ap::kLocationTypeGargoyleBoss);
    CHECK(ArchipelagoClient::findLocation("LEVELG2", kBossInstance) == boss);
    // The floor key just before it keeps its own type and id.
    const auto* floorKey = ArchipelagoClient::findLocationById(600);
    REQUIRE(floorKey != nullptr);
    CHECK(floorKey->type == ap::kLocationTypeGargoyleKey);
    const auto* castle = ArchipelagoClient::findLocationById(5575);
    REQUIRE(castle != nullptr);
    CHECK(castle->name == "Castle - Courtyard - Gargoyle 1");
    CHECK(castle->localGameInstanceId == 134);
}

TEST_CASE("a mini-boss is scouted only with the Gargoyle key toggle on and the location valid",
          "[archipelago][gargoyle-boss]") {
    {
        const BossSession on;
        CHECK(on.client.scoutableLocationIds() == std::set<int64_t>{kBoss});
    }
    {
        const BossSession off(/*toggle=*/false);
        CHECK(off.client.scoutableLocationIds().empty());
    }
    {
        const BossSession unlisted(/*toggle=*/true, "[1]");
        CHECK(unlisted.client.scoutableLocationIds().empty()); // 601 is not in the seed
    }
}

TEST_CASE("the mini-boss pass applies an own-slot item and nothing when gated",
          "[archipelago][gargoyle-boss]") {
    {
        BossSession session;
        session.client.cacheAssignmentForTest(kBoss, "Apple");
        const auto applied = session.applied();
        REQUIRE(applied.size() == 1);
        CHECK(applied[0].first == kBossInstance);
        CHECK(applied[0].second == "Apple");
    }
    {
        BossSession off(/*toggle=*/false);
        off.client.cacheAssignmentForTest(kBoss, "Apple");
        CHECK(off.applied().empty());
    }
    {
        BossSession unlisted(/*toggle=*/true, "[1]");
        unlisted.client.cacheAssignmentForTest(kBoss, "Apple");
        CHECK(unlisted.applied().empty());
    }
    {
        BossSession unassigned;
        CHECK(unassigned.applied().empty());
    }
}

TEST_CASE("another player's item at a mini-boss is a generic item and its art is wanted",
          "[archipelago][gargoyle-boss]") {
    BossSession session;
    session.client.cacheAssignmentForTest(kBoss, "Sword", kOtherPlayer);
    CHECK(session.applied().empty()); // not an own-slot item
    std::vector<int64_t> generic;
    session.client.applyGenericOverrides("LEVELG2", ap::kLocationTypeGargoyleBoss,
                                         [&](int64_t instance, const ItemMapping& item) {
                                             CHECK(item.recordName == "ARCHIPELAGO");
                                             generic.push_back(instance);
                                             return true;
                                         });
    CHECK(generic == std::vector<int64_t>{kBossInstance});
    CHECK(session.client.hasGenericItems("LEVELG2"));
}

TEST_CASE("a mini-boss's own-slot item adds its art to the level's record names",
          "[archipelago][gargoyle-boss]") {
    BossSession session;
    session.client.cacheAssignmentForTest(kBoss, "Apple");
    const auto names = session.client.assignedRecordNames("LEVELG2");
    CHECK(std::find(names.begin(), names.end(), "APPLE") != names.end());
}
