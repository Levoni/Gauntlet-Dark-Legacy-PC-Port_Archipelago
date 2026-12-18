#include <string>

#include <catch2/catch_test_macros.hpp>

#include "engine/archipelago/ArchipelagoClient.h"

#include "../../engine/world/SampleLevel.h"
#include "FakeRenderDevice.h"
#include "game/level/ArchipelagoItemArt.h"
#include "game/level/LevelFixtures.h"
#include "game/level/LevelWorld.h"

namespace {
using namespace gdl;
using namespace gdl::game;
using gdl::archipelago::ArchipelagoClient;

constexpr s32 kChestInstance = 30; // "Town - Fields - Chest 1" (location 1) of the production table
constexpr s32 kChestSubtype = 46;
constexpr s32 kTrappedSubtype = 44;

/** A level of thirty keys and then a chest, so the chest has instance id 30. */
std::filesystem::path chestLevel(std::string_view name) {
    const auto directory = test::sampleLevel(name);
    std::string instances;
    for (s32 i = 0; i < kChestInstance; ++i) {
        instances += R"({"info":1,"position":[500,0,0],"params":[0,0,0,0,0,0,0,0,0,0,0,0]},)";
    }
    instances += R"({"info":0,"position":[0,0,0],"params":[1,0,0,0,0,0,0,0,0,0,0,0]})";
    writeTextFile(directory / "world.json",
                  R"({"objects":[{"name":"WALL","position":[0,0,0]}],
          "itemInfos":[
            {"type":2,"subtype":46,"name":"CHEST","radius":1,"height":2,"activeType":22},
            {"type":1,"subtype":2,"name":"KEY","radius":1,"value":1}],
          "itemInstances":[)" +
                      instances + "]}");
    return directory;
}

/** A bound LevelFixtures over the chest level, filed under `levelDirectory`. */
struct Fixture {
    ArchipelagoClient client;
    test::FakeRenderDevice device;
    LevelWorld world;
    ItemArchive weapons;
    EffectTrees effects;
    LevelSoundscape audio;
    LevelFixtures fixtures;

    Fixture(std::string_view name, std::string_view levelDirectory, bool modeOn,
            const char* item, const char* lateItem = nullptr) {
        client.markActive();
        client.setArchipelagoModeSelected(modeOn);
        client.setOwnSlotForTest(1);
        // Chests are now opt-in: enable chest randomization and list chest location 1 as valid.
        // Harmless for the mode-off and other-level cases (they stay vanilla for other reasons).
        ArchipelagoClient::ingestSlotOptionForTest("chest_randomization", "1");
        ArchipelagoClient::ingestValidLocationsForTest("[1]");
        if (item != nullptr) {
            client.cacheAssignmentForTest(1, item);
        }
        const LevelRef ref{"TEST", 0, "G1", "", std::string{levelDirectory}, "", "", 0};
        // The world loads from <root>/<ref.directory>, so file the level there.
        const auto directory = chestLevel(std::string{name} + "/" + std::string{levelDirectory});
        REQUIRE(world.load(device, directory.parent_path().parent_path(), ref));
        if (lateItem != nullptr) {
            client.cacheAssignmentForTest(1, lateItem); // a scout reply after the load
        }
        fixtures.bind({device, world, weapons, effects, audio, 1});
        REQUIRE(fixtures.chests().size() == 1);
    }
    const Chests::Chest& chest() const { return fixtures.chests().chest(0); }
};
} // namespace

TEST_CASE("binding an Archipelago level turns the assigned chest into the item",
          "[archipelago][fixtures]") {
    const Fixture f("ap-fixtures-apple", "LEVELS/LEVELG1", true, "Apple");
    REQUIRE(f.world.archipelagoRecord("APPLE") >= 0);
    CHECK(f.chest().instance == kChestInstance);
    CHECK(f.chest().contents == f.world.archipelagoRecord("APPLE"));
    CHECK(f.chest().subtype == kChestSubtype);
    CHECK(f.chest().info == f.world.archipelagoRecord("CHEST"));
}

TEST_CASE("a Time Bomb is put in the trapped chest", "[archipelago][fixtures]") {
    const Fixture f("ap-fixtures-bomb", "LEVELS/LEVELG1", true, "Time Bomb");
    CHECK(f.chest().contents == f.world.archipelagoRecord("TIMEBOMB"));
    CHECK(f.chest().subtype == kTrappedSubtype);
    CHECK(f.chest().info == f.world.archipelagoRecord("CHESTEXP"));
}

TEST_CASE("binding without Archipelago mode leaves the chest alone", "[archipelago][fixtures]") {
    const Fixture f("ap-fixtures-off", "LEVELS/LEVELG1", false, "Apple");
    CHECK(f.chest().info == 0);
    CHECK(f.chest().contents == 1);
    CHECK(f.chest().subtype == kChestSubtype);
}

TEST_CASE("binding another level leaves the chest alone", "[archipelago][fixtures]") {
    const Fixture f("ap-fixtures-other", "LEVELS/LEVELG2", true, "Apple");
    CHECK(f.world.archipelagoRecord("APPLE") >= 0);
    CHECK(f.chest().info == 0);
    CHECK(f.chest().contents == 1);
}

TEST_CASE("a rune whose art archive is missing leaves the chest vanilla",
          "[archipelago][fixtures]") {
    // The sample root has no ITEMS/LEVELB, so RUNEB1's archive cannot load.
    const Fixture f("ap-fixtures-no-art", "LEVELS/LEVELG1", true, "Rune B1");
    CHECK_FALSE(f.world.archipelagoArtReachable("RUNEB1"));
    CHECK(f.world.archipelagoArt().empty());
    CHECK(f.chest().info == 0);
    CHECK(f.chest().contents == 1);
}

TEST_CASE("an art table pointed at a nonexistent archive leaves the chest vanilla",
          "[archipelago][fixtures]") {
    const ScopedArchipelagoArtArchiveForTest art("RUNEB1", "ITEMS/NOPE");
    const Fixture f("ap-fixtures-bad-art", "LEVELS/LEVELG1", true, "Rune B1");
    CHECK_FALSE(f.world.archipelagoArtReachable("RUNEB1"));
    CHECK(f.chest().info == 0);
    CHECK(f.chest().contents == 1);
}

TEST_CASE("a rune assigned after the level loaded keeps its chest vanilla",
          "[archipelago][fixtures]") {
    const Fixture f("ap-fixtures-late-rune", "LEVELS/LEVELG1", true, nullptr, "Rune B1");
    CHECK_FALSE(f.world.archipelagoArtReachable("RUNEB1"));
    CHECK(f.chest().info == 0);
    CHECK(f.chest().contents == 1);
}

TEST_CASE("an item needing no extra art converts even when assigned after the load",
          "[archipelago][fixtures]") {
    const Fixture f("ap-fixtures-late-apple", "LEVELS/LEVELG1", true, nullptr, "Apple");
    CHECK(f.world.archipelagoArtReachable("APPLE"));
    CHECK(f.chest().contents == f.world.archipelagoRecord("APPLE"));
}
