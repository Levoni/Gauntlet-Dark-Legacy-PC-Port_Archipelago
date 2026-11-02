#include <filesystem>

#include <catch2/catch_test_macros.hpp>

#include "engine/archipelago/ArchipelagoClient.h"
#include "engine/assets/StringTable.h"
#include "engine/core/Types.h"

#include "FakeRenderDevice.h"
#include "TestSupport.h"
#include "game/config/GameConfig.h"
#include "game/menu/MenuInput.h"
#include "game/screens/GameContext.h"
#include "game/screens/TitleScene.h"

namespace {

using namespace gdl;
using namespace gdl::game;
using archipelago::ArchipelagoClient;
using State = ArchipelagoClient::ConnectState;

constexpr s32 kHoldTicks = 300;

MenuInput press(bool start, bool select = false, bool back = false) {
    MenuInput input;
    input.start = start;
    input.select = select;
    input.back = back;
    return input;
}

struct Fixture {
    GameConfig config;
    StringTable strings;

    Fixture() { strings.load(test::dataDirectory() / "text", config.text.language); }

    GameContext context(std::filesystem::path root) const {
        GameContext out;
        out.config = &config;
        out.strings = &strings;
        out.unpackedRoot = std::move(root);
        return out;
    }
};

/** Leaves no active Archipelago client behind, however the test ends. */
struct SessionGuard {
    SessionGuard() { ArchipelagoClient::resetSessionForTest(); }
    ~SessionGuard() { ArchipelagoClient::resetSessionForTest(); }
    SessionGuard(const SessionGuard&) = delete;
    SessionGuard& operator=(const SessionGuard&) = delete;
};

/** An Archipelago game as the title menu starts it, minus the real network connection. */
ArchipelagoClient& archipelagoSession(State state) {
    auto& client = ArchipelagoClient::session();
    client.setArchipelagoModeSelected(true);
    client.setConnectStateForTest(state);
    return client;
}

/** Steps until StartGame or the tick limit; returns the ticks used (limit + 1 if never). */
s32 ticksToStart(TitleScene& scene, s32 limit, const MenuInput& input = MenuInput{}) {
    for (s32 i = 1; i <= limit; ++i) {
        if (scene.step(1, input) == TitleOutcome::StartGame) {
            return i;
        }
    }
    return limit + 1;
}

TEST_CASE("a connecting Archipelago game stays on the loading screen",
          "[game][title][archipelago][assets]") {
    const SessionGuard guard;
    test::FakeRenderDevice device;
    const Fixture f;
    TitleScene scene;
    const auto context =
        f.context(test::assetOrSkip("TITLE/textures.ngc").parent_path().parent_path());
    REQUIRE(scene.open(device, context));
    auto& client = archipelagoSession(State::Connecting);
    scene.beginLoadingForTest();
    REQUIRE(scene.loading());

    CHECK(ticksToStart(scene, kHoldTicks) == kHoldTicks + 1);
    CHECK(scene.loading());
    CHECK(client.archipelagoModeSelected());

    client.setConnectStateForTest(State::Ready);
    CHECK(ticksToStart(scene, 3) <= 3);
}

TEST_CASE("a refused connection returns to the title menu and clears the mode",
          "[game][title][archipelago][assets]") {
    const SessionGuard guard;
    test::FakeRenderDevice device;
    const Fixture f;
    TitleScene scene;
    const auto context =
        f.context(test::assetOrSkip("TITLE/textures.ngc").parent_path().parent_path());
    REQUIRE(scene.open(device, context));
    auto& client = archipelagoSession(State::Connecting);
    scene.beginLoadingForTest();
    REQUIRE(ticksToStart(scene, kHoldTicks) == kHoldTicks + 1);

    client.setConnectStateForTest(State::Refused);
    CHECK(scene.step(1, MenuInput{}) == TitleOutcome::Running);
    CHECK_FALSE(scene.loading());
    CHECK_FALSE(ArchipelagoClient::current()->archipelagoModeSelected());
    CHECK(scene.startMenuOpen());
    CHECK(ticksToStart(scene, kHoldTicks) == kHoldTicks + 1);
}

TEST_CASE("a client that never started also returns to the title menu",
          "[game][title][archipelago][assets]") {
    const SessionGuard guard;
    test::FakeRenderDevice device;
    const Fixture f;
    TitleScene scene;
    const auto context =
        f.context(test::assetOrSkip("TITLE/textures.ngc").parent_path().parent_path());
    REQUIRE(scene.open(device, context));
    archipelagoSession(State::Idle);
    scene.beginLoadingForTest();

    CHECK(scene.step(1, MenuInput{}) == TitleOutcome::Running);
    CHECK_FALSE(scene.loading());
    CHECK_FALSE(ArchipelagoClient::current()->archipelagoModeSelected());
    CHECK(scene.startMenuOpen());
}

TEST_CASE("backing out while waiting cancels the Archipelago start",
          "[game][title][archipelago][assets]") {
    const SessionGuard guard;
    test::FakeRenderDevice device;
    const Fixture f;
    TitleScene scene;
    const auto context =
        f.context(test::assetOrSkip("TITLE/textures.ngc").parent_path().parent_path());
    REQUIRE(scene.open(device, context));
    archipelagoSession(State::Connecting);
    scene.beginLoadingForTest();
    REQUIRE(ticksToStart(scene, kHoldTicks) == kHoldTicks + 1);

    CHECK(scene.step(1, press(false, false, true)) == TitleOutcome::Running);
    CHECK_FALSE(scene.loading());
    CHECK_FALSE(ArchipelagoClient::current()->archipelagoModeSelected());
    CHECK(scene.startMenuOpen());
}

TEST_CASE("choosing Local is never held, even while Archipelago is connecting",
          "[game][title][archipelago][assets]") {
    const SessionGuard guard;
    test::FakeRenderDevice device;
    const Fixture f;
    TitleScene scene;
    const auto context =
        f.context(test::assetOrSkip("TITLE/textures.ngc").parent_path().parent_path());
    REQUIRE(scene.open(device, context));
    archipelagoSession(State::Connecting);
    scene.step(1, press(true));
    scene.step(1, press(false, true));
    REQUIRE(scene.startMenuOpen());
    scene.step(1, press(false, true)); // Local is the first entry
    REQUIRE(scene.loading());
    CHECK_FALSE(ArchipelagoClient::current()->archipelagoModeSelected());

    CHECK(ticksToStart(scene, 100) == TitleScene::kLoadingTicks);
}

TEST_CASE("an authenticated Archipelago game starts after the normal countdown",
          "[game][title][archipelago][assets]") {
    const SessionGuard guard;
    test::FakeRenderDevice device;
    const Fixture f;
    TitleScene scene;
    const auto context =
        f.context(test::assetOrSkip("TITLE/textures.ngc").parent_path().parent_path());
    REQUIRE(scene.open(device, context));
    archipelagoSession(State::Ready);
    scene.beginLoadingForTest();

    CHECK(ticksToStart(scene, 100) == TitleScene::kLoadingTicks);
}

} // namespace
