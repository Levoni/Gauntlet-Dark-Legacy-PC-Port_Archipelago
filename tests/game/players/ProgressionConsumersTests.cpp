#include <array>
#include <filesystem>
#include <format>
#include <string_view>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "engine/archipelago/ArchipelagoClient.h"
#include "engine/core/Types.h"
#include "engine/io/File.h"

#include "FakeRenderDevice.h"
#include "TestSupport.h"
#include "fixtures/NativeModelFixture.h"
#include "game/bosses/BossSequence.h"
#include "game/characters/Party.h"
#include "game/characters/Relics.h"
#include "game/hud/InventoryPanel.h"
#include "game/hud/PartyHud.h"
#include "game/hud/RuneMeter.h"
#include "game/level/LevelCatalog.h"
#include "game/tower/SumnerHints.h"

// Every reader of the shard bits goes through ProgressionView. These tests set an earned shard
// that is not owned and an owned shard that is not earned, and ask each reader what it shows,
// with the shard option on and off. Inside an Archipelago session both answers are the session's
// shard set - the option is log-only (Doc/11-25-2026_archipelago-owned-mirror-shards/Spec.md
// FR-002, FR-003) - so each "option off" case asserts what its "option on" twin asserts.

namespace {

using namespace gdl;
using namespace gdl::game;
using gdl::archipelago::ArchipelagoClient;

constexpr s32 kTownWorld = 7;     ///< tower order 1, item 1084
constexpr s32 kMountainWorld = 2; ///< tower order 2, item 1085
constexpr s32 kTempleWorld = 5;   ///< tower order 9, item 1092
constexpr int64_t kTownShardItem = 1084;
constexpr int64_t kMountainShardItem = 1085;
constexpr int64_t kTempleShardItem = 1092;
constexpr u16 kProvinces = 0x1FE; // orders 1 to 8

// Not constexpr: LevelRef::orderOf is not a constant expression, and MSVC rejects the
// definition outright rather than waiting for a use that needs one.
u16 orderBit(s32 world) {
    return static_cast<u16>(1U << static_cast<u32>(LevelRef::orderOf(world)));
}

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

/** The Town's shard earned, the Mountain's owned as an item: the two sets differ. */
void earnTownOwnMountain(Relics& relics) {
    relics.shards = orderBit(kTownWorld);
    ArchipelagoClient::ingestItemReceivedForTest(kMountainShardItem);
}

TEST_CASE("the inventory panel shows the owned shards with the option on",
          "[game][players][progression-view][archipelago][inventory]") {
    const Seed seed(true);
    ClassProgress progress;
    earnTownOwnMountain(progress.relics);
    CHECK(InventoryContents::of(progress).shards == orderBit(kMountainWorld));
}

TEST_CASE("the inventory panel shows the session shards with the option off too",
          "[game][players][progression-view][archipelago][inventory]") {
    const Seed seed(false);
    ClassProgress progress;
    earnTownOwnMountain(progress.relics);
    CHECK(InventoryContents::of(progress).shards == orderBit(kMountainWorld));
}

TEST_CASE("Sumner counts a guardian beaten by the owned shard with the option on",
          "[game][players][progression-view][archipelago][hints]") {
    const Seed seed(true);
    std::vector<ClassProgress> party(2);
    earnTownOwnMountain(party[0].relics);
    const HintKnowledge knowledge = HintKnowledge::ofParty(party);
    CHECK(knowledge.guardiansBeaten == (1U << kMountainWorld));
}

TEST_CASE("Sumner counts a guardian beaten by the session shard with the option off too",
          "[game][players][progression-view][archipelago][hints]") {
    const Seed seed(false);
    std::vector<ClassProgress> party(2);
    earnTownOwnMountain(party[0].relics);
    const HintKnowledge knowledge = HintKnowledge::ofParty(party);
    CHECK(knowledge.guardiansBeaten == (1U << kMountainWorld));
}

TEST_CASE("Sumner's open temple follows the owned province shards with the option on",
          "[game][players][progression-view][archipelago][hints]") {
    const Seed seed(true);
    std::vector<ClassProgress> party(1);
    party[0].relics.shards = kProvinces; // earned, none owned
    CHECK((HintKnowledge::ofParty(party).worldsOpen & (1U << kTempleWorld)) == 0);

    party[0].relics.shards = 0; // nothing earned, all eight owned
    for (int64_t item = kTownShardItem; item < kTownShardItem + 8; ++item) {
        ArchipelagoClient::ingestItemReceivedForTest(item);
    }
    CHECK((HintKnowledge::ofParty(party).worldsOpen & (1U << kTempleWorld)) != 0);
}

TEST_CASE("Sumner's open temple follows the session province shards with the option off too",
          "[game][players][progression-view][archipelago][hints]") {
    const Seed seed(false);
    std::vector<ClassProgress> party(1);
    party[0].relics.shards = kProvinces; // earned locally: not the answer in a session
    CHECK((HintKnowledge::ofParty(party).worldsOpen & (1U << kTempleWorld)) == 0);

    party[0].relics.shards = 0;
    for (int64_t item = kTownShardItem; item < kTownShardItem + 8; ++item) {
        ArchipelagoClient::ingestItemReceivedForTest(item); // the session owns all eight
    }
    CHECK((HintKnowledge::ofParty(party).worldsOpen & (1U << kTempleWorld)) != 0);
}

TEST_CASE("the rune meter follows the owned temple shard with the option on",
          "[game][players][progression-view][archipelago][rune-meter]") {
    const Seed seed(true);
    std::array<PartyMember, 1> party{};
    party[0].save.progress().relics.shards = orderBit(kTempleWorld); // earned, not owned
    CHECK_FALSE(RuneMeter::eligible(0, kTownWorld, party));

    party[0].save.progress().relics.shards = 0;
    ArchipelagoClient::ingestItemReceivedForTest(kTempleShardItem); // owned, not earned
    CHECK(RuneMeter::eligible(0, kTownWorld, party));
}

TEST_CASE("the rune meter follows the session temple shard with the option off too",
          "[game][players][progression-view][archipelago][rune-meter]") {
    const Seed seed(false);
    std::array<PartyMember, 1> party{};
    party[0].save.progress().relics.shards = orderBit(kTempleWorld); // earned, not owned
    CHECK_FALSE(RuneMeter::eligible(0, kTownWorld, party));

    party[0].save.progress().relics.shards = 0;
    ArchipelagoClient::ingestItemReceivedForTest(kTempleShardItem); // owned, not earned
    CHECK(RuneMeter::eligible(0, kTownWorld, party));
}

TEST_CASE("the party status box shows the owned shard keys with the option on",
          "[game][players][progression-view][archipelago][party-hud]") {
    const Seed seed(true);
    std::array<PlayerRuntime, 1> players;
    CharacterSave save;
    save.name = "ONE";
    earnTownOwnMountain(save.progress().relics);
    players[0].actor.spawn(0, save, nullptr, Vec3{0}, 0);
    CHECK(PartyHud::status(0, players).bossKeys == orderBit(kMountainWorld));
}

TEST_CASE("the party status box shows the session shard keys with the option off too",
          "[game][players][progression-view][archipelago][party-hud]") {
    const Seed seed(false);
    std::array<PlayerRuntime, 1> players;
    CharacterSave save;
    save.name = "ONE";
    earnTownOwnMountain(save.progress().relics);
    players[0].actor.spawn(0, save, nullptr, Vec3{0}, 0);
    CHECK(PartyHud::status(0, players).bossKeys == orderBit(kMountainWorld));
}

/** A one-level Town boss arena in a scratch directory, as BossSequenceTests builds one. */
struct BossFixture {
    test::FakeRenderDevice device;
    LevelWorld world;
    ItemArchive weapons;
    TextureSet textures;
    EffectTrees effects;
    LevelSoundscape audio;
    LevelCatalog levels;
    Bosses bosses;
    BossSequence sequence;
    std::array<PlayerRuntime, 2> players;

    BossFixture() {
        players[0].actor.spawn(3, {}, nullptr, Vec3{1, 2, 3}, 0);
        players[1].actor.spawn(1, {}, nullptr, Vec3{4, 5, 6}, 0);
        const auto root = test::scratchDirectory("boss-sequence-progression");
        const auto level = root / "LEVELS/LEVELG5";
        std::filesystem::create_directories(level);
        std::filesystem::create_directories(root / "wdata");
        writeTextFile(root / "wdata/TOWN.json",
                      R"({"realm":7,"prefix":"levelG","levels":[
            {"name":"G5","bossType":41,"rune":1},{"name":"G1","rune":2}]})");
        writeTextFile(level / "world.json", R"({"objects":[
            {"name":"FLOOR","object":0,"parent":-1,"position":[0,0,0]}]})");
        writeTextFile(level / "objects.json",
                      R"({"objects":[{"name":"FLOOR","file":"mesh.obj","meshTriangles":1}]})");
        writeTextFile(level / "mesh.obj",
                      "v 0 0 0\nv 1 0 0\nv 0 0 1\nvt 0 0\nvt 1 0\nvt 0 1\nvn 0 1 0\n"
                      "usemtl tex0\nf 1/1/1 2/2/1 3/3/1\n");
        writeFile(level / "skin.png", test::kTinyPng);
        writeTextFile(level / "textures.json", R"({"bitmaps":[
            {"name":"SKIN","file":"skin.png","width":2,"height":2}]})");
        test::convertModelFixture(level);
        REQUIRE(levels.load(root));
        const auto ref = levels.byName("G5");
        REQUIRE(ref.has_value());
        REQUIRE(world.load(device, root, *ref));
        REQUIRE(world.level() != nullptr);
        writeTextFile(level / "animations.json", R"({"trees":[
            {"name":"BOSSKEY","nodes":[{"name":"FLOOR","object":"FLOOR","parent":-1,"position":[0,0,0]}]},
            {"name":"WIZARD","nodes":[{"name":"FLOOR","object":"FLOOR","parent":-1,"position":[0,0,0]}]}]})");
        REQUIRE(world.items().load(level));
        sequence.bind({device, world, weapons, textures, effects, audio, &levels});
    }

    const Relics& relics(usize player) const {
        return players[player].actor.save().progress().relics;
    }
};

TEST_CASE("a boss's fall does not earn a shard for standing players with the option on",
          "[game][players][progression-view][archipelago][boss-sequence]") {
    const Seed seed(true);
    ArchipelagoClient::ingestItemReceivedForTest(kMountainShardItem); // an unrelated owned shard
    BossFixture f;
    f.players[1].life = PlayerLife::InTower;
    f.sequence.fallen(Vec3{0}, f.bosses, f.players);
    CHECK(f.sequence.victory().state().running()); // the sequence itself still plays
    CHECK(f.relics(0).shards == 0);
    CHECK(f.relics(0).pendingShards == 0);
    CHECK(f.relics(1).shards == 0);
}

TEST_CASE("a boss's fall leaves the local shards alone with the option off too",
          "[game][players][progression-view][archipelago][boss-sequence]") {
    const Seed seed(false);
    BossFixture f;
    f.players[1].life = PlayerLife::InTower;
    f.sequence.fallen(Vec3{0}, f.bosses, f.players);
    CHECK(f.relics(0).shards == 0); // the session owns the answer, not the party
    CHECK(f.relics(0).pendingShards == 0);
    CHECK(f.relics(1).shards == 0);
    // This seed never offered the Town's mirror shard, so the game keeps its own (FR-009).
    CHECK(ArchipelagoClient::progression().shardMask == orderBit(kTownWorld));
}

} // namespace
