#include <catch2/catch_test_macros.hpp>

#include "engine/archipelago/ArchipelagoClient.h"

#include "game/level/LevelTriggers.h"

namespace {

using namespace gdl;
using namespace gdl::game;
using gdl::archipelago::ArchipelagoClient;

constexpr s32 kMountainGate = 2;             ///< wants 100 crystals
constexpr int64_t kMountainRealmItem = 1095; ///< Mountain Realm Unlock
constexpr s32 kTownGate = 1;
constexpr int64_t kTownRealmItem = 1094; ///< Town Realm Unlock

TEST_CASE("a crystal door opens on crystals when realm unlocks are off",
          "[game][world][level-triggers][archipelago]") {
    TriggerVisitor visitor;
    visitor.crystals[kMountainGate] = LevelTriggers::crystalsNeeded(kMountainGate) - 1;
    CHECK_FALSE(LevelTriggers::crystalsMet(visitor, kMountainGate));
    visitor.crystals[kMountainGate] = LevelTriggers::crystalsNeeded(kMountainGate);
    CHECK(LevelTriggers::crystalsMet(visitor, kMountainGate));
}

TEST_CASE("with realm unlocks on a crystal door opens only for its item",
          "[game][world][level-triggers][archipelago]") {
    ArchipelagoClient client;
    client.markActive();
    client.setArchipelagoModeSelected(true);
    REQUIRE(ArchipelagoClient::ingestSlotOptionForTest(ArchipelagoClient::kRealmUnlockItemsKey,
                                                       "true"));

    TriggerVisitor rich;
    rich.crystals[kMountainGate] = LevelTriggers::crystalsNeeded(kMountainGate);
    rich.sumner = true;
    CHECK_FALSE(LevelTriggers::crystalsMet(rich, kMountainGate)); // neither crystals nor Sumner
    rich.crystals[kMountainGate] = -1;                            // nor a finished count
    CHECK_FALSE(LevelTriggers::crystalsMet(rich, kMountainGate));

    ArchipelagoClient::ingestItemReceivedForTest(kMountainRealmItem);
    const TriggerVisitor nobody{}; // no crystals at all
    CHECK(LevelTriggers::crystalsMet(nobody, kMountainGate));
    CHECK_FALSE(LevelTriggers::crystalsMet(nobody, 3)); // another realm's door
}

TEST_CASE("with realm unlocks on a gate outside the realm items keeps the vanilla rule",
          "[game][world][level-triggers][archipelago]") {
    ArchipelagoClient client;
    client.markActive();
    client.setArchipelagoModeSelected(true);
    REQUIRE(ArchipelagoClient::ingestSlotOptionForTest(ArchipelagoClient::kRealmUnlockItemsKey,
                                                       "true"));

    for (const s32 gate : {0, 9}) {
        TriggerVisitor visitor;
        const bool vanilla = LevelTriggers::crystalsNeeded(gate) <= 0;
        CHECK(LevelTriggers::crystalsMet(visitor, gate) == vanilla);
        visitor.sumner = true;
        CHECK(LevelTriggers::crystalsMet(visitor, gate));
        visitor.sumner = false;
        visitor.crystals[static_cast<usize>(gate)] = -1;
        CHECK(LevelTriggers::crystalsMet(visitor, gate));
    }
    const TriggerVisitor nobody{};
    CHECK_FALSE(LevelTriggers::crystalsMet(nobody, -1));
    CHECK_FALSE(LevelTriggers::crystalsMet(nobody, static_cast<s32>(kRealmCount)));
}

TEST_CASE("with realm unlocks on the Town door needs the Town item",
          "[game][world][level-triggers][archipelago]") {
    ArchipelagoClient client;
    client.markActive();
    client.setArchipelagoModeSelected(true);
    REQUIRE(ArchipelagoClient::ingestSlotOptionForTest(ArchipelagoClient::kRealmUnlockItemsKey,
                                                       "true"));

    TriggerVisitor rich;
    rich.crystals[kTownGate] = 15;
    CHECK_FALSE(LevelTriggers::crystalsMet(rich, kTownGate));

    ArchipelagoClient::ingestItemReceivedForTest(kTownRealmItem);
    const TriggerVisitor nobody{};
    CHECK(LevelTriggers::crystalsMet(nobody, kTownGate));
}

TEST_CASE("the level option alone leaves crystal doors on crystals",
          "[game][world][level-triggers][archipelago]") {
    ArchipelagoClient client;
    client.markActive();
    client.setArchipelagoModeSelected(true);
    REQUIRE(ArchipelagoClient::ingestSlotOptionForTest(ArchipelagoClient::kLevelUnlockItemsKey,
                                                       "true"));

    TriggerVisitor visitor;
    visitor.crystals[kMountainGate] = LevelTriggers::crystalsNeeded(kMountainGate) - 1;
    CHECK_FALSE(LevelTriggers::crystalsMet(visitor, kMountainGate));
    visitor.crystals[kMountainGate] = LevelTriggers::crystalsNeeded(kMountainGate);
    CHECK(LevelTriggers::crystalsMet(visitor, kMountainGate));
}

TEST_CASE("without the Archipelago mode selected the realm option is ignored",
          "[game][world][level-triggers][archipelago]") {
    ArchipelagoClient client;
    client.markActive();
    client.setArchipelagoModeSelected(false);
    REQUIRE(ArchipelagoClient::ingestSlotOptionForTest(ArchipelagoClient::kRealmUnlockItemsKey,
                                                       "true"));
    ArchipelagoClient::ingestItemReceivedForTest(kMountainRealmItem);

    const TriggerVisitor nobody{};
    CHECK_FALSE(LevelTriggers::crystalsMet(nobody, kMountainGate));
    TriggerVisitor sumner;
    sumner.sumner = true;
    CHECK(LevelTriggers::crystalsMet(sumner, kMountainGate));
}

} // namespace
