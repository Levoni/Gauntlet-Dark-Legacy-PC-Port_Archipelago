#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "engine/archipelago/ArchipelagoClient.h"
#include "engine/archipelago/ProgressionItems.h"
#include "engine/core/Types.h"

#include "FakeRenderDevice.h"
#include "TestSupport.h"
#include "game/characters/Progression.h"
#include "game/level/ArchipelagoGenericItem.h"
#include "game/level/LevelCatalog.h"
#include "game/level/LevelFixtures.h"
#include "game/level/LevelWorld.h"
#include "game/party/PartyPickups.h"
#include "game/scenes/PlayScene.h"

namespace {
using namespace gdl;
using namespace gdl::game;
using gdl::archipelago::ArchipelagoClient;

constexpr int kOther = ArchipelagoClient::kTestOwnSlot + 1;
constexpr s32 kFieldsRunestone = 466;
constexpr s32 kFieldsGargoyleKey = 465;
constexpr s32 kCemetaryLegend = 441;
// "Town - Fields - Barrel 1" is production location 29 at ItemInstance index 14 of LEVELG1.
constexpr s32 kBarrelInstance = 14;
constexpr s32 kBarrelLocation = 29;

/** Everything a no-effect pickup must leave alone. */
struct Snapshot {
    s32 gold = 0;
    s32 keys = 0;
    s32 health = 0;
    decltype(Relics::runes) runes{};
    decltype(Relics::gargoylePieces) pieces{};
    bool operator==(const Snapshot&) const = default;
};

Snapshot snapshot(CharacterSave& save) {
    const auto& progress = save.progress();
    return {save.gold, progress.inventory.keys, save.health(), progress.relics.runes,
            progress.relics.gargoylePieces};
}

std::filesystem::path realRoot() {
    return test::assetOrSkip("LEVELS/LEVELG1/WORLDS.PS2").parent_path().parent_path().parent_path();
}

std::string firstOf(std::string_view category) {
    for (const auto& item : archipelago::progressionItems()) {
        if (item.category == category) {
            return item.name;
        }
    }
    FAIL("no progression item in category " << category);
    return {};
}

/** One party of one standing on a pickup; collects it and records the save before and after. */
bool collect(test::FakeRenderDevice& device, LevelWorld& world, LevelFixtures& fixtures, usize item,
             Snapshot& before, Snapshot& after) {
    world.setPlayerCount(1);
    std::array<PlayerRuntime, 1> players;
    players[0].actor.spawn(0, {}, nullptr, world.placedItems().item(item).position, 0);
    before = snapshot(players[0].actor.save());
    PartyHud hud;
    LevelSoundscape audio;
    const ClassDataSet classes;
    const PartyPickups::Services services{.world = world,
                                          .fixtures = fixtures,
                                          .hud = hud,
                                          .audio = audio,
                                          .classes = classes,
                                          .sounds = nullptr,
                                          .help = {},
                                          .openMessage = {},
                                          .challengeCoin = {}};
    PartyPickups pickups;
    pickups.collect(device, players, services);
    after = snapshot(players[0].actor.save());
    return world.placedItems().item(item).taken;
}

/** The real G1 or G3 loaded in Archipelago mode with one floor location assigned @p item, and
 * every location check the game sends recorded. */
struct FloorLocation {
    ArchipelagoClient client;
    test::FakeRenderDevice device;
    LevelWorld world;
    LevelFixtures fixtures;
    std::vector<int64_t> sent;
    Snapshot before;
    Snapshot after;

    FloorLocation(std::string_view level, int64_t location, std::string_view item, int player,
                  std::string_view toggleKey = {}) {
        const auto root = realRoot();
        ArchipelagoClient::resetSessionForTest();
        client.markActive();
        client.setArchipelagoModeSelected(true);
        client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
        client.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready);
        if (!toggleKey.empty()) {
            ArchipelagoClient::ingestSlotOptionForTest(toggleKey, "true");
        }
        ArchipelagoClient::ingestValidLocationsForTest("[" + std::to_string(location) + "]");
        client.cacheAssignmentForTest(location, std::string(item), player);
        client.setSendObserverForTest([this](int64_t id) { sent.push_back(id); });
        LevelCatalog catalog;
        REQUIRE(catalog.load(root));
        REQUIRE(world.load(device, root, *catalog.byName(level)));
    }
    ~FloorLocation() { ArchipelagoClient::resetSessionForTest(); }
    FloorLocation(const FloorLocation&) = delete;
    FloorLocation& operator=(const FloorLocation&) = delete;

    usize pickupOf(s32 instance) const {
        const PlacedItems& placed = world.placedItems();
        for (usize i = 0; i < placed.size(); ++i) {
            if (placed.item(i).instance == instance) {
                return i;
            }
        }
        FAIL_CHECK("no placed pickup for layout instance " << instance);
        return placed.size();
    }
    bool collectAt(usize item) { return collect(device, world, fixtures, item, before, after); }
};

TEST_CASE("another player's item at a runestone spot is collected for its check alone",
          "[pickups][archipelago][generic-item][location-check][assets]") {
    const ScopedGenericItemArtRootForTest art(GDL_TEST_ARCHIPELAGO_ART_DIR);
    FloorLocation g1("G1", 62, "Key", kOther);
    const usize item = g1.pickupOf(kFieldsRunestone);
    REQUIRE(g1.world.placedItems().item(item).name == "ARCHIPELAGO");
    CHECK(g1.sent.empty()); // lying on the floor reports nothing
    CHECK(g1.collectAt(item));
    CHECK(g1.sent == std::vector<int64_t>{62});
    CHECK(g1.after == g1.before); // nothing granted
}

TEST_CASE("an own unlock at a runestone spot is collected for its check alone",
          "[pickups][archipelago][generic-item][location-check][assets]") {
    const ScopedGenericItemArtRootForTest art(GDL_TEST_ARCHIPELAGO_ART_DIR);
    for (const char* category : {"Mirror Shard", "Realm Unlock", "Level Unlock"}) {
        CAPTURE(category);
        FloorLocation g1("G1", 62, firstOf(category), ArchipelagoClient::kTestOwnSlot);
        const usize item = g1.pickupOf(kFieldsRunestone);
        REQUIRE(g1.world.placedItems().item(item).name == "ARCHIPELAGO");
        CHECK(g1.collectAt(item));
        CHECK(g1.sent == std::vector<int64_t>{62});
        CHECK(g1.after == g1.before); // the unlock arrives from the server, not from the pickup
        CHECK(g1.collectAt(item));    // already taken: nothing more is sent
        CHECK(g1.sent == std::vector<int64_t>{62});
    }
}

TEST_CASE("another player's item at a gargoyle key spot leaves the statue progress alone",
          "[pickups][archipelago][generic-item][location-check][gargoyle][assets]") {
    const ScopedGenericItemArtRootForTest art(GDL_TEST_ARCHIPELAGO_ART_DIR);
    FloorLocation g1("G1", 64, "Key", kOther, ArchipelagoClient::kGargoyleKeyRandomizationKey);
    const usize item = g1.pickupOf(kFieldsGargoyleKey);
    REQUIRE(g1.world.placedItems().item(item).name == "ARCHIPELAGO");
    CHECK(g1.collectAt(item));
    CHECK(g1.sent == std::vector<int64_t>{64});
    CHECK(g1.after == g1.before);
}

TEST_CASE("another player's item at a legend item spot leaves the legend progress alone",
          "[pickups][archipelago][generic-item][location-check][legend][assets]") {
    const ScopedGenericItemArtRootForTest art(GDL_TEST_ARCHIPELAGO_ART_DIR);
    FloorLocation g3("G3", 1077, "Key", kOther, ArchipelagoClient::kLegendRandomizationKey);
    const usize item = g3.pickupOf(kCemetaryLegend);
    REQUIRE(g3.world.placedItems().item(item).name == "ARCHIPELAGO");
    CHECK(g3.collectAt(item));
    CHECK(g3.sent == std::vector<int64_t>{1077});
    CHECK(g3.after == g3.before);
}

/** A bound G1 whose barrel 14 holds another player's item. */
struct BarrelDrop {
    ArchipelagoClient client;
    test::FakeRenderDevice device;
    LevelWorld world;
    ItemArchive weapons;
    EffectTrees effects;
    LevelSoundscape audio;
    LevelFixtures fixtures;
    std::vector<int64_t> sent;

    BarrelDrop() {
        const auto root = realRoot();
        ArchipelagoClient::resetSessionForTest();
        client.markActive();
        client.setArchipelagoModeSelected(true);
        client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
        client.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready);
        ArchipelagoClient::ingestSlotOptionForTest(ArchipelagoClient::kBarrelRandomizationKey,
                                                   "true");
        ArchipelagoClient::ingestValidLocationsForTest("[29]");
        client.cacheAssignmentForTest(kBarrelLocation, "Key", kOther);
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
        world.setPlayerCount(1);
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
};

TEST_CASE(
    "another player's item in a barrel drops the generic model and is collected for its check",
    "[pickups][archipelago][generic-item][location-check][barrel][assets]") {
    const ScopedGenericItemArtRootForTest art(GDL_TEST_ARCHIPELAGO_ART_DIR);
    BarrelDrop f;
    REQUIRE(f.fixtures.barrels().swapped(kBarrelInstance));
    const usize item = f.breakBarrel();
    REQUIRE(f.world.placedItems().item(item).name == "ARCHIPELAGO");
    CHECK(f.sent.empty()); // lying on the floor reports nothing
    Snapshot before;
    Snapshot after;
    CHECK(collect(f.device, f.world, f.fixtures, item, before, after));
    CHECK(f.sent == std::vector<int64_t>{kBarrelLocation});
    CHECK(after == before);
}

} // namespace
