#include <string>

#include <catch2/catch_test_macros.hpp>

#include "engine/archipelago/ArchipelagoClient.h"

#include "../../engine/world/SampleLevel.h"
#include "FakeRenderDevice.h"
#include "game/level/LevelFixtures.h"
#include "game/level/LevelWorld.h"

namespace {
using namespace gdl;
using namespace gdl::game;
using gdl::archipelago::ArchipelagoClient;

// "Town - Fields - Barrel 1" is production location id 29 with localGameInstanceId 14, so the
// resolver calls convert(14, item) and Breakables::applyArchipelagoItem(14, ...). The synthetic
// level therefore places a holding barrel at ItemInstance index 14.
constexpr s32 kBarrelInstance = 14;
constexpr s32 kBarrelLocation = 29;
constexpr s32 kVanillaContents = 1; // params[0] points at the KEY record (itemInfo index 1)

/**
 * A level of fourteen filler powerups and then a holding barrel, so the barrel has ItemInstance
 * index 14 (production location 29). Its params[0] (vanilla contents) points at the KEY record,
 * params[4] (count) is zero.
 */
std::filesystem::path barrelLevel(std::string_view name) {
    const auto directory = test::sampleLevel(name);
    std::string instances;
    for (s32 i = 0; i < kBarrelInstance; ++i) {
        instances += R"({"info":1,"position":[500,0,0],"params":[0,0,0,0,0,0,0,0,0,0,0,0]},)";
    }
    instances += R"({"info":0,"position":[0,0,0],"params":[1,0,0,0,0,0,0,0,0,0,0,0]})";
    writeTextFile(directory / "world.json",
                  R"({"objects":[{"name":"WALL","position":[0,0,0]}],
          "itemInfos":[
            {"type":2,"subtype":43,"name":"BARREL","radius":1,"height":2,"activeType":22},
            {"type":1,"subtype":2,"name":"KEY","radius":1,"value":1}],
          "itemInstances":[)" +
                      instances + "]}");
    return directory;
}

/** A bound LevelFixtures over the barrel level, filed under `levelDirectory`. */
struct Fixture {
    ArchipelagoClient client;
    test::FakeRenderDevice device;
    LevelWorld world;
    ItemArchive weapons;
    EffectTrees effects;
    LevelSoundscape audio;
    LevelFixtures fixtures;

    Fixture(std::string_view name, std::string_view levelDirectory, bool modeOn, bool toggleOn,
            bool locationListed, const char* item) {
        client.markActive();
        client.setArchipelagoModeSelected(modeOn);
        client.setOwnSlotForTest(1);
        if (toggleOn) {
            ArchipelagoClient::ingestSlotOptionForTest(ArchipelagoClient::kBarrelRandomizationKey,
                                                       "true");
        }
        ArchipelagoClient::ingestValidLocationsForTest(locationListed ? "[29]" : "[1]");
        if (item != nullptr) {
            client.cacheAssignmentForTest(kBarrelLocation, item);
        }
        const LevelRef ref{"TEST", 0, "G1", "", std::string{levelDirectory}, "", "", 0};
        // The world loads from <root>/<ref.directory>, so file the level there.
        const auto directory = barrelLevel(std::string{name} + "/" + std::string{levelDirectory});
        REQUIRE(world.load(device, directory.parent_path().parent_path(), ref));
        fixtures.bind({device, world, weapons, effects, audio, 1});
    }

    /** The holding barrel standing at ItemInstance index 14's contents, or a sentinel. */
    s32 barrelContents() const {
        const Breakables& barrels = fixtures.barrels();
        for (usize k = 0; k < barrels.size(); ++k) {
            if (barrels.barrel(k).instance == kBarrelInstance) {
                return barrels.barrel(k).contents;
            }
        }
        return -9999;
    }
};
} // namespace

TEST_CASE("barrel randomization puts the assigned item in the barrel",
          "[archipelago][barrel][fixtures][assets]") {
    const Fixture f("ap-barrel-apple", "LEVELS/LEVELG1", true, true, true, "Apple");
    const s32 apple = f.world.archipelagoRecord("APPLE");
    REQUIRE(apple >= 0);
    REQUIRE(apple != kVanillaContents); // otherwise the swap would not be observable
    CHECK(f.barrelContents() == apple);
}

TEST_CASE("barrel randomization off leaves the barrel vanilla",
          "[archipelago][barrel][fixtures][assets]") {
    const Fixture f("ap-barrel-toggle-off", "LEVELS/LEVELG1", true, false, true, "Apple");
    CHECK(f.barrelContents() == kVanillaContents);
}

TEST_CASE("a barrel whose location is not in the seed stays vanilla",
          "[archipelago][barrel][fixtures][assets]") {
    const Fixture f("ap-barrel-not-listed", "LEVELS/LEVELG1", true, true, false, "Apple");
    CHECK(f.barrelContents() == kVanillaContents);
}

TEST_CASE("binding without Archipelago mode leaves the barrel vanilla",
          "[archipelago][barrel][fixtures][assets]") {
    const Fixture f("ap-barrel-mode-off", "LEVELS/LEVELG1", false, true, true, "Apple");
    CHECK(f.barrelContents() == kVanillaContents);
}
