#include <optional>
#include <string_view>

#include <catch2/catch_test_macros.hpp>

#include "../../engine/world/SampleLevel.h"
#include "FakeRenderDevice.h"
#include "game/level/Breakables.h"
#include "game/level/BreakablesCheckpoint.h"

namespace {
using namespace gdl;
using namespace gdl::game;

struct Fixture {
    test::FakeRenderDevice device;
    WorldLayout layout;
    ItemArchive items;
    Breakables barrels;

    explicit Fixture(std::string_view name) {
        const auto directory = test::sampleLevel(name);
        writeTextFile(directory / "world.json", R"({
          "objects":[{"name":"WALL","position":[0,0,0],"flags":4100}],
          "itemInfos":[
            {"type":10,"subtype":43,"name":"BARREL","radius":1,"height":3,"armor":1,"hitPoints":5},
            {"type":2,"subtype":43,"name":"BARREL","radius":1,"height":3,"armor":1,"hitPoints":5},
            {"type":10,"subtype":44,"name":"BARREL","radius":1,"height":3,"armor":1,"hitPoints":5},
            {"type":10,"subtype":45,"name":"BARREL","radius":1,"height":3,"armor":1,"hitPoints":5},
            {"type":10,"subtype":43,"name":"BARREL","radius":1,"height":3,"armor":-1,"hitPoints":5},
            {"type":-1,"choices":[8,7]},
            {"type":1,"subtype":2,"name":"KEY","value":1},
            {"type":1,"subtype":1,"name":"GOLD","value":200},
            {"type":-1,"choices":[6,7]}],
          "itemInstances":[
            {"info":0,"position":[0,0,0]},
            {"info":1,"position":[20,0,0],"params":[5,0,0,0,3,0,0,0,0,0,0,0]},
            {"info":2,"position":[40,0,0]},
            {"info":3,"position":[60,0,0]},
            {"info":4,"position":[80,0,0]},
            {"info":1,"position":[100,0,0],"minPlayers":2,
             "params":[5,0,0,0,2,0,0,0,0,0,0,0]}]})");
        writeTextFile(directory / "animations.json", R"({"trees":[
          {"name":"BARREL","nodes":[{"name":"ROOT","object":"WALL","parent":-1,"position":[0,0,0]}],
           "sequences":[{"name":"WHOLE","frames":2,"rate":30},
             {"name":"ACTIVE","frames":45,"rate":30,
              "tracks":[{"node":0,"flags":2,"frames":[0,44],"values":[0,1.3]}]},
             {"name":"DONE","frames":0}]}]})");
        REQUIRE(layout.load(directory));
        REQUIRE(items.load(directory));
        REQUIRE(barrels.bind(device, layout, AssetScope(items), nullptr));
        barrels.setPlayerCount(2);
        REQUIRE(barrels.size() == 6);
    }
};

// Roster index of the barrel whose layout ItemInstance index is `instance`.
usize indexOfInstance(const Breakables& barrels, s32 instance) {
    for (usize index = 0; index < barrels.size(); ++index) {
        if (barrels.barrel(index).instance == instance) {
            return index;
        }
    }
    FAIL("no barrel with the requested instance");
    return barrels.size();
}

TEST_CASE("applyArchipelagoItem swaps a standing holding barrel's contents",
          "[barrel][breakables]") {
    Fixture f("barrel-ap-swap");
    const usize i = indexOfInstance(f.barrels, 1); // the Holding barrel
    REQUIRE(f.barrels.barrel(i).kind == BreakableStrike::Kind::Holding);
    const s32 newRecord = 7; // GOLD in the sample level (info index 7), differs from bound 5
    CHECK(f.barrels.applyArchipelagoItem(1, newRecord, 0));
    CHECK(f.barrels.barrel(i).contents == newRecord);
    CHECK(f.barrels.barrel(i).count == 0);
}

TEST_CASE("applyArchipelagoItem ignores a non-matching instance", "[barrel][breakables]") {
    Fixture f("barrel-ap-nomatch");
    CHECK_FALSE(f.barrels.applyArchipelagoItem(999999, 7, 0)); // no such instance
}

TEST_CASE("applyArchipelagoItem ignores a plain (non-holding) barrel", "[barrel][breakables]") {
    Fixture f("barrel-ap-plain");
    const usize i = indexOfInstance(f.barrels, 0); // instance 0 = plain breakable
    REQUIRE(f.barrels.barrel(i).kind == BreakableStrike::Kind::Plain);
    CHECK_FALSE(f.barrels.applyArchipelagoItem(0, 7, 0)); // plain barrel is not replaced
}

TEST_CASE("a swapped barrel reports as swapped and the others do not", "[barrel][breakables]") {
    Fixture f("barrel-ap-swapped");
    CHECK_FALSE(f.barrels.swapped(1));
    REQUIRE(f.barrels.applyArchipelagoItem(1, 7, 0));
    CHECK(f.barrels.swapped(1));
    CHECK_FALSE(f.barrels.swapped(5));                    // a holding barrel left vanilla
    CHECK_FALSE(f.barrels.applyArchipelagoItem(0, 7, 0)); // a plain barrel is refused
    CHECK_FALSE(f.barrels.swapped(0));
}

TEST_CASE("potion magic changing a swapped barrel's contents ends its swapped state",
          "[barrel][breakables]") {
    Fixture f("barrel-ap-perk");
    REQUIRE(f.barrels.applyArchipelagoItem(1, 7, 0));
    REQUIRE(f.barrels.swapped(1));
    f.barrels.changeContents(indexOfInstance(f.barrels, 5), 6); // another barrel: no effect
    CHECK(f.barrels.swapped(1));
    f.barrels.changeContents(indexOfInstance(f.barrels, 1), 6);
    CHECK(f.barrels.barrel(indexOfInstance(f.barrels, 1)).contents == 6);
    CHECK_FALSE(f.barrels.swapped(1));
}

TEST_CASE("a holding barrel remembers the pickup it dropped", "[barrel][breakables]") {
    Fixture f("barrel-ap-released");
    const usize holding = indexOfInstance(f.barrels, 1);
    CHECK(f.barrels.barrel(holding).released == -1);
    CHECK_FALSE(f.barrels.instanceReleasing(4).has_value());
    f.barrels.noteReleased(holding, 4);
    CHECK(f.barrels.barrel(holding).released == 4);
    CHECK(f.barrels.instanceReleasing(4) == std::optional<s32>{1});
    CHECK_FALSE(f.barrels.instanceReleasing(5).has_value());
}

TEST_CASE("only an item-holding barrel remembers a drop", "[barrel][breakables]") {
    Fixture f("barrel-ap-released-plain");
    const usize plain = indexOfInstance(f.barrels, 0);
    f.barrels.noteReleased(plain, 4);
    f.barrels.noteReleased(f.barrels.size(), 4); // out of range: ignored
    CHECK(f.barrels.barrel(plain).released == -1);
    CHECK_FALSE(f.barrels.instanceReleasing(4).has_value());
}

TEST_CASE("a barrel's released pickup survives a checkpoint round trip",
          "[barrel][breakables][checkpoint]") {
    Fixture f("barrel-ap-checkpoint");
    BreakablesCheckpoint owner{f.barrels};
    const usize holding = indexOfInstance(f.barrels, 1);
    const auto before = owner.checkpoint();
    REQUIRE(before);
    f.barrels.noteReleased(holding, 4);
    const auto released = owner.checkpoint();
    REQUIRE(released);
    CHECK(released->barrels[holding].released == 4);
    CHECK_FALSE(*released == *before);
    REQUIRE(owner.restore(*before));
    CHECK_FALSE(f.barrels.instanceReleasing(4).has_value());
    REQUIRE(owner.restore(*released));
    CHECK(f.barrels.instanceReleasing(4) == std::optional<s32>{1});
}
} // namespace
