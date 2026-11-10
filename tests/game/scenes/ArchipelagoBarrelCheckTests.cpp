#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "engine/archipelago/ArchipelagoClient.h"
#include "engine/core/Types.h"

#include "FakeRenderDevice.h"
#include "TestSupport.h"
#include "game/level/LevelCatalog.h"
#include "game/level/LevelFixtures.h"
#include "game/level/LevelWorld.h"
#include "game/party/PartyPickups.h"
#include "game/scenes/PlayScene.h"

namespace {
using namespace gdl;
using namespace gdl::game;
using gdl::archipelago::ArchipelagoClient;

// "Town - Fields - Barrel 1" is production location 29 at ItemInstance index 14 of LEVELG1.
constexpr s32 kBarrelInstance = 14;
constexpr s32 kBarrelLocation = 29;

/** A bound level whose barrel 14 was swapped to Gold, recording every location check sent.
 * Skips without the game data. */
struct BarrelDrop {
    ArchipelagoClient client;
    test::FakeRenderDevice device;
    LevelWorld world;
    ItemArchive weapons;
    EffectTrees effects;
    LevelSoundscape audio;
    LevelFixtures fixtures;
    std::vector<int64_t> sent;

    explicit BarrelDrop(bool ready) {
        const auto root = test::assetOrSkip("LEVELS/LEVELG1/WORLDS.PS2")
                              .parent_path()
                              .parent_path()
                              .parent_path();
        ArchipelagoClient::resetSessionForTest();
        client.markActive();
        client.setArchipelagoModeSelected(true);
        client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
        if (ready) {
            client.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready);
        }
        ArchipelagoClient::ingestSlotOptionForTest(ArchipelagoClient::kBarrelRandomizationKey,
                                                   "true");
        ArchipelagoClient::ingestValidLocationsForTest("[29]");
        client.cacheAssignmentForTest(kBarrelLocation, "Gold");
        client.setSendObserverForTest([this](int64_t id) { sent.push_back(id); });
        LevelCatalog catalog;
        REQUIRE(catalog.load(root));
        REQUIRE(world.load(device, root, *catalog.byName("G1")));
        fixtures.bind({.device = device,
                       .world = world,
                       .weapons = weapons,
                       .effects = effects,
                       .audio = audio,
                       .difficultyGain = 1});
        world.setPlayerCount(2);
        REQUIRE(fixtures.barrels().swapped(kBarrelInstance)); // the seed put Gold in the barrel
    }
    ~BarrelDrop() { ArchipelagoClient::resetSessionForTest(); }
    BarrelDrop(const BarrelDrop&) = delete;
    BarrelDrop& operator=(const BarrelDrop&) = delete;

    usize barrelIndex() const {
        const Breakables& barrels = fixtures.barrels();
        for (usize k = 0; k < barrels.size(); ++k) {
            if (barrels.barrel(k).instance == kBarrelInstance) {
                return k;
            }
        }
        FAIL("the level has no barrel at instance " << kBarrelInstance);
        return barrels.size();
    }

    /** Breaks the barrel; returns the placed item number of what it dropped. */
    usize breakBarrel() {
        const usize before = world.placedItems().size();
        fixtures.strikeBarrel(barrelIndex(), 10000, -1, {}, {});
        REQUIRE(world.placedItems().size() == before + 1);
        return before;
    }

    /** Breaks the barrel as the level's opponents answer for Death: an enemy is let out and no
     * pickup is placed. */
    void breakBarrelLettingDeathOut() {
        LevelFixtures::Events events{};
        events.releaseEnemy = [](s32, const Vec3&, s32) { return true; };
        const usize before = world.placedItems().size();
        fixtures.strikeBarrel(barrelIndex(), 10000, -1, {}, events);
        REQUIRE(world.placedItems().size() == before); // nothing lies on the floor to take
    }

    /** Party member @p who stands on placed pickup @p item and the party collects. Returns
     * whether it was taken. */
    bool collect(usize item, usize who = 0) {
        std::array<PlayerRuntime, 2> players;
        const Vec3 here = world.placedItems().item(item).position;
        for (usize i = 0; i < players.size(); ++i) {
            const Vec3 spot = i == who ? here : Vec3{5000.0f, 0.0f, 5000.0f};
            players.at(i).actor.spawn(static_cast<s32>(i), {}, nullptr, spot, 0);
        }
        PartyHud hud;
        LevelSoundscape sounds;
        const ClassDataSet classes;
        const PartyPickups::Services services{.world = world,
                                              .fixtures = fixtures,
                                              .hud = hud,
                                              .audio = sounds,
                                              .classes = classes,
                                              .sounds = nullptr,
                                              .help = {},
                                              .openMessage = {},
                                              .challengeCoin = {}};
        PartyPickups pickups;
        pickups.collect(device, players, services);
        return world.placedItems().item(item).taken;
    }
};
} // namespace

TEST_CASE("a broken barrel's item reports the barrel's location when taken",
          "[pickups][archipelago][location-check][barrel][assets]") {
    BarrelDrop f(true);
    const usize item = f.breakBarrel();
    CHECK(f.sent.empty()); // lying on the floor reports nothing
    CHECK(f.collect(item));
    CHECK(f.sent == std::vector<int64_t>{kBarrelLocation});
    CHECK(f.collect(item)); // already taken: nothing more is sent
    CHECK(f.sent == std::vector<int64_t>{kBarrelLocation});
}

TEST_CASE("a broken barrel whose item is left lying reports nothing",
          "[pickups][archipelago][location-check][barrel][assets]") {
    BarrelDrop f(true);
    static_cast<void>(f.breakBarrel());
    CHECK(f.sent.empty());
}

TEST_CASE("barrel randomization turned off after the bind sends nothing",
          "[pickups][archipelago][location-check][barrel][assets]") {
    BarrelDrop f(true);
    ArchipelagoClient::ingestSlotOptionForTest(ArchipelagoClient::kBarrelRandomizationKey, "false");
    const usize item = f.breakBarrel();
    CHECK(f.collect(item));
    CHECK(f.sent.empty());
}

TEST_CASE("a barrel that is no longer a valid location sends nothing",
          "[pickups][archipelago][location-check][barrel][assets]") {
    BarrelDrop f(true);
    ArchipelagoClient::ingestValidLocationsForTest("[1]");
    const usize item = f.breakBarrel();
    CHECK(f.collect(item));
    CHECK(f.sent.empty());
}

TEST_CASE("a barrel taken while not connected gives the item and sends nothing",
          "[pickups][archipelago][location-check][barrel][assets]") {
    BarrelDrop f(false);
    const usize item = f.breakBarrel();
    CHECK(f.collect(item));
    CHECK(f.sent.empty());
}

TEST_CASE("a second party member taking the item reports the check",
          "[pickups][archipelago][location-check][barrel][assets]") {
    BarrelDrop f(true);
    const usize item = f.breakBarrel();
    CHECK(f.collect(item, /*who=*/1));
    CHECK(f.sent == std::vector<int64_t>{kBarrelLocation});
}

TEST_CASE("breaking a location barrel that lets Death out sends its check once",
          "[pickups][archipelago][location-check][barrel][death-release][assets]") {
    BarrelDrop f(true);
    f.breakBarrelLettingDeathOut();
    CHECK(f.sent == std::vector<int64_t>{kBarrelLocation});
    f.fixtures.strikeBarrel(f.barrelIndex(), 10000, -1, {}, {}); // already broken
    CHECK(f.sent == std::vector<int64_t>{kBarrelLocation});
}

TEST_CASE("a barrel that lets Death out sends nothing with barrel randomization off",
          "[pickups][archipelago][location-check][barrel][death-release][assets]") {
    BarrelDrop f(true);
    ArchipelagoClient::ingestSlotOptionForTest(ArchipelagoClient::kBarrelRandomizationKey, "false");
    f.breakBarrelLettingDeathOut();
    CHECK(f.sent.empty());
}

TEST_CASE("a barrel that lets Death out sends nothing while not connected",
          "[pickups][archipelago][location-check][barrel][death-release][assets]") {
    BarrelDrop f(false);
    f.breakBarrelLettingDeathOut();
    CHECK(f.sent.empty());
}
