#include <string>

#include <catch2/catch_test_macros.hpp>

#include "../../engine/world/SampleLevel.h"
#include "FakeRenderDevice.h"
#include "engine/archipelago/ArchipelagoClient.h"
#include "game/world/ArchipelagoItemTable.h"
#include "game/world/LevelWorld.h"

namespace {

using namespace gdl;
using namespace gdl::game;
using gdl::archipelago::ArchipelagoClient;

const LevelRef kSampleRef{"TEST", 0, "TEST", "", "", "", "", 0};

/** Loads the sample level into @p world; the level's records are the fixture's baseline. */
void loadSample(LevelWorld& world, test::FakeRenderDevice& device, std::string_view name) {
    REQUIRE(world.load(device, test::sampleLevel(name), kSampleRef));
}

} // namespace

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
