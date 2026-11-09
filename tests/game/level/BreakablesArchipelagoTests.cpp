#include <string_view>

#include <catch2/catch_test_macros.hpp>

#include "../../engine/world/SampleLevel.h"
#include "FakeRenderDevice.h"
#include "game/level/Breakables.h"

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
} // namespace
