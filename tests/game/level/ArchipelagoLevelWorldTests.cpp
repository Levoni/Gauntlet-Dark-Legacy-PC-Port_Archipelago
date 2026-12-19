#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "engine/archipelago/ArchipelagoClient.h"

#include "../../TestSupport.h"
#include "../../engine/world/SampleLevel.h"
#include "FakeRenderDevice.h"
#include "game/level/ArchipelagoGenericItem.h"
#include "game/level/ArchipelagoItemArt.h"
#include "game/level/ArchipelagoItemTable.h"
#include "game/level/LevelCatalog.h"
#include "game/level/LevelWorld.h"

namespace {

using namespace gdl;
using namespace gdl::game;
using gdl::archipelago::ArchipelagoClient;

const LevelRef kSampleRef{"TEST", 0, "TEST", "", "", "", "", 0};

/** Loads the sample level into @p world; the level's records are the fixture's baseline. */
void loadSample(LevelWorld& world, test::FakeRenderDevice& device, std::string_view name) {
    REQUIRE(world.load(device, test::sampleLevel(name), kSampleRef));
}

/** The unpacked root holding the real LEVELG1; skips the test when the game data is absent. */
std::filesystem::path realRoot() {
    return test::assetOrSkip("LEVELS/LEVELG1/WORLDS.PS2").parent_path().parent_path().parent_path();
}

/** Loads the real G1 into @p world with the given own-chest assignments (Archipelago mode on
 * when @p assignments is non-null). Location ids 1..10 are G1's chests. */
struct RealG1 {
    ArchipelagoClient client;
    test::FakeRenderDevice device;
    LevelWorld world;

    RealG1(const std::filesystem::path& root, const std::vector<std::string>* assignments) {
        ArchipelagoClient::resetSessionForTest();
        if (assignments != nullptr) {
            client.markActive();
            client.setArchipelagoModeSelected(true);
            client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
            // Chests are now opt-in: enable chest randomization and list every assigned chest
            // location (ids 1..N) as valid so the assignments below are applied.
            ArchipelagoClient::ingestSlotOptionForTest(ArchipelagoClient::kChestRandomizationKey,
                                                       "1");
            std::string validList = "[";
            for (usize i = 0; i < assignments->size(); ++i) {
                validList += (i == 0 ? "" : ",") + std::to_string(i + 1);
            }
            validList += ']';
            ArchipelagoClient::ingestValidLocationsForTest(validList);
            for (usize i = 0; i < assignments->size(); ++i) {
                client.cacheAssignmentForTest(static_cast<int64_t>(i) + 1, (*assignments)[i]);
            }
        }
        LevelCatalog catalog;
        REQUIRE(catalog.load(root));
        REQUIRE(world.load(device, root, *catalog.byName("G1")));
    }
};

/** Loads the real G1 with one assignment for its runestone: location 62, layout instance 466,
 * vanilla record RUNEC2. */
struct RunestoneG1 {
    static constexpr usize kInstance = 466;

    ArchipelagoClient client;
    test::FakeRenderDevice device;
    LevelWorld world;

    RunestoneG1(const std::filesystem::path& root, std::string_view item, bool listed = true,
                int player = ArchipelagoClient::kTestOwnSlot) {
        ArchipelagoClient::resetSessionForTest();
        client.markActive();
        client.setArchipelagoModeSelected(true);
        client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
        if (listed) {
            ArchipelagoClient::ingestValidLocationsForTest("[62]");
        }
        if (!item.empty()) {
            client.cacheAssignmentForTest(62, std::string(item), player);
        }
        LevelCatalog catalog;
        REQUIRE(catalog.load(root));
        REQUIRE(world.load(device, root, *catalog.byName("G1")));
    }

    /** The record the runestone's layout entry now names. */
    std::string record() const {
        const auto& layout = world.layout();
        return layout.itemInfos()[static_cast<usize>(layout.itemInstances()[kInstance].info)].name;
    }

    /** The placed pickup standing for the runestone's layout entry, or null. */
    const PlacedItems::Item* pickup() const {
        const PlacedItems& placed = world.placedItems();
        for (usize i = 0; i < placed.size(); ++i) {
            if (placed.item(i).instance == static_cast<s32>(kInstance)) {
                return &placed.item(i);
            }
        }
        return nullptr;
    }
};

/** Loads the real G1 with one assignment for its gargoyle key: location 64, layout instance
 * 465. The toggle is on unless @p randomize is false. */
struct GargoyleKeyG1 {
    static constexpr usize kInstance = 465;

    ArchipelagoClient client;
    test::FakeRenderDevice device;
    LevelWorld world;

    GargoyleKeyG1(const std::filesystem::path& root, std::string_view item, bool listed = true,
                  bool randomize = true, int player = ArchipelagoClient::kTestOwnSlot) {
        ArchipelagoClient::resetSessionForTest();
        client.markActive();
        client.setArchipelagoModeSelected(true);
        client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
        if (randomize) {
            ArchipelagoClient::ingestSlotOptionForTest(
                ArchipelagoClient::kGargoyleKeyRandomizationKey, "true");
        }
        if (listed) {
            ArchipelagoClient::ingestValidLocationsForTest("[64]");
        }
        if (!item.empty()) {
            client.cacheAssignmentForTest(64, std::string(item), player);
        }
        LevelCatalog catalog;
        REQUIRE(catalog.load(root));
        REQUIRE(world.load(device, root, *catalog.byName("G1")));
    }

    /** The record the gargoyle key's layout entry now names. */
    std::string record() const {
        const auto& layout = world.layout();
        return layout.itemInfos()[static_cast<usize>(layout.itemInstances()[kInstance].info)].name;
    }

    /** The placed pickup standing for the gargoyle key's layout entry, or null. */
    const PlacedItems::Item* pickup() const {
        const PlacedItems& placed = world.placedItems();
        for (usize i = 0; i < placed.size(); ++i) {
            if (placed.item(i).instance == static_cast<s32>(kInstance)) {
                return &placed.item(i);
            }
        }
        return nullptr;
    }
};

/** The unpacked root holding the real LEVELA1; skips the test when the game data is absent. */
std::filesystem::path realA1Root() {
    return test::assetOrSkip("LEVELS/LEVELA1/WORLDS.PS2").parent_path().parent_path().parent_path();
}

/** Loads the real A1 with one assignment for its gargoyle mini-boss: location 5575, layout
 * instance 134. The Gargoyle key toggle is on unless @p randomize is false. */
struct GargoyleBossA1 {
    static constexpr usize kInstance = 134;
    ArchipelagoClient client;
    test::FakeRenderDevice device;
    LevelWorld world;
    GargoyleBossA1(const std::filesystem::path& root, std::string_view item, bool listed = true,
                   bool randomize = true, int player = ArchipelagoClient::kTestOwnSlot) {
        ArchipelagoClient::resetSessionForTest();
        client.markActive();
        client.setArchipelagoModeSelected(true);
        client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
        if (randomize) {
            ArchipelagoClient::ingestSlotOptionForTest(
                ArchipelagoClient::kGargoyleKeyRandomizationKey, "true");
        }
        if (listed) {
            ArchipelagoClient::ingestValidLocationsForTest("[5575]");
        }
        if (!item.empty()) {
            client.cacheAssignmentForTest(5575, std::string(item), player);
        }
        LevelCatalog catalog;
        REQUIRE(catalog.load(root));
        REQUIRE(world.load(device, root, *catalog.byName("A1")));
    }
    /** The hidden pickup placed for the mini-boss, or null. */
    const PlacedItems::Item* pickup() const {
        const PlacedItems& placed = world.placedItems();
        for (usize i = 0; i < placed.size(); ++i) {
            if (placed.item(i).instance == static_cast<s32>(kInstance)) {
                return &placed.item(i);
            }
        }
        return nullptr;
    }
};
} // namespace

TEST_CASE("a rune assigned to a chest is placeable with its own art", "[archipelago][levelworld]") {
    const auto root = realRoot();
    const std::vector<std::string> assigned{"Rune B1"};
    RealG1 g1(root, &assigned);
    REQUIRE(g1.world.archipelagoArt().size() == 1);
    CHECK(g1.world.placedItems().archives().size() == 3);
    const s32 record = g1.world.archipelagoRecord("RUNEB1");
    REQUIRE(record >= 0);
    const usize before = g1.world.placedItems().size();
    CHECK(g1.world.placeItemRecord(g1.device, record, Vec3{0.0f, 0.0f, 0.0f}));
    CHECK(g1.world.placedItems().size() == before + 1);
}

TEST_CASE("without an assigned rune the level's scope is unchanged", "[archipelago][levelworld]") {
    const auto root = realRoot();
    SECTION("mode off") {
        RealG1 g1(root, nullptr);
        CHECK(g1.world.archipelagoArt().empty());
        CHECK(g1.world.placedItems().archives().size() == 2);
    }
    SECTION("mode on, nothing assigned") {
        const std::vector<std::string> none;
        RealG1 g1(root, &none);
        CHECK(g1.world.archipelagoArt().empty());
        CHECK(g1.world.placedItems().archives().size() == 2);
        CHECK_FALSE(g1.world.placeItemRecord(g1.device, g1.world.archipelagoRecord("RUNEB1"),
                                             Vec3{0.0f, 0.0f, 0.0f}));
    }
    SECTION("mode on, art already in the level or in POWERUPS") {
        // G's own archive holds RUNEC2; an Apple is in POWERUPS. Neither needs an extra archive.
        const std::vector<std::string> assigned{"Rune C2", "Apple"};
        RealG1 g1(root, &assigned);
        CHECK(g1.world.archipelagoArt().empty());
        CHECK(g1.world.placedItems().archives().size() == 2);
        CHECK(g1.world.placeItemRecord(g1.device, g1.world.archipelagoRecord("RUNEC2"),
                                       Vec3{0.0f, 0.0f, 0.0f}));
    }
}

TEST_CASE("every placeable Archipelago pickup has art in G1's pickup scope",
          "[archipelago][levelworld]") {
    const auto root = realRoot();
    std::vector<std::string> runes;
    for (const auto& [name, mapping] : ArchipelagoClient::getAllItemMappings()) {
        if (!archipelagoArtArchive(mapping.recordName).empty()) {
            runes.push_back(name);
        }
    }
    REQUIRE(runes.size() == 22); // 13 runestones and 9 legend items
    const std::vector<std::string> firstTen(runes.begin(), runes.begin() + 10);
    const std::vector<std::string> second(runes.begin() + 10, runes.begin() + 20);
    const std::vector<std::string> rest(runes.begin() + 20, runes.end());

    // Chests and Death are not pickups; a Time Bomb only ever sits in a trapped chest.
    const auto placeable = [](const ItemInfo& info) {
        return info.type == 1 && info.name != "TIMEBOMB";
    };
    std::vector<std::string> unreachable;
    usize checked = 0;
    // Records served by POWERUPS need no assignment; the runes are assigned one chest each
    // (G1 has ten chests, hence three batches), after which the whole table must be reachable.
    for (const auto* batch : {&firstTen, &second, &rest}) {
        RealG1 g1(root, batch);
        const AssetScope scope(g1.world.placedItems().archives());
        for (const ItemInfo& info : archipelagoItemInfos()) {
            const bool rune = !archipelagoArtArchive(info.name).empty();
            const bool assigned = std::ranges::any_of(*batch, [&](const std::string& name) {
                const auto* mapping = ArchipelagoClient::getItemMapping(name);
                return mapping != nullptr && mapping->recordName == info.name;
            });
            if (!placeable(info) || (rune && !assigned)) {
                continue;
            }
            ++checked;
            if (!scope.findTree(info.name).has_value()) {
                unreachable.push_back(info.name);
            }
        }
    }
    CAPTURE(unreachable);
    CHECK(unreachable.empty());
    CHECK(checked >= 70); // every pickup was looked up at least once
}

TEST_CASE("a level loaded without Archipelago keeps its own item table",
          "[archipelago][levelworld]") {
    ArchipelagoClient::resetSessionForTest(); // a session() from another test may be active
    REQUIRE(ArchipelagoClient::current() == nullptr);
    test::FakeRenderDevice device;
    LevelWorld world;
    loadSample(world, device, "ap-levelworld-off");
    CHECK(world.archipelagoRecord("APPLE") == -1);
    const usize plain = world.layout().itemInfos().size();

    // The client exists but the mode is not selected: still untouched.
    ArchipelagoClient client;
    client.markActive();
    loadSample(world, device, "ap-levelworld-unselected");
    CHECK(world.layout().itemInfos().size() == plain);
    CHECK(world.archipelagoRecord("APPLE") == -1);
}

TEST_CASE("an Archipelago level load appends the baked item table after its own records",
          "[archipelago][levelworld]") {
    test::FakeRenderDevice device;
    LevelWorld world;
    loadSample(world, device, "ap-levelworld-baseline");
    const std::vector<ItemInfo> original = world.layout().itemInfos();

    ArchipelagoClient client;
    client.markActive();
    client.setArchipelagoModeSelected(true);
    loadSample(world, device, "ap-levelworld-on");
    const auto& infos = world.layout().itemInfos();
    REQUIRE(infos.size() == original.size() + archipelagoItemInfos().size());
    for (usize i = 0; i < original.size(); ++i) {
        CHECK(infos[i].name == original[i].name);
        CHECK(infos[i].type == original[i].type);
        CHECK(infos[i].subtype == original[i].subtype);
    }

    const s32 apple = world.archipelagoRecord("APPLE");
    REQUIRE(apple >= static_cast<s32>(original.size()));
    CHECK(infos[static_cast<usize>(apple)].name == "APPLE");
    CHECK(world.archipelagoRecord("NOPE") == -1);

    // Reloading does not stack the table, and clearing forgets it.
    loadSample(world, device, "ap-levelworld-on-again");
    CHECK(world.layout().itemInfos().size() == original.size() + archipelagoItemInfos().size());
    world.clear();
    CHECK(world.archipelagoRecord("APPLE") == -1);
}

TEST_CASE("a world remembers the Archipelago mode it was loaded under",
          "[archipelago][levelworld]") {
    ArchipelagoClient::resetSessionForTest();
    test::FakeRenderDevice device;
    LevelWorld world;
    CHECK_FALSE(world.archipelagoLoaded());
    loadSample(world, device, "ap-loaded-off");
    CHECK_FALSE(world.archipelagoLoaded());

    ArchipelagoClient client;
    client.markActive();
    client.setArchipelagoModeSelected(true);
    loadSample(world, device, "ap-loaded-on");
    CHECK(world.archipelagoLoaded());

    client.setArchipelagoModeSelected(false);
    CHECK(world.archipelagoLoaded()); // the build is unchanged until it is reloaded
    loadSample(world, device, "ap-loaded-off-again");
    CHECK_FALSE(world.archipelagoLoaded());

    client.setArchipelagoModeSelected(true);
    loadSample(world, device, "ap-loaded-on-2");
    world.clear();
    CHECK_FALSE(world.archipelagoLoaded());
}

TEST_CASE("a built world is reloaded for another level or when Archipelago is involved",
          "[archipelago][levelworld]") {
    ArchipelagoClient::resetSessionForTest();
    test::FakeRenderDevice device;
    LevelWorld world;
    const LevelRef other{"OTHR", 1, "OTHR", "", "", "", "", 0};
    CHECK(world.needsReload(kSampleRef, false)); // nothing built yet

    loadSample(world, device, "ap-reload-plain");
    CHECK_FALSE(world.needsReload(kSampleRef, false));
    CHECK(world.needsReload(other, false));
    CHECK(world.needsReload(kSampleRef, true)); // the mode turned on

    ArchipelagoClient client;
    client.markActive();
    client.setArchipelagoModeSelected(true);
    loadSample(world, device, "ap-reload-on");
    CHECK(world.needsReload(kSampleRef, true));  // snapshot may be stale
    CHECK(world.needsReload(kSampleRef, false)); // the mode turned off: no leak
    CHECK(world.needsReload(other, true));
}

TEST_CASE("art reachable at load covers the plain, the level's own and the extra archives",
          "[archipelago][levelworld]") {
    const auto root = realRoot();
    const std::vector<std::string> assigned{"Rune B1", "Rune C2", "Apple"};
    RealG1 g1(root, &assigned);
    CHECK(g1.world.archipelagoArtReachable("APPLE"));
    CHECK(g1.world.archipelagoArtReachable("RUNEB1")); // extra archive loaded
    CHECK(g1.world.archipelagoArtReachable("RUNEC2")); // the level's own archive
    CHECK_FALSE(g1.world.archipelagoArtReachable("RUNEA1")); // never assigned, never loaded
    g1.world.clear();
    CHECK_FALSE(g1.world.archipelagoArtReachable("RUNEB1"));
}

TEST_CASE("a rune assigned only after the load is not reachable", "[archipelago][levelworld]") {
    const auto root = realRoot();
    const std::vector<std::string> none;
    RealG1 g1(root, &none);
    g1.client.cacheAssignmentForTest(1, "Rune B1");
    CHECK(g1.world.archipelagoArtReachable("APPLE"));
    CHECK_FALSE(g1.world.archipelagoArtReachable("RUNEB1"));
}

TEST_CASE("a listed runestone becomes its assigned pickup",
          "[archipelago][levelworld][runestone]") {
    const auto root = realRoot();
    SECTION("an ordinary item") {
        const RunestoneG1 g1(root, "Apple");
        CHECK(g1.record() == "APPLE");
        const auto* pickup = g1.pickup();
        REQUIRE(pickup != nullptr);
        CHECK(pickup->name == "APPLE");
        CHECK(pickup->subtype == 3);
    }
    SECTION("a rune whose art lives in another realm's archive") {
        const RunestoneG1 g1(root, "Rune B1");
        CHECK(g1.record() == "RUNEB1");
        REQUIRE(g1.pickup() != nullptr);
        CHECK(g1.pickup()->name == "RUNEB1");
    }
    SECTION("a progression item stands in as an Apple") {
        const RunestoneG1 g1(root, "Mirror Shard - Town");
        CHECK(g1.record() == "APPLE");
        CHECK(g1.pickup() != nullptr);
    }
    SECTION("a scroll opens at its first page") {
        const RunestoneG1 g1(root, "Scroll");
        REQUIRE(g1.pickup() != nullptr);
        CHECK(g1.pickup()->value == 1);
    }
}

TEST_CASE("a Time Bomb on a runestone becomes a Rotten Apple",
          "[archipelago][levelworld][runestone]") {
    const RunestoneG1 g1(realRoot(), "Time Bomb");
    CHECK(g1.record() == "GAPPLE");
    REQUIRE(g1.pickup() != nullptr);
    CHECK(g1.pickup()->name == "GAPPLE");
}

TEST_CASE("Death on a runestone leaves the vanilla placed-enemy loader to stand it",
          "[archipelago][levelworld][runestone]") {
    const RunestoneG1 g1(realRoot(), "Death");
    CHECK(g1.record() == "DEATH");
    const auto& infos = g1.world.layout().itemInfos();
    const auto& instance = g1.world.layout().itemInstances()[RunestoneG1::kInstance];
    CHECK(infos[static_cast<usize>(instance.info)].type == ItemInfo::kPlacedEnemy);
    CHECK(instance.params[0] == 0); // strength 0: the frozen statue
    CHECK(g1.pickup() == nullptr);  // no pickup remains
}

TEST_CASE("a runestone stays vanilla when it cannot be replaced",
          "[archipelago][levelworld][runestone]") {
    const auto root = realRoot();
    SECTION("not listed in the seed") {
        const RunestoneG1 g1(root, "Apple", false);
        CHECK(g1.record() == "RUNEC2");
        CHECK(g1.pickup() != nullptr);
    }
    SECTION("another player's item") {
        const RunestoneG1 g1(root, "Apple", true, ArchipelagoClient::kTestOwnSlot + 1);
        CHECK(g1.record() == "RUNEC2");
    }
    SECTION("no assignment yet") {
        const RunestoneG1 g1(root, "");
        CHECK(g1.record() == "RUNEC2");
    }
    SECTION("Archipelago mode off") {
        const RealG1 g1(root, nullptr);
        const auto& layout = g1.world.layout();
        CHECK(layout.itemInfos()[static_cast<usize>(layout.itemInstances()[466].info)].name ==
              "RUNEC2");
    }
}

TEST_CASE("a listed gargoyle key becomes its assigned pickup",
          "[archipelago][levelworld][gargoyle]") {
    const auto root = realRoot();
    SECTION("an ordinary item") {
        const GargoyleKeyG1 g1(root, "Apple");
        CHECK(g1.record() == "APPLE");
        const auto* pickup = g1.pickup();
        REQUIRE(pickup != nullptr);
        CHECK(pickup->name == "APPLE");
    }
    SECTION("a rune whose art lives in another realm's archive") {
        const GargoyleKeyG1 g1(root, "Rune B1");
        CHECK(g1.record() == "RUNEB1");
        REQUIRE(g1.pickup() != nullptr);
        CHECK(g1.pickup()->name == "RUNEB1");
    }
}

TEST_CASE("a Time Bomb on a gargoyle key becomes a Rotten Apple",
          "[archipelago][levelworld][gargoyle]") {
    const GargoyleKeyG1 g1(realRoot(), "Time Bomb");
    CHECK(g1.record() == "GAPPLE");
    REQUIRE(g1.pickup() != nullptr);
    CHECK(g1.pickup()->name == "GAPPLE");
}

TEST_CASE("a gargoyle key stays vanilla when it cannot be replaced",
          "[archipelago][levelworld][gargoyle]") {
    const auto root = realRoot();
    const std::string vanilla = GargoyleKeyG1(root, "", true, false).record();
    REQUIRE(vanilla != "APPLE");

    SECTION("randomization toggle off") {
        const GargoyleKeyG1 g1(root, "Apple", true, false);
        CHECK(g1.record() == vanilla);
        CHECK(g1.pickup() != nullptr);
    }
    SECTION("not listed in the seed") {
        const GargoyleKeyG1 g1(root, "Apple", false, true);
        CHECK(g1.record() == vanilla);
    }
    SECTION("another player's item") {
        const GargoyleKeyG1 g1(root, "Apple", true, true, ArchipelagoClient::kTestOwnSlot + 1);
        CHECK(g1.record() == vanilla);
    }
    SECTION("no assignment yet") {
        const GargoyleKeyG1 g1(root, "", true, true);
        CHECK(g1.record() == vanilla);
    }
}

TEST_CASE("an own item assigned to a gargoyle mini-boss is placed as a pickup of its record",
          "[archipelago][levelworld][gargoyle-boss]") {
    const GargoyleBossA1 a1(realA1Root(), "Apple");
    const auto* pickup = a1.pickup();
    REQUIRE(pickup != nullptr);
    CHECK(pickup->name == "APPLE");
    CHECK(pickup->minPlayers == 0);
    CHECK_FALSE(a1.world.gargoyleBossReleasesDeath(GargoyleBossA1::kInstance));
}

TEST_CASE("a Time Bomb assigned to a gargoyle mini-boss stands in as a rotten apple",
          "[archipelago][levelworld][gargoyle-boss]") {
    const GargoyleBossA1 a1(realA1Root(), "Time Bomb");
    const auto* pickup = a1.pickup();
    REQUIRE(pickup != nullptr);
    CHECK(pickup->name == "GAPPLE");
    CHECK_FALSE(a1.world.gargoyleBossReleasesDeath(GargoyleBossA1::kInstance));
}

TEST_CASE("Death assigned to a gargoyle mini-boss is marked and carried by a stand-in pickup",
          "[archipelago][levelworld][gargoyle-boss]") {
    const GargoyleBossA1 a1(realA1Root(), "Death");
    const auto* pickup = a1.pickup();
    REQUIRE(pickup != nullptr);
    CHECK(pickup->name == "GARGEAGL"); // never shown: the gargoyle carries it unseen
    CHECK(a1.world.gargoyleBossReleasesDeath(GargoyleBossA1::kInstance));
}

TEST_CASE("another player's item at a gargoyle mini-boss is the generic Archipelago pickup",
          "[archipelago][levelworld][gargoyle-boss]") {
    const ScopedGenericItemArtRootForTest art(GDL_TEST_ARCHIPELAGO_ART_DIR);
    const GargoyleBossA1 a1(realA1Root(), "Sword", true, true, /*player=*/2);
    const auto* pickup = a1.pickup();
    REQUIRE(pickup != nullptr);
    CHECK(pickup->name == "ARCHIPELAGO");
    CHECK_FALSE(a1.world.gargoyleBossReleasesDeath(GargoyleBossA1::kInstance));
}

TEST_CASE("a gargoyle mini-boss stays vanilla when it is gated or unassigned",
          "[archipelago][levelworld][gargoyle-boss]") {
    const auto root = realA1Root();
    CHECK(GargoyleBossA1(root, "Apple", /*listed=*/false).pickup() == nullptr);
    CHECK(GargoyleBossA1(root, "Apple", true, /*randomize=*/false).pickup() == nullptr);
    CHECK(GargoyleBossA1(root, "").pickup() == nullptr);
    CHECK_FALSE(GargoyleBossA1(root, "Death", true, false)
                    .world.gargoyleBossReleasesDeath(GargoyleBossA1::kInstance));
}
