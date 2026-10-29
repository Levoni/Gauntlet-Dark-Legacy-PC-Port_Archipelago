#include <array>
#include <catch2/catch_test_macros.hpp>
#include "../../engine/world/SampleLevel.h"
#include "FakeRenderDevice.h"
#include "game/world/Chests.h"
#include "game/world/LevelWorld.h"
namespace {
using namespace gdl;
using namespace gdl::game;
/** Layout whose instance 0 is a plain key, so the chests sit at instances 1 and 2 and
 * an instance id never coincides with its roster index. */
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
            {"type":2,"subtype":46,"name":"CHEST","radius":1,"height":2,"activeType":16},
            {"type":2,"subtype":47,"name":"CHEST","radius":1,"height":2,"activeType":16},
            {"type":2,"subtype":44,"name":"CHEST","radius":1,"height":2,"activeType":16},
            {"type":-1,"choices":[4,5]},
            {"type":1,"subtype":2,"name":"KEY","radius":1,"value":1},
            {"type":1,"subtype":1,"name":"KEY","radius":1,"value":200}],
          "itemInstances":[
            {"info":4,"position":[500,0,0],"params":[0,0,0,0,0,0,0,0,0,0,0,0]},
            {"info":0,"position":[0,0,0],"params":[4,0,0,0,1,0,0,0,0,0,0,0]},
            {"info":1,"position":[20,0,0],"params":[5,0,0,0,1,0,0,0,0,0,0,0]}]})");
        writeTextFile(directory / "animations.json", R"({"trees":[
          {"name":"CHEST","nodes":[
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
        REQUIRE(chests.size() == 2);
        REQUIRE(chests.chest(0).instance == 1);
        REQUIRE(chests.chest(1).instance == 2);
    }
    bool override(s32 instance, s32 record) {
        return chests.overrideContentsByInstance(device, layout, AssetScope(items), nullptr,
                                                 instance, record, "KEY");
    }
};
} // namespace
TEST_CASE("override by instance on an empty roster finds nothing", "[archipelago][chests]") {
    test::FakeRenderDevice device;
    WorldLayout layout;
    ItemArchive items;
    Chests chests;
    CHECK_FALSE(
        chests.overrideContentsByInstance(device, layout, AssetScope(items), nullptr, 999, 0, "X"));
    CHECK(chests.size() == 0);
}
TEST_CASE("override by instance changes only the chest with that instance id",
          "[archipelago][chests]") {
    Fixture fixture("chests-archipelago-present");
    const s32 firstBefore = fixture.chests.chest(0).contents;
    const s32 secondBefore = fixture.chests.chest(1).contents;
    const s32 record = secondBefore == 4 ? 5 : 4;
    REQUIRE(fixture.override(2, record));
    CHECK(fixture.chests.chest(1).contents == record);
    CHECK(fixture.chests.chest(0).contents == firstBefore);
}
TEST_CASE("override by instance with an unknown id changes nothing", "[archipelago][chests]") {
    Fixture fixture("chests-archipelago-absent");
    const s32 firstBefore = fixture.chests.chest(0).contents;
    const s32 secondBefore = fixture.chests.chest(1).contents;
    CHECK_FALSE(fixture.override(0, 5)); // a real instance, but not a chest
    CHECK_FALSE(fixture.override(999, 5));
    CHECK(fixture.chests.chest(0).contents == firstBefore);
    CHECK(fixture.chests.chest(1).contents == secondBefore);
}
TEST_CASE("override by instance skips an opened chest", "[archipelago][chests]") {
    Fixture fixture("chests-archipelago-opened");
    const std::array party{ChestVisitor{Vec3{0}, 1, 1}};
    (void)fixture.chests.update(0, party);
    REQUIRE(fixture.chests.chest(0).state != Chests::kShut);
    const s32 before = fixture.chests.chest(0).contents;
    CHECK_FALSE(fixture.override(1, before == 4 ? 5 : 4));
    CHECK(fixture.chests.chest(0).contents == before);
}
