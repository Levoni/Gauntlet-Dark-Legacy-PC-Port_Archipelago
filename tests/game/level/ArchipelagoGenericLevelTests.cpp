#include <algorithm>
#include <filesystem>
#include <string>
#include <string_view>

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "engine/archipelago/ArchipelagoClient.h"
#include "engine/archipelago/ProgressionItems.h"

#include "../../TestSupport.h"
#include "FakeRenderDevice.h"
#include "game/level/ArchipelagoGenericItem.h"
#include "game/level/LevelCatalog.h"
#include "game/level/LevelWorld.h"

namespace {

using namespace gdl;
using namespace gdl::game;
using gdl::archipelago::ArchipelagoClient;

constexpr int kOther = ArchipelagoClient::kTestOwnSlot + 1;
constexpr usize kRunestone = 466;      // "Town - Fields - Runestone", location 62, vanilla RUNEC2
constexpr usize kGargoyleKey = 465;    // location 64
constexpr usize kCemetaryLegend = 441; // location 1077, in LEVELG3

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

/** The real G1 or G3 loaded in Archipelago mode with one location assigned @p item. */
struct GenericLevel {
    ArchipelagoClient client;
    test::FakeRenderDevice device;
    LevelWorld world;

    GenericLevel(const std::filesystem::path& root, std::string_view level, int64_t location,
                 std::string_view item, int player, std::string_view toggleKey = {}) {
        ArchipelagoClient::resetSessionForTest();
        client.markActive();
        client.setArchipelagoModeSelected(true);
        client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
        if (!toggleKey.empty()) {
            ArchipelagoClient::ingestSlotOptionForTest(toggleKey, "true");
        }
        ArchipelagoClient::ingestValidLocationsForTest("[" + std::to_string(location) + "]");
        client.cacheAssignmentForTest(location, std::string(item), player);
        LevelCatalog catalog;
        REQUIRE(catalog.load(root));
        REQUIRE(world.load(device, root, *catalog.byName(level)));
    }
    ~GenericLevel() { ArchipelagoClient::resetSessionForTest(); }
    GenericLevel(const GenericLevel&) = delete;
    GenericLevel& operator=(const GenericLevel&) = delete;

    std::string record(usize instance) const {
        const auto& layout = world.layout();
        return layout.itemInfos()[static_cast<usize>(layout.itemInstances()[instance].info)].name;
    }
    const PlacedItems::Item* pickup(usize instance) const {
        const PlacedItems& placed = world.placedItems();
        for (usize i = 0; i < placed.size(); ++i) {
            if (placed.item(i).instance == static_cast<s32>(instance)) {
                return &placed.item(i);
            }
        }
        return nullptr;
    }
    bool loadedGenericArt() const {
        const auto art = world.archipelagoArt();
        return std::ranges::any_of(art,
                                   [](const auto& a) { return a.name == kGenericItemArchive; });
    }
};

TEST_CASE("another player's item at a runestone spot shows the generic model",
          "[archipelago][generic-item][levelworld][assets]") {
    const auto root = realRoot();
    const ScopedGenericItemArtRootForTest art(GDL_TEST_ARCHIPELAGO_ART_DIR);
    const GenericLevel g1(root, "G1", 62, "Key", kOther);
    CHECK(g1.record(kRunestone) == "ARCHIPELAGO");
    CHECK(g1.world.archipelagoArtReachable("ARCHIPELAGO"));
    CHECK(g1.loadedGenericArt());
    const PlacedItems::Item* pickup = g1.pickup(kRunestone);
    REQUIRE(pickup != nullptr);
    CHECK(pickup->name == "ARCHIPELAGO");
    CHECK(pickup->subtype == kGenericItemSubtype);
}

TEST_CASE("an own shard, realm unlock or level unlock shows the generic model, not an Apple",
          "[archipelago][generic-item][levelworld][assets]") {
    const auto root = realRoot();
    const ScopedGenericItemArtRootForTest art(GDL_TEST_ARCHIPELAGO_ART_DIR);
    const std::string category = GENERATE("Mirror Shard", "Realm Unlock", "Level Unlock");
    const std::string item = firstOf(category);
    CAPTURE(category, item);
    const GenericLevel g1(root, "G1", 62, item, ArchipelagoClient::kTestOwnSlot);
    CHECK(g1.record(kRunestone) == "ARCHIPELAGO");
    CHECK(g1.pickup(kRunestone) != nullptr);
}

TEST_CASE("an own item with an in-game equivalent is unchanged and loads no generic art",
          "[archipelago][generic-item][levelworld][assets]") {
    const auto root = realRoot();
    const ScopedGenericItemArtRootForTest art(GDL_TEST_ARCHIPELAGO_ART_DIR);
    const GenericLevel g1(root, "G1", 62, "Apple", ArchipelagoClient::kTestOwnSlot);
    CHECK(g1.record(kRunestone) == "APPLE");
    CHECK_FALSE(g1.loadedGenericArt());
}

TEST_CASE("an own item the game does not know keeps the vanilla runestone",
          "[archipelago][generic-item][levelworld][assets]") {
    const auto root = realRoot();
    const ScopedGenericItemArtRootForTest art(GDL_TEST_ARCHIPELAGO_ART_DIR);
    const GenericLevel g1(root, "G1", 62, "Not An Item", ArchipelagoClient::kTestOwnSlot);
    CHECK(g1.record(kRunestone) == "RUNEC2");
}

TEST_CASE("missing generic art leaves the location vanilla",
          "[archipelago][generic-item][levelworld][assets]") {
    const auto root = realRoot();
    const ScopedGenericItemArtRootForTest art(test::scratchDirectory("generic-art-missing"));
    const GenericLevel g1(root, "G1", 62, "Key", kOther);
    CHECK_FALSE(g1.world.archipelagoArtReachable("ARCHIPELAGO"));
    CHECK(g1.record(kRunestone) == "RUNEC2");
    CHECK_FALSE(g1.loadedGenericArt());
}

TEST_CASE("an unset art root leaves the location vanilla",
          "[archipelago][generic-item][levelworld][assets]") {
    const auto root = realRoot();
    const ScopedGenericItemArtRootForTest art(std::filesystem::path{});
    const GenericLevel g1(root, "G1", 62, "Key", kOther);
    CHECK(g1.record(kRunestone) == "RUNEC2");
}

TEST_CASE("another player's item at a gargoyle key spot shows the generic model",
          "[archipelago][generic-item][levelworld][assets]") {
    const auto root = realRoot();
    const ScopedGenericItemArtRootForTest art(GDL_TEST_ARCHIPELAGO_ART_DIR);
    const GenericLevel g1(root, "G1", 64, "Key", kOther,
                          ArchipelagoClient::kGargoyleKeyRandomizationKey);
    CHECK(g1.record(kGargoyleKey) == "ARCHIPELAGO");
}

TEST_CASE("another player's item at a legend item spot shows the generic model",
          "[archipelago][generic-item][levelworld][assets]") {
    const auto root = realRoot();
    const ScopedGenericItemArtRootForTest art(GDL_TEST_ARCHIPELAGO_ART_DIR);
    const GenericLevel g3(root, "G3", 1077, "Key", kOther,
                          ArchipelagoClient::kLegendRandomizationKey);
    CHECK(g3.record(kCemetaryLegend) == "ARCHIPELAGO");
}

TEST_CASE("the generic item figure is drawn double-sided",
          "[archipelago][generic-item][levelworld][assets]") {
    const auto root = realRoot();
    const ScopedGenericItemArtRootForTest art(GDL_TEST_ARCHIPELAGO_ART_DIR);
    GenericLevel g1(root, "G1", 62, "Key", kOther);
    CHECK(g1.record(kRunestone) == "ARCHIPELAGO");
    const PlacedItems::Item* pickup = g1.pickup(kRunestone);
    REQUIRE(pickup != nullptr);
    REQUIRE(pickup->model != nullptr);
    REQUIRE(pickup->model->bound());
    g1.device.draws.clear();
    pickup->model->draw(g1.device, Mat4{1.0f}, Mat4{1.0f});
    REQUIRE(!g1.device.draws.empty());
    for (const auto& draw : g1.device.draws) {
        CHECK_FALSE(draw.state.cullBack);
    }
}

TEST_CASE("a non-generic pickup figure still culls its back faces",
          "[archipelago][generic-item][levelworld][assets]") {
    const auto root = realRoot();
    const ScopedGenericItemArtRootForTest art(GDL_TEST_ARCHIPELAGO_ART_DIR);
    GenericLevel g1(root, "G1", 62, "Apple", ArchipelagoClient::kTestOwnSlot);
    CHECK(g1.record(kRunestone) == "APPLE");
    const PlacedItems::Item* pickup = g1.pickup(kRunestone);
    REQUIRE(pickup != nullptr);
    REQUIRE(pickup->model != nullptr);
    REQUIRE(pickup->model->bound());
    g1.device.draws.clear();
    pickup->model->draw(g1.device, Mat4{1.0f}, Mat4{1.0f});
    REQUIRE(!g1.device.draws.empty());
    for (const auto& draw : g1.device.draws) {
        CHECK(draw.state.cullBack);
    }
}

} // namespace
