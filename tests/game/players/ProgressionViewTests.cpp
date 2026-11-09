#include <catch2/catch_test_macros.hpp>

#include "engine/archipelago/ArchipelagoClient.h"
#include "engine/core/Types.h"

#include "game/characters/Relics.h"
#include "game/players/ProgressionView.h"

namespace {

using namespace gdl;
using namespace gdl::game;
using gdl::archipelago::ArchipelagoClient;

constexpr u16 kProvinces = 0x1FE; // orders 1 to 8
constexpr int64_t kTownShard = 1084;
constexpr int64_t kMountainShard = 1085;
constexpr int64_t kTempleShard = 1092;
constexpr int64_t kUnderworldShard = 1093;

struct Seed {
    ArchipelagoClient client;
    explicit Seed(bool shardOption) {
        client.markActive();
        client.setArchipelagoModeSelected(true);
        if (shardOption) {
            REQUIRE(ArchipelagoClient::ingestSlotOptionForTest(
                ArchipelagoClient::kShardRandomizationKey, "true"));
        }
    }
};

TEST_CASE("without shard randomization the readers see the earned shards",
          "[game][players][progression-view][archipelago]") {
    Seed seed(false);
    ArchipelagoClient::ingestItemReceivedForTest(kTownShard); // owned, option off
    Relics relics;
    relics.shards = kProvinces;
    relics.pendingShards = 1U << 3;
    CHECK(shardsSeen(relics) == kProvinces);
    CHECK(shardSeen(relics, 3));
    const Relics seen = relicsSeen(relics);
    CHECK(seen.shards == kProvinces);
    CHECK(seen.pendingShards == (1U << 3));
    CHECK_FALSE(addOwnedShards(relics)); // nothing is granted
}

TEST_CASE("with shard randomization the readers see only the owned items",
          "[game][players][progression-view][archipelago]") {
    Seed seed(true);
    ArchipelagoClient::ingestItemReceivedForTest(kMountainShard); // order 2
    Relics relics;
    relics.shards = kProvinces; // earned by boss kills
    relics.pendingShards = kProvinces;
    CHECK(shardsSeen(relics) == (1U << 2));
    CHECK(shardSeen(relics, 2));
    CHECK_FALSE(shardSeen(relics, 3));
    const Relics seen = relicsSeen(relics);
    CHECK(seen.shards == (1U << 2));
    CHECK(seen.pendingShards == (1U << 2)); // a ceremony only for what is owned
    CHECK(seen.runes == relics.runes);      // nothing else changes
}

TEST_CASE("shard orders outside the tower's range are never seen",
          "[game][players][progression-view][archipelago]") {
    Relics relics;
    relics.shards = 0xFFFF;
    CHECK_FALSE(shardSeen(relics, -1));
    CHECK_FALSE(shardSeen(relics, 16));
}

TEST_CASE("owned shards are added as newly earned, once",
          "[game][players][progression-view][archipelago]") {
    Seed seed(true);
    ArchipelagoClient::ingestItemReceivedForTest(kTownShard);
    ArchipelagoClient::ingestItemReceivedForTest(kTempleShard);
    ArchipelagoClient::ingestItemReceivedForTest(kUnderworldShard);
    Relics relics;
    CHECK(addOwnedShards(relics));
    CHECK(relics.shards == ((1U << 1) | (1U << 9) | (1U << 10)));
    // The temple's shard is shown in the ceremony queue; the underworld's has no window piece.
    CHECK(relics.pendingShards == ((1U << 1) | (1U << 9)));
    CHECK_FALSE(addOwnedShards(relics));
    relics.pendingShards = 0; // shown
    CHECK_FALSE(addOwnedShards(relics));
    CHECK(relics.pendingShards == 0);
}

TEST_CASE("relicsSeen leaves every other field untouched",
          "[game][players][progression-view][archipelago]") {
    Seed seed(true);
    ArchipelagoClient::ingestItemReceivedForTest(kMountainShard);
    Relics relics;
    relics.runes = 0x15;
    relics.legends = 0x6;
    relics.pendingRunes = 0x5;
    relics.pendingCeremonies = 0x3;
    relics.gargoylePieces = {3, 5, 7};
    relics.shards = kProvinces;
    relics.pendingShards = kProvinces;
    const Relics seen = relicsSeen(relics);
    CHECK(seen.runes == relics.runes);
    CHECK(seen.legends == relics.legends);
    CHECK(seen.pendingRunes == relics.pendingRunes);
    CHECK(seen.pendingCeremonies == relics.pendingCeremonies);
    CHECK(seen.gargoylePieces == relics.gargoylePieces);
}

TEST_CASE("with the option on and nothing owned no shard is seen",
          "[game][players][progression-view][archipelago]") {
    Seed seed(true);
    Relics relics;
    relics.shards = 0xFFFF;
    relics.pendingShards = 0;
    CHECK(shardsSeen(relics) == 0);
    CHECK(relicsSeen(relics).shards == 0);
    CHECK_FALSE(shardSeen(relics, 1));
}

TEST_CASE("every character in the party gets the same owned shards",
          "[game][players][progression-view][archipelago]") {
    Seed seed(true);
    ArchipelagoClient::ingestItemReceivedForTest(kTownShard);
    ArchipelagoClient::ingestItemReceivedForTest(kMountainShard);
    Relics first;
    Relics second;
    CHECK(addOwnedShards(first));
    CHECK(addOwnedShards(second));
    CHECK(first.shards == second.shards);
    CHECK(first.shards == ((1U << 1) | (1U << 2)));
}

TEST_CASE("without Archipelago mode the owned items are ignored",
          "[game][players][progression-view][archipelago]") {
    ArchipelagoClient client;
    client.markActive();
    client.setArchipelagoModeSelected(false);
    REQUIRE(ArchipelagoClient::ingestSlotOptionForTest(ArchipelagoClient::kShardRandomizationKey,
                                                       "true"));
    ArchipelagoClient::ingestItemReceivedForTest(kTownShard);
    Relics relics;
    relics.shards = kProvinces;
    CHECK(shardsSeen(relics) == relics.shards);
    CHECK_FALSE(addOwnedShards(relics));
}

} // namespace
