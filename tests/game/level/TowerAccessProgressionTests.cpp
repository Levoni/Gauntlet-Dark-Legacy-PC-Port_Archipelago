#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "engine/archipelago/ArchipelagoClient.h"
#include "engine/core/Types.h"

#include "game/characters/CharacterSave.h"
#include "game/characters/ClassData.h"
#include "game/characters/Party.h"
#include "game/characters/Progression.h"
#include "game/level/TowerAccess.h"

namespace {

using namespace gdl;
using namespace gdl::game;
using gdl::archipelago::ArchipelagoClient;

constexpr s32 kTown = 7;     ///< realm id
constexpr s32 kMountain = 2; ///< realm id
constexpr s32 kTempleWorld = TowerAccess::kTempleWorld;
constexpr s32 kUnderworld = TowerAccess::kUnderworldWorld;
constexpr s32 kBattlefield = TowerAccess::kBattlefieldWorld;
constexpr s32 kTownGate = 1;                   ///< crystal gate; wants 15 crystals
constexpr int64_t kTownRealmItem = 1094;       ///< Town Realm Unlock
constexpr int64_t kMountainRealmItem = 1095;   ///< Mountain Realm Unlock
constexpr int64_t kFieldsItem = 1102;          ///< Town - Fields Unlock (level 0 of the town)
constexpr int64_t kCemeteryItem = 1104;        ///< Town - Cemetary Unlock (level 2)
constexpr int64_t kTempleFirstItem = 1145;     ///< Temple - Temple Unlock (level 0)
constexpr int64_t kTrenchesItem = 1149;        ///< Battlefield - Trenches Unlock (level 0)
constexpr int64_t kCitadelItem = 1152;         ///< Battlefield - Citadel Unlock (level 3)
constexpr int64_t kUnderworldFirstItem = 1147; ///< Underworld - Gates Unlock (level 0)
constexpr int64_t kFirstShardItem = 1084;      ///< Mirror Shard - Town, order 1

/** An active client in Archipelago mode; the helpers feed it slot data and items. */
struct Seed {
    ArchipelagoClient client;
    Seed() {
        client.markActive();
        client.setArchipelagoModeSelected(true);
    }
    static void on(std::string_view key) {
        REQUIRE(ArchipelagoClient::ingestSlotOptionForTest(key, "true"));
    }
    static void own(int64_t id) { ArchipelagoClient::ingestItemReceivedForTest(id); }
    /** Owns the shard items for tower orders 1 to `last`. */
    static void ownShards(s32 last) {
        for (s32 order = 1; order <= last; ++order) {
            own(kFirstShardItem + order - 1);
        }
    }
};

TEST_CASE("realm unlock items replace the crystal gate",
          "[game][world][tower-access][archipelago]") {
    const Seed seed;
    Seed::on(ArchipelagoClient::kRealmUnlockItemsKey);
    std::vector<ClassProgress> party(1);
    party[0].crystals[kTownGate] = 15;
    REQUIRE_FALSE(TowerAccess{party}.worldOpen(kTown)); // the crystals no longer count
    Seed::own(kTownRealmItem);
    REQUIRE(TowerAccess{party}.worldOpen(kTown));
    party[0].crystals[kTownGate] = 0; // and the item is enough on its own
    REQUIRE(TowerAccess{party}.worldOpen(kTown));
    REQUIRE_FALSE(TowerAccess{party}.worldOpen(kMountain)); // another realm's door
    Seed::own(kMountainRealmItem);
    REQUIRE(TowerAccess{party}.worldOpen(kMountain));
}

TEST_CASE("a Sumner and a finished count do not bypass realm unlock items",
          "[game][world][tower-access][archipelago]") {
    const Seed seed;
    Seed::on(ArchipelagoClient::kRealmUnlockItemsKey);
    std::vector<CharacterSave> party(1);
    party[0].character = kSumnerClass;
    party[0].progress().crystals[kTownGate] = -1;
    REQUIRE_FALSE(TowerAccess{std::span<const CharacterSave>{party}}.worldOpen(kTown));
    Seed::own(kTownRealmItem);
    REQUIRE(TowerAccess{std::span<const CharacterSave>{party}}.worldOpen(kTown));
}

TEST_CASE("with the realm option off the crystal gate is unchanged",
          "[game][world][tower-access][archipelago]") {
    const Seed seed;
    Seed::own(kTownRealmItem); // owned, but the seed did not turn the option on
    std::vector<ClassProgress> party(1);
    party[0].crystals[kTownGate] = 14;
    REQUIRE_FALSE(TowerAccess{party}.worldOpen(kTown));
    party[0].crystals[kTownGate] = 15;
    REQUIRE(TowerAccess{party}.worldOpen(kTown));
}

TEST_CASE("start markers follow the realm unlock items",
          "[game][world][tower-access][archipelago]") {
    const Seed seed;
    Seed::on(ArchipelagoClient::kRealmUnlockItemsKey);
    const std::vector<ClassProgress> party(1);
    REQUIRE(TowerAccess{party}.startMarker(1) == 0); // marker 1 stands among the town's portals
    Seed::own(kTownRealmItem);
    REQUIRE(TowerAccess{party}.startMarker(1) == 1);
}

TEST_CASE("level unlock items replace the beaten chain, even for the first portal",
          "[game][world][tower-access][archipelago]") {
    const Seed seed;
    Seed::on(ArchipelagoClient::kLevelUnlockItemsKey);
    std::vector<ClassProgress> party(1);
    const auto access = [&] { return TowerAccess{party}; };
    REQUIRE_FALSE(access().portalOpen(kTown, 0));
    Seed::own(kFieldsItem);
    REQUIRE(access().portalOpen(kTown, 0));
    REQUIRE_FALSE(access().portalOpen(kTown, 1));
    Seed::own(kCemeteryItem); // level 2 opens though level 1 was never beaten
    REQUIRE(access().portalOpen(kTown, 2));
    party[0].levels.recordBeaten(kTown, 0); // beating a level opens nothing now
    REQUIRE_FALSE(access().portalOpen(kTown, 1));
}

TEST_CASE("with the level option off the beaten chain is unchanged",
          "[game][world][tower-access][archipelago]") {
    const Seed seed;
    Seed::own(kCemeteryItem);
    std::vector<ClassProgress> party(1);
    REQUIRE(TowerAccess{party}.portalOpen(kTown, 0));
    REQUIRE_FALSE(TowerAccess{party}.portalOpen(kTown, 2));
    party[0].levels.recordBeaten(kTown, 1);
    REQUIRE(TowerAccess{party}.portalOpen(kTown, 2));
}

TEST_CASE("temple, underworld and battlefield portals still want their realm open",
          "[game][world][tower-access][archipelago]") {
    const Seed seed;
    Seed::on(ArchipelagoClient::kLevelUnlockItemsKey);
    std::vector<ClassProgress> party(1);
    Seed::own(kTempleFirstItem);
    Seed::own(kTrenchesItem);
    Seed::own(kCitadelItem);
    REQUIRE_FALSE(TowerAccess{party}.portalOpen(kTempleWorld, 0)); // the realm is shut
    party[0].relics.shards = TowerAccess::kTempleShards; // earned locally: not the answer
    REQUIRE_FALSE(TowerAccess{party}.portalOpen(kTempleWorld, 0)); // the session owns shards
    Seed::ownShards(8); // the eight province shards, with the shard option off
    REQUIRE(TowerAccess{party}.portalOpen(kTempleWorld, 0));

    REQUIRE_FALSE(TowerAccess{party}.portalOpen(kBattlefield, 0));
    party[0].relics.shards = TowerAccess::kBattlefieldShards;
    Seed::ownShards(10); // the tenth shard opens the battlefield realm
    REQUIRE(TowerAccess{party}.portalOpen(kBattlefield, 0)); // no earlier level needed
    REQUIRE_FALSE(TowerAccess{party}.portalOpen(kBattlefield, TowerAccess::kGarmGate));
    party[0].relics.runes = TowerAccess::kGarmRunes; // all thirteen runestones
    REQUIRE(TowerAccess{party}.portalOpen(kBattlefield, TowerAccess::kGarmGate));
}

TEST_CASE("shard items replace the shards the party earned",
          "[game][world][tower-access][archipelago]") {
    const Seed seed;
    Seed::on(ArchipelagoClient::kShardRandomizationKey);
    std::vector<ClassProgress> party(1);
    party[0].relics.shards = TowerAccess::kTempleShards; // earned by boss kills: ignored
    REQUIRE_FALSE(TowerAccess{party}.worldOpen(kTempleWorld));
    Seed::ownShards(8);
    REQUIRE(TowerAccess{party}.worldOpen(kTempleWorld));
    party[0].relics.shards = 0; // the earned ones were never needed
    REQUIRE(TowerAccess{party}.worldOpen(kTempleWorld));

    REQUIRE_FALSE(TowerAccess{party}.worldOpen(kUnderworld)); // shards 1 to 9 and twelve runes
    party[0].relics.runes = TowerAccess::kUnderworldRunes;
    Seed::ownShards(9);
    REQUIRE(TowerAccess{party}.worldOpen(kUnderworld));
    REQUIRE_FALSE(TowerAccess{party}.worldOpen(kBattlefield)); // wants the tenth too
    Seed::ownShards(10);
    REQUIRE(TowerAccess{party}.worldOpen(kBattlefield));
}

TEST_CASE("the shard option being off does not move the temple off the session shards",
          "[game][world][tower-access][archipelago]") {
    const Seed seed;
    std::vector<ClassProgress> party(1);
    party[0].relics.shards = TowerAccess::kTempleShards; // earned locally: not the answer
    REQUIRE_FALSE(TowerAccess{party}.worldOpen(kTempleWorld));
    Seed::ownShards(10); // owned with the option off: still the answer (FR-003)
    REQUIRE(TowerAccess{party}.worldOpen(kTempleWorld));
}

// Fails against the pre-item TowerAccess (the level item was not consulted).
TEST_CASE("an underworld level item still wants shards 1 to 9 and the twelve runes",
          "[game][world][tower-access][archipelago]") {
    const Seed seed;
    Seed::on(ArchipelagoClient::kLevelUnlockItemsKey);
    std::vector<ClassProgress> party(1);
    Seed::ownShards(9); // the session owns shards 1 to 9, with the shard option off
    party[0].relics.runes = TowerAccess::kUnderworldRunes;
    REQUIRE_FALSE(TowerAccess{party}.portalOpen(kUnderworld, 0)); // the realm is open, no item
    party[0].relics = {};
    Seed::own(kUnderworldFirstItem);
    REQUIRE_FALSE(TowerAccess{party}.portalOpen(kUnderworld, 0)); // the runes are missing
    party[0].relics.shards = TowerAccess::kUnderworldShards; // earned shards add nothing
    REQUIRE_FALSE(TowerAccess{party}.portalOpen(kUnderworld, 0)); // still no runes
    party[0].relics.shards = 0;
    party[0].relics.runes = TowerAccess::kUnderworldRunes;
    REQUIRE(TowerAccess{party}.portalOpen(kUnderworld, 0)); // item, session shards, runes
}

// Fails against the pre-item TowerAccess (items ignored, the earned shards would count).
TEST_CASE("level and shard options together: the temple portal wants the shard items",
          "[game][world][tower-access][archipelago]") {
    const Seed seed;
    Seed::on(ArchipelagoClient::kLevelUnlockItemsKey);
    Seed::on(ArchipelagoClient::kShardRandomizationKey);
    std::vector<ClassProgress> party(1);
    party[0].relics.shards = TowerAccess::kTempleShards; // earned: ignored
    Seed::own(kTempleFirstItem);
    REQUIRE_FALSE(TowerAccess{party}.portalOpen(kTempleWorld, 0));
    Seed::ownShards(7);
    REQUIRE_FALSE(TowerAccess{party}.portalOpen(kTempleWorld, 0));
    Seed::ownShards(8);
    REQUIRE(TowerAccess{party}.portalOpen(kTempleWorld, 0));
}

// Fails against the pre-item TowerAccess (the owned shards would be ignored).
TEST_CASE("shard items open the underworld only with the twelve runes too",
          "[game][world][tower-access][archipelago]") {
    const Seed seed;
    Seed::on(ArchipelagoClient::kShardRandomizationKey);
    std::vector<ClassProgress> party(1);
    Seed::ownShards(9);
    REQUIRE_FALSE(TowerAccess{party}.worldOpen(kUnderworld));
    Seed::ownShards(10);
    REQUIRE_FALSE(TowerAccess{party}.worldOpen(kUnderworld));
    party[0].relics.runes = TowerAccess::kUnderworldRunes;
    REQUIRE(TowerAccess{party}.worldOpen(kUnderworld));
}

// Retains only vanilla rules: passes against the pre-item TowerAccess too.
TEST_CASE("a level without an unlock item keeps the vanilla chain",
          "[game][world][tower-access][archipelago]") {
    const Seed seed;
    Seed::on(ArchipelagoClient::kLevelUnlockItemsKey);
    std::vector<ClassProgress> party(1);
    REQUIRE(TowerAccess{party}.portalOpen(TowerAccess::kTowerWorld, 0)); // a first portal stands
    REQUIRE_FALSE(
        TowerAccess{party}.portalOpen(TowerAccess::kTowerWorld, 1)); // wants level 0 beaten
    REQUIRE_FALSE(TowerAccess{party}.portalOpen(kTown, 5)); // no sixth town level; level 4 unbeaten
    party[0].levels.recordBeaten(kTown, 4);
    REQUIRE(TowerAccess{party}.portalOpen(kTown, 5));
}

// Fails against the pre-item TowerAccess (the shard items would be ignored).
TEST_CASE("start markers follow the shard items", "[game][world][tower-access][archipelago]") {
    const Seed seed;
    Seed::on(ArchipelagoClient::kShardRandomizationKey);
    const std::vector<ClassProgress> party(1);
    // kMarkerWorlds: marker 9 stands among the temple (5), 10 the underworld (6), 11 the
    // battlefield (8).
    REQUIRE(TowerAccess::kMarkerWorlds[9] == kTempleWorld);
    REQUIRE(TowerAccess::kMarkerWorlds[10] == kUnderworld);
    REQUIRE(TowerAccess::kMarkerWorlds[11] == kBattlefield);
    REQUIRE(TowerAccess{party}.startMarker(9) == 0);
    REQUIRE(TowerAccess{party}.startMarker(10) == 0);
    REQUIRE(TowerAccess{party}.startMarker(11) == 0);
    Seed::ownShards(8);
    REQUIRE(TowerAccess{party}.startMarker(9) == 9);
    REQUIRE(TowerAccess{party}.startMarker(10) == 0); // shards 1 to 9 and the runes
    Seed::ownShards(9);
    REQUIRE(TowerAccess{party}.startMarker(10) == 0); // runes still missing
    std::vector<ClassProgress> withRunes(1);
    withRunes[0].relics.runes = TowerAccess::kUnderworldRunes;
    REQUIRE(TowerAccess{withRunes}.startMarker(10) == 10);
    REQUIRE(TowerAccess{party}.startMarker(11) == 0);
    Seed::ownShards(10);
    REQUIRE(TowerAccess{party}.startMarker(11) == 11);
}

// Fails against the pre-item TowerAccess (FR-025: the item opens it whoever holds the crystals).
TEST_CASE("a multi-character party shares the realm unlock item",
          "[game][world][tower-access][archipelago]") {
    const Seed seed;
    Seed::on(ArchipelagoClient::kRealmUnlockItemsKey);
    std::vector<ClassProgress> party(2);
    party[0].crystals[kTownGate] = 15; // enough, but the option replaces the crystals
    REQUIRE_FALSE(TowerAccess{party}.worldOpen(kTown));
    Seed::own(kTownRealmItem);
    REQUIRE(TowerAccess{party}.worldOpen(kTown));
    party[0].crystals[kTownGate] = 0;
    REQUIRE(TowerAccess{party}.worldOpen(kTown));
}

// Fails against the pre-item TowerAccess (the realm item and shard items would be ignored).
TEST_CASE("realm and shard options do not interfere", "[game][world][tower-access][archipelago]") {
    const Seed seed;
    Seed::on(ArchipelagoClient::kRealmUnlockItemsKey);
    Seed::on(ArchipelagoClient::kShardRandomizationKey);
    const std::vector<ClassProgress> party(1);
    Seed::own(kTownRealmItem);
    Seed::ownShards(8);
    REQUIRE(TowerAccess{party}.worldOpen(kTown));
    REQUIRE(TowerAccess{party}.worldOpen(kTempleWorld));
    REQUIRE_FALSE(TowerAccess{party}.worldOpen(kMountain));
}

} // namespace
