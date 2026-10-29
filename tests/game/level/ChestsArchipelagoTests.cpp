#include <array>
#include <catch2/catch_test_macros.hpp>
#include "../../engine/world/SampleLevel.h"
#include "FakeRenderDevice.h"
#include "game/world/Chests.h"
#include "game/world/LevelWorld.h"
namespace {
using namespace gdl;
using namespace gdl::game;

// Record indices of the synthetic item table.
constexpr s32 kChestRecord = 0;
constexpr s32 kChestExpRecord = 1;
constexpr s32 kGoldRecord = 2;
constexpr s32 kSilverRecord = 3;
constexpr s32 kTimebomb = 4;
constexpr s32 kApple = 5;
constexpr s32 kScroll = 6;
constexpr s32 kRune = 7;
constexpr s32 kDeath = 8;
// Instance ids of the chests (instance 0 is a plain key). Chest n sits at roster index n - 1.
constexpr s32 kNormal = 1;
constexpr s32 kGold = 2;
constexpr s32 kSilver = 3;
constexpr s32 kTrapped = 4;

/** A layout of one key and four chests (normal, gold, silver, trapped) plus the container
 * and item records the Archipelago table appends. */
struct Fixture {
    test::FakeRenderDevice device;
    WorldLayout layout;
    ItemArchive items;
    Chests chests;
    explicit Fixture(std::string_view name) {
        const auto directory = test::sampleLevel(name);
        writeTextFile(directory / "world.json", R"({
          "objects":[{"name":"WALL","position":[0,0,0]}],
          "itemInfos":[
            {"type":2,"subtype":46,"name":"CHEST","radius":1,"height":2,"activeType":22},
            {"type":2,"subtype":44,"name":"CHESTEXP","radius":1,"height":2,"activeType":22},
            {"type":2,"subtype":47,"name":"CHEST","radius":1,"height":2,"activeType":22},
            {"type":2,"subtype":48,"name":"CHEST","radius":3,"height":4,"activeType":22},
            {"type":1,"subtype":44,"name":"TIMEBOMB","radius":1,"value":0},
            {"type":1,"subtype":3,"name":"APPLE","radius":1,"value":10},
            {"type":1,"subtype":14,"name":"SCROLL","radius":1,"value":0},
            {"type":1,"subtype":10,"name":"RUNE","radius":1,"value":5},
            {"type":4,"subtype":0,"name":"DEATH","radius":1,"value":0},
            {"type":1,"subtype":2,"name":"KEY","radius":1,"value":1}],
          "itemInstances":[
            {"info":9,"position":[500,0,0],"params":[0,0,0,0,0,0,0,0,0,0,0,0]},
            {"info":0,"position":[0,0,0],"params":[9,0,0,0,0,0,0,0,0,0,0,0]},
            {"info":2,"position":[20,0,0],"params":[7,0,0,0,3,0,0,0,0,0,0,0]},
            {"info":3,"position":[40,0,0],"params":[9,0,0,0,0,0,0,0,0,0,0,0]},
            {"info":1,"position":[60,0,0],"params":[4,0,0,0,0,0,0,0,0,0,0,0]}]})");
        writeTextFile(directory / "animations.json", R"({"trees":[
          {"name":"CHEST","nodes":[
             {"name":"ROOT","object":"WALL","parent":-1,"position":[0,0,0]},
             {"name":"NULL1","parent":0,"position":[0,0,0]}],
           "sequences":[{"name":"OFF","frames":2,"frameRate":30},
             {"name":"ACTIVE","frames":8,"frameRate":30,
              "tracks":[{"node":1,"flags":32,"frames":[0,7],"values":[0,2]}]},
             {"name":"OPEN","frames":0}]},
          {"name":"CHESTEXP","nodes":[
             {"name":"ROOT","object":"WALL","parent":-1,"position":[0,0,0]},
             {"name":"NULL1","parent":0,"position":[0,0,0]}],
           "sequences":[{"name":"OFF","frames":2,"frameRate":30},
             {"name":"ACTIVE","frames":8,"frameRate":30,
              "tracks":[{"node":1,"flags":32,"frames":[0,7],"values":[0,2]}]},
             {"name":"OPEN","frames":0}]},
          {"name":"KEY","nodes":[{"name":"ROOT","object":"WALL","parent":-1,"position":[0,0,0]}],
           "sequences":[{"name":"OFF","frames":8,"frameRate":30}]}]})");
        REQUIRE(layout.load(directory));
        REQUIRE(items.load(directory));
        REQUIRE(chests.bind(device, layout, AssetScope(items), nullptr));
        REQUIRE(chests.size() == 4);
    }
    bool apply(s32 instance, s32 record, s32 container) {
        return chests.applyArchipelagoItem(device, layout, AssetScope(items), nullptr, instance,
                                           record, container);
    }
    const Chests::Chest& at(s32 instance) const {
        return chests.chest(static_cast<usize>(instance - 1));
    }
    /** Opens the chest of `instance` with a key and runs its lid up. */
    std::vector<ChestEvent> open(Vec3 where) {
        const std::array near{ChestVisitor{where, 1, 1}};
        auto events = chests.update(0, near);
        const std::array away{ChestVisitor{Vec3{900, 0, 0}, 1, 1}};
        for (const auto& later : chests.update(1.0f, away)) {
            events.push_back(later);
        }
        return events;
    }
    void checkInvariant() const {
        for (usize i = 0; i < chests.size(); ++i) {
            const auto& chest = chests.chest(i);
            const auto& infos = layout.itemInfos();
            CHECK(chest.subtype == infos[static_cast<usize>(chest.info)].subtype);
        }
    }
};
} // namespace
TEST_CASE("archipelago item on an empty roster finds nothing", "[archipelago][chests]") {
    test::FakeRenderDevice device;
    WorldLayout layout;
    ItemArchive items;
    Chests chests;
    CHECK_FALSE(chests.applyArchipelagoItem(device, layout, AssetScope(items), nullptr, 999, 0, 0));
    CHECK(chests.size() == 0);
}
TEST_CASE("archipelago item makes a normal chest hold the item", "[archipelago][chests]") {
    Fixture fixture("chests-ap-normal");
    REQUIRE(fixture.apply(kNormal, kApple, kChestRecord));
    const auto& chest = fixture.at(kNormal);
    CHECK(chest.contents == kApple);
    CHECK(chest.subtype == Chests::kChest);
    CHECK(chest.info == kChestRecord);
    CHECK(chest.count == 0);
    CHECK(chest.previewContents == -1);
    CHECK_FALSE(chest.revealed);
    fixture.checkInvariant();
}
TEST_CASE("archipelago timebomb makes a trapped chest", "[archipelago][chests]") {
    Fixture fixture("chests-ap-trap");
    REQUIRE(fixture.apply(kNormal, kTimebomb, kChestExpRecord));
    CHECK(fixture.at(kNormal).subtype == Chests::kTrappedChest);
    CHECK(fixture.at(kNormal).info == kChestExpRecord);
    CHECK(fixture.at(kNormal).contents == kTimebomb);
    fixture.checkInvariant();
}
TEST_CASE("archipelago item turns a gold chest into one that gives the item",
          "[archipelago][chests]") {
    Fixture fixture("chests-ap-gold");
    REQUIRE(fixture.apply(kGold, kApple, kChestRecord));
    CHECK(fixture.at(kGold).subtype == Chests::kChest);
    fixture.checkInvariant();
    const auto events = fixture.open(Vec3{20, 0, 0});
    bool unlocked = false;
    bool opened = false;
    for (const auto& event : events) {
        CHECK(event.kind != ChestEvent::Kind::Collected);
        if (event.kind == ChestEvent::Kind::Unlocked) {
            unlocked = true;
            CHECK(event.contents == kApple);
        }
        if (event.kind == ChestEvent::Kind::Opened) {
            opened = true;
            CHECK(event.contents == kApple);
            CHECK_FALSE(event.explodes);
        }
    }
    CHECK(unlocked);
    CHECK(opened);
}
TEST_CASE("archipelago item recomputes a silver chest's box", "[archipelago][chests]") {
    Fixture fixture("chests-ap-silver");
    const Obstacle before = fixture.at(kSilver).box;
    REQUIRE(fixture.apply(kSilver, kApple, kChestRecord));
    const Obstacle& after = fixture.at(kSilver).box;
    CHECK(fixture.at(kSilver).subtype == Chests::kChest);
    CHECK(after != before);
    CHECK(after.halfAcross == fixture.at(kNormal).box.halfAcross);
    CHECK(after.height == fixture.at(kNormal).box.height);
    fixture.checkInvariant();
}
TEST_CASE("archipelago item defuses a trapped chest", "[archipelago][chests]") {
    Fixture fixture("chests-ap-defuse");
    REQUIRE(fixture.apply(kTrapped, kApple, kChestRecord));
    CHECK(fixture.at(kTrapped).subtype == Chests::kChest);
    fixture.checkInvariant();
    bool opened = false;
    for (const auto& event : fixture.open(Vec3{60, 0, 0})) {
        if (event.kind == ChestEvent::Kind::Opened) {
            opened = true;
            CHECK_FALSE(event.explodes);
            CHECK(event.contents == kApple);
        }
    }
    CHECK(opened);
}
TEST_CASE("archipelago item sets the count by what the chest holds", "[archipelago][chests]") {
    Fixture fixture("chests-ap-count");
    REQUIRE(fixture.at(kGold).count == 3);
    REQUIRE(fixture.apply(kGold, kRune, kChestRecord));
    CHECK(fixture.at(kGold).count == 0);
    REQUIRE(fixture.apply(kNormal, kScroll, kChestRecord));
    CHECK(fixture.at(kNormal).count == 1);
    REQUIRE(fixture.apply(kSilver, kDeath, kChestRecord));
    CHECK(fixture.at(kSilver).count == 0);
    fixture.checkInvariant();
}
TEST_CASE("archipelago item changes only the chest with that instance id",
          "[archipelago][chests]") {
    Fixture fixture("chests-ap-only");
    const auto goldBefore = fixture.at(kGold);
    REQUIRE(fixture.apply(kNormal, kApple, kChestRecord));
    CHECK(fixture.at(kGold) == goldBefore);
}
TEST_CASE("archipelago item with nothing to change reports false", "[archipelago][chests]") {
    Fixture fixture("chests-ap-refuse");
    const auto before = fixture.at(kNormal);
    CHECK_FALSE(fixture.apply(0, kApple, kChestRecord)); // a real instance, not a chest
    CHECK_FALSE(fixture.apply(999, kApple, kChestRecord));
    CHECK_FALSE(fixture.apply(kNormal, -1, kChestRecord));
    CHECK_FALSE(fixture.apply(kNormal, 999, kChestRecord));
    CHECK_FALSE(fixture.apply(kNormal, kApple, -1));
    CHECK_FALSE(fixture.apply(kNormal, kApple, 999));
    CHECK_FALSE(fixture.apply(kNormal, kApple, kApple)); // not a container
    CHECK_FALSE(fixture.apply(kNormal, kApple, kGoldRecord)); // not a chest kind
    CHECK(fixture.at(kNormal) == before);
}
TEST_CASE("archipelago item skips an opened chest", "[archipelago][chests]") {
    Fixture fixture("chests-ap-opened");
    const std::array party{ChestVisitor{Vec3{0}, 1, 1}};
    (void)fixture.chests.update(0, party);
    REQUIRE(fixture.at(kNormal).state != Chests::kShut);
    const auto before = fixture.at(kNormal);
    CHECK_FALSE(fixture.apply(kNormal, kApple, kChestRecord));
    CHECK(fixture.at(kNormal) == before);
}
