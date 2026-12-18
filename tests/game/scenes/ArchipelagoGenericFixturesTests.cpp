#include <filesystem>
#include <string>
#include <string_view>

#include <catch2/catch_test_macros.hpp>

#include "engine/archipelago/ArchipelagoClient.h"
#include "engine/archipelago/ProgressionItems.h"

#include "../../engine/world/SampleLevel.h"
#include "FakeRenderDevice.h"
#include "game/level/ArchipelagoGenericItem.h"
#include "game/level/LevelFixtures.h"
#include "game/level/LevelWorld.h"

namespace {
using namespace gdl;
using namespace gdl::game;
using gdl::archipelago::ArchipelagoClient;

constexpr s32 kChestInstance = 30; // "Town - Fields - Chest 1" (location 1)
constexpr s32 kChestSubtype = 46;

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

std::string firstOf(std::string_view category) {
    for (const auto& item : archipelago::progressionItems()) {
        if (item.category == category) {
            return item.name;
        }
    }
    FAIL("no progression item in category " << category);
    return {};
}

/** A bound LevelFixtures over the chest level; location 1 holds @p item owned by @p player. */
struct Fixture {
    ArchipelagoClient client;
    test::FakeRenderDevice device;
    LevelWorld world;
    ItemArchive weapons;
    EffectTrees effects;
    LevelSoundscape audio;
    LevelFixtures fixtures;

    Fixture(std::string_view name, std::string_view levelDirectory, std::string_view item,
            int player) {
        client.markActive();
        client.setArchipelagoModeSelected(true);
        client.setOwnSlotForTest(1);
        ArchipelagoClient::ingestSlotOptionForTest("chest_randomization", "1");
        ArchipelagoClient::ingestValidLocationsForTest("[1]");
        client.cacheAssignmentForTest(1, std::string(item), player);
        const LevelRef ref{"TEST", 0, "G1", "", std::string{levelDirectory}, "", "", 0};
        const auto directory = chestLevel(std::string{name} + "/" + std::string{levelDirectory});
        REQUIRE(world.load(device, directory.parent_path().parent_path(), ref));
        fixtures.bind({device, world, weapons, effects, audio, 1});
        REQUIRE(fixtures.chests().size() == 1);
    }
    const Chests::Chest& chest() const { return fixtures.chests().chest(0); }
};

TEST_CASE("another player's item turns the chest into the generic model",
          "[archipelago][fixtures][generic-item]") {
    const ScopedGenericItemArtRootForTest art(GDL_TEST_ARCHIPELAGO_ART_DIR);
    const Fixture f("ap-generic-foreign", "LEVELS/LEVELG1", "Key", 2);
    REQUIRE(f.world.archipelagoRecord("ARCHIPELAGO") >= 0);
    CHECK(f.chest().instance == kChestInstance);
    CHECK(f.chest().contents == f.world.archipelagoRecord("ARCHIPELAGO"));
    CHECK(f.chest().info == f.world.archipelagoRecord("CHEST"));
    CHECK(f.chest().subtype == kChestSubtype);
}

TEST_CASE("an own shard, realm unlock or level unlock turns the chest into the generic model",
          "[archipelago][fixtures][generic-item]") {
    const ScopedGenericItemArtRootForTest art(GDL_TEST_ARCHIPELAGO_ART_DIR);
    for (const char* category : {"Mirror Shard", "Realm Unlock", "Level Unlock"}) {
        CAPTURE(category);
        const Fixture f("ap-generic-own", "LEVELS/LEVELG1", firstOf(category), 1);
        CHECK(f.chest().contents == f.world.archipelagoRecord("ARCHIPELAGO"));
        CHECK(f.chest().contents != f.world.archipelagoRecord("APPLE"));
    }
}

TEST_CASE("an own item with an in-game equivalent still converts as before",
          "[archipelago][fixtures][generic-item]") {
    const ScopedGenericItemArtRootForTest art(GDL_TEST_ARCHIPELAGO_ART_DIR);
    const Fixture f("ap-generic-apple", "LEVELS/LEVELG1", "Apple", 1);
    CHECK(f.chest().contents == f.world.archipelagoRecord("APPLE"));
}

TEST_CASE("missing generic art leaves the chest vanilla", "[archipelago][fixtures][generic-item]") {
    const ScopedGenericItemArtRootForTest art(test::scratchDirectory("ap-generic-no-art"));
    const Fixture f("ap-generic-missing", "LEVELS/LEVELG1", "Key", 2);
    CHECK_FALSE(f.world.archipelagoArtReachable("ARCHIPELAGO"));
    CHECK(f.chest().info == 0);
    CHECK(f.chest().contents == 1);
}

TEST_CASE("another level's chest is left alone", "[archipelago][fixtures][generic-item]") {
    const ScopedGenericItemArtRootForTest art(GDL_TEST_ARCHIPELAGO_ART_DIR);
    const Fixture f("ap-generic-other", "LEVELS/LEVELG2", "Key", 2);
    CHECK(f.chest().info == 0);
    CHECK(f.chest().contents == 1);
}

} // namespace
