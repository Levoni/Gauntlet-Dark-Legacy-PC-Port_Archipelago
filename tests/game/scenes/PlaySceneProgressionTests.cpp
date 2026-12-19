#include <array>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

#include <catch2/catch_test_macros.hpp>

#include "engine/archipelago/ArchipelagoClient.h"
#include "engine/assets/StringTable.h"
#include "engine/core/Types.h"

#include "FakeRenderDevice.h"
#include "TestSupport.h"
#include "game/characters/CharacterSave.h"
#include "game/config/GameConfig.h"
#include "game/level/LevelCatalog.h"
#include "game/level/TowerAccess.h"
#include "game/scenes/PlayScene.h"

// The live wiring of the progression items in the tower: an item received while the party
// stands there takes effect on the next frame (FR-022, FR-024), through the scene's own
// refreshProgression, not through the pure TowerAccess/LevelTriggers seams tested elsewhere.

namespace {

using namespace gdl;
using namespace gdl::game;
using gdl::archipelago::ArchipelagoClient;

constexpr int64_t kTownFieldsUnlock = 1102; ///< G1, the Town's first level
constexpr int64_t kTownTownUnlock = 1103;   ///< G2
constexpr int64_t kTownShard = 1084;        ///< the shard of tower order 1
constexpr int64_t kTownRealmItem = 1094;    ///< the Town's crystal door
constexpr s32 kTownWorld = 7;
constexpr s32 kTownGate = 1; ///< the Town's crystal door wants 15
constexpr u16 kOrderOne = 1U << 1;

/** Brings the tower up with one fresh character and runs it until it has finished spawning, so
 * the next update() is a live tower frame. Skips the test when the game data is absent. */
struct TowerFixture {
    test::FakeRenderDevice device;
    LevelCatalog catalog;
    LevelWorld world;
    GameConfig config;
    StringTable strings;
    GameContext context;
    PlayScene scene;

    TowerFixture() {
        const auto root = test::assetOrSkip("LEVELS/LEVELL1/WORLDS.PS2")
                              .parent_path()
                              .parent_path()
                              .parent_path();
        REQUIRE(catalog.load(root));
        REQUIRE(world.load(device, root, *catalog.byName("L1")));
        REQUIRE(config.loadFile(test::dataDirectory() / "config.json"));
        REQUIRE(strings.load(test::dataDirectory() / "text", config.text.language));
        context.config = &config;
        context.strings = &strings;
        context.levels = &catalog;
        context.unpackedRoot = root;
        CharacterSave save;
        save.name = "TEST";
        PlayOptions options;
        options.welcome = false;
        const std::array party{PartyMember{0, save}};
        REQUIRE(scene.open(device, context, world, party, options));
        REQUIRE(scene.actor(0));
        for (s32 frame = 0; frame < 1800 && scene.spawning(); ++frame) {
            REQUIRE(scene.update(1.0 / 60, {}) == PlayOutcome::Running);
        }
        REQUIRE_FALSE(scene.spawning());
    }

    void step(s32 frames = 2) {
        for (s32 frame = 0; frame < frames; ++frame) {
            REQUIRE(scene.update(1.0 / 60, {}) == PlayOutcome::Running);
        }
    }

    /** Whether the portal to `tag` (a level's exit tag, such as "g1") stands shut. */
    bool shut(std::string_view tag) const {
        const ExitPortals& portals = scene.portals();
        std::optional<bool> result;
        for (usize i = 0; i < portals.size() && !result; ++i) {
            if (portals.portal(i).tag == tag) {
                result = portals.portal(i).shut;
            }
        }
        INFO("portal " << tag);
        REQUIRE(result.has_value());
        return *result;
    }

    /** Whether the Town's crystal door (the trigger wanting gate 1's crystals) has opened. */
    bool townDoorFired() const {
        const LevelTriggers& triggers = world.triggers();
        std::optional<bool> result;
        for (usize i = 0; i < triggers.size() && !result; ++i) {
            const LevelTrigger& trigger = triggers.trigger(i);
            if (trigger.needsCrystals() && trigger.id == kTownGate) {
                result = trigger.fired;
            }
        }
        REQUIRE(result.has_value());
        return *result;
    }
    const Relics& relics() const { return scene.actor(0)->save().progress().relics; }
};

struct ClientGuard {
    ArchipelagoClient client;
    ClientGuard() {
        client.markActive();
        client.setArchipelagoModeSelected(true);
    }
};

TEST_CASE("an unlock item received in the tower opens its portal on the next frame",
          "[game][screens][play-scene][archipelago][portals][assets]") {
    const ClientGuard guard;
    REQUIRE(ArchipelagoClient::ingestSlotOptionForTest(ArchipelagoClient::kLevelUnlockItemsKey,
                                                       "true"));
    TowerFixture tower;
    // Level unlocks on and nothing owned: even a realm's first portal stands shut.
    CHECK(tower.shut("g1"));
    CHECK(tower.shut("g2"));
    tower.step();
    CHECK(tower.shut("g1"));

    ArchipelagoClient::ingestItemReceivedForTest(kTownFieldsUnlock);
    tower.step();
    CHECK_FALSE(tower.shut("g1"));
    CHECK(tower.shut("g2")); // its own item has not come
    CHECK(tower.shut("g3"));

    // The previous-level rule is gone: the second level opens on its own item, with G1 unbeaten.
    ArchipelagoClient::ingestItemReceivedForTest(kTownTownUnlock);
    tower.step();
    CHECK_FALSE(tower.shut("g2"));
    CHECK(tower.shut("g3"));
}

TEST_CASE("an unlock item changes nothing in the tower while the level option is off",
          "[game][screens][play-scene][archipelago][portals][assets]") {
    const ClientGuard guard;
    REQUIRE(ArchipelagoClient::ingestSlotOptionForTest(ArchipelagoClient::kRealmUnlockItemsKey,
                                                       "true")); // another option only
    TowerFixture tower;
    CHECK_FALSE(tower.shut("g1")); // the realm's first portal, as in the normal game
    CHECK(tower.shut("g2"));
    ArchipelagoClient::ingestItemReceivedForTest(kTownTownUnlock);
    tower.step();
    CHECK_FALSE(tower.shut("g1"));
    CHECK(tower.shut("g2"));
}

TEST_CASE("a shard item received in the tower counts and queues its ceremony",
          "[game][screens][play-scene][archipelago][shards][assets]") {
    const ClientGuard guard;
    REQUIRE(ArchipelagoClient::ingestSlotOptionForTest(ArchipelagoClient::kShardRandomizationKey,
                                                       "true"));
    TowerFixture tower;
    CHECK((tower.relics().shards & kOrderOne) == 0);

    ArchipelagoClient::ingestItemReceivedForTest(kTownShard);
    tower.step(1);
    CHECK((tower.relics().shards & kOrderOne) != 0);
    CHECK((tower.relics().pendingShards & kOrderOne) != 0);
}

TEST_CASE("a shard item counts and queues its ceremony with the shard option off too",
          "[game][screens][play-scene][archipelago][shards][assets]") {
    const ClientGuard guard;
    REQUIRE(ArchipelagoClient::ingestSlotOptionForTest(ArchipelagoClient::kLevelUnlockItemsKey,
                                                       "true"));
    TowerFixture tower;
    CHECK((tower.relics().shards & kOrderOne) == 0);
    ArchipelagoClient::ingestItemReceivedForTest(kTownShard);
    tower.step();
    // The session owns the shard set whatever the option says, and held shards are mirrored into
    // the save so the tower's ceremony still plays (FR-003, FR-005).
    CHECK((tower.relics().shards & kOrderOne) != 0);
    CHECK((tower.relics().pendingShards & kOrderOne) != 0);
}

TEST_CASE("a realm item received in the tower opens its crystal door on the next frame",
          "[game][screens][play-scene][archipelago][tower-access][assets]") {
    const ClientGuard guard;
    REQUIRE(ArchipelagoClient::ingestSlotOptionForTest(ArchipelagoClient::kRealmUnlockItemsKey,
                                                       "true"));
    TowerFixture tower;
    CHECK_FALSE(tower.townDoorFired());
    tower.step();
    CHECK_FALSE(tower.townDoorFired());
    // The party's own view of the world, as the scene rebuilds it, also moves with the item.
    CHECK_FALSE(TowerAccess{tower.scene.party()}.worldOpen(kTownWorld));

    ArchipelagoClient::ingestItemReceivedForTest(kTownRealmItem);
    tower.step(1);
    CHECK(tower.townDoorFired());
    CHECK(TowerAccess{tower.scene.party()}.worldOpen(kTownWorld));
}

TEST_CASE("without the Archipelago mode the tower opens as in the normal game",
          "[game][screens][play-scene][archipelago][portals][assets]") {
    // Options and items arrive, but the mode is not selected: they are ignored.
    ArchipelagoClient client;
    client.markActive();
    client.setArchipelagoModeSelected(false);
    REQUIRE(ArchipelagoClient::ingestSlotOptionForTest(ArchipelagoClient::kLevelUnlockItemsKey,
                                                       "true"));
    REQUIRE(ArchipelagoClient::ingestSlotOptionForTest(ArchipelagoClient::kRealmUnlockItemsKey,
                                                       "true"));
    TowerFixture tower;
    CHECK_FALSE(tower.shut("g1")); // a fresh character has only each realm's first portal open
    CHECK(tower.shut("g2"));
    CHECK(tower.shut("g3"));
    CHECK_FALSE(tower.shut("b1"));
    CHECK(tower.shut("b2"));

    ArchipelagoClient::ingestItemReceivedForTest(kTownTownUnlock);
    ArchipelagoClient::ingestItemReceivedForTest(kTownRealmItem);
    tower.step();
    CHECK_FALSE(tower.shut("g1"));
    CHECK(tower.shut("g2"));
    CHECK_FALSE(tower.townDoorFired());
}

TEST_CASE("with no client at all the tower opens as in the normal game",
          "[game][screens][play-scene][archipelago][portals][assets]") {
    TowerFixture tower;
    CHECK_FALSE(tower.shut("g1"));
    CHECK(tower.shut("g2"));
    CHECK_FALSE(tower.shut("b1"));
    tower.step();
    CHECK_FALSE(tower.shut("g1"));
    CHECK(tower.shut("g2"));
    CHECK_FALSE(tower.townDoorFired());
}

} // namespace
