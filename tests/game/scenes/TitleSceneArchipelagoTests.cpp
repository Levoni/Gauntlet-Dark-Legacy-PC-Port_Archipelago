#include <filesystem>
#include <string>
#include <utility>

#include <catch2/catch_test_macros.hpp>

#include "engine/archipelago/ArchipelagoClient.h"
#include "engine/assets/StringTable.h"
#include "engine/core/Types.h"

#include "FakeRenderDevice.h"
#include "TestSupport.h"
#include "game/config/GameConfig.h"
#include "game/menu/ArchipelagoConnectMenu.h"
#include "game/menu/MenuInput.h"
#include "game/scenes/GameContext.h"
#include "game/scenes/TitleScene.h"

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

MenuInput down() {
    MenuInput input;
    input.down = true;
    return input;
}

MenuInput confirm() {
    MenuInput input;
    input.select = true;
    return input;
}

MenuInput typedText(std::string text) {
    MenuInput input;
    input.typed = std::move(text);
    return input;
}

/** Opens the title menus and chooses Archipelago, as a player would. */
void chooseArchipelago(TitleScene& scene) {
    scene.step(1, press(true));        // Press Start
    scene.step(1, press(false, true)); // Start -> Local / Netplay / Archipelago
    REQUIRE(scene.startMenuOpen());
    scene.step(1, down());
    scene.step(1, down());
    scene.step(1, confirm());
}

/** On the open form: appends `extra` to the player name, then selects Connect. */
void connectAs(TitleScene& scene, const std::string& extra) {
    scene.step(1, down());
    scene.step(1, down()); // Player name
    scene.step(1, confirm());
    scene.step(1, typedText(extra));
    scene.step(1, confirm()); // finish editing
    scene.step(1, down());
    scene.step(1, down()); // Connect
    scene.step(1, confirm());
}

/** A connector that records what it was given and starts a fake Connecting session. */
struct FakeConnector {
    int calls = 0;
    ArchipelagoConnection seen;
    bool succeeds = true;

    TitleScene::Connector fn() {
        return [this](const ArchipelagoConnection& connection) {
            ++calls;
            seen = connection;
            if (succeeds) {
                archipelagoSession(State::Connecting);
            }
            return succeeds;
        };
    }
};

GameContext titleContext(const Fixture& f) {
    return f.context(test::assetOrSkip("TITLE/textures.ngc").parent_path().parent_path());
}

TEST_CASE("choosing Archipelago opens the connection form and connects to nothing",
          "[game][title][archipelago][assets]") {
    const SessionGuard guard;
    test::FakeRenderDevice device;
    const Fixture f;
    TitleScene scene;
    // Outside the assertion: without the title assets titleContext() skips the test.
    const auto context = titleContext(f);
    REQUIRE(scene.open(device, context));
    FakeConnector connector;
    scene.setConnectorForTest(connector.fn());

    chooseArchipelago(scene);

    CHECK(scene.connectFormOpen());
    CHECK_FALSE(scene.menuOpen());
    CHECK_FALSE(scene.loading());
    CHECK(connector.calls == 0);
    const auto* client = ArchipelagoClient::current();
    CHECK((client == nullptr || !client->archipelagoModeSelected()));
    CHECK(scene.connectForm().selection() == 0); // the address row
    CHECK(scene.connectForm().values().address == "localhost");
    CHECK(scene.connectForm().values().port == "38281");
}

TEST_CASE("Connect hands the entries to the client and holds on a connecting screen",
          "[game][title][archipelago][assets]") {
    const SessionGuard guard;
    test::FakeRenderDevice device;
    const Fixture f;
    TitleScene scene;
    // Outside the assertion: without the title assets titleContext() skips the test.
    const auto context = titleContext(f);
    REQUIRE(scene.open(device, context));
    FakeConnector connector;
    scene.setConnectorForTest(connector.fn());
    chooseArchipelago(scene);

    connectAs(scene, "Ann");

    CHECK(connector.calls == 1);
    CHECK(connector.seen.address == "localhost");
    CHECK(connector.seen.port == "38281");
    CHECK(connector.seen.playerName == "Ann");
    CHECK_FALSE(scene.connectFormOpen());
    CHECK(scene.loading());
    CHECK(scene.loadingText() == "Connecting to localhost, port 38281...");
    CHECK(ticksToStart(scene, kHoldTicks) == kHoldTicks + 1);

    ArchipelagoClient::current()->setConnectStateForTest(State::Ready);
    CHECK(ticksToStart(scene, 3) <= 3);
}

TEST_CASE("Connect with an unusable entry stays on the form and does not connect",
          "[game][title][archipelago][assets]") {
    const SessionGuard guard;
    test::FakeRenderDevice device;
    const Fixture f;
    TitleScene scene;
    // Outside the assertion: without the title assets titleContext() skips the test.
    const auto context = titleContext(f);
    REQUIRE(scene.open(device, context));
    FakeConnector connector;
    scene.setConnectorForTest(connector.fn());
    chooseArchipelago(scene);

    // Straight to Connect with the player name still empty.
    for (int i = 0; i < 4; ++i) {
        scene.step(1, down());
    }
    scene.step(1, confirm());

    CHECK(scene.connectFormOpen());
    CHECK(connector.calls == 0);
    CHECK(scene.connectForm().status() == "Enter your player name.");
}

TEST_CASE("a client that cannot start leaves the form open with a message",
          "[game][title][archipelago][assets]") {
    const SessionGuard guard;
    test::FakeRenderDevice device;
    const Fixture f;
    TitleScene scene;
    // Outside the assertion: without the title assets titleContext() skips the test.
    const auto context = titleContext(f);
    REQUIRE(scene.open(device, context));
    FakeConnector connector;
    connector.succeeds = false;
    scene.setConnectorForTest(connector.fn());
    chooseArchipelago(scene);

    connectAs(scene, "Ann");

    CHECK(connector.calls == 1);
    CHECK(scene.connectFormOpen());
    CHECK_FALSE(scene.loading());
    CHECK(scene.connectForm().status() == TitleScene::kMessageNotStarted);
    CHECK(scene.connectForm().values().playerName == "Ann");
}

TEST_CASE("after a refusal the next Connect uses the edited entries",
          "[game][title][archipelago][assets]") {
    const SessionGuard guard;
    test::FakeRenderDevice device;
    const Fixture f;
    TitleScene scene;
    // Outside the assertion: without the title assets titleContext() skips the test.
    const auto context = titleContext(f);
    REQUIRE(scene.open(device, context));
    FakeConnector connector;
    scene.setConnectorForTest(connector.fn());
    chooseArchipelago(scene);
    connectAs(scene, "Ann");
    REQUIRE(connector.seen.playerName == "Ann");

    ArchipelagoClient::current()->setConnectStateForTest(State::Refused);
    scene.step(1, MenuInput{});
    REQUIRE(scene.connectFormOpen());

    connectAs(scene, "B"); // appends to the kept name

    CHECK(connector.calls == 2);
    CHECK(connector.seen.playerName == "AnnB");
    CHECK(scene.loading());
}

TEST_CASE("Back on the form returns to the mode choice without connecting",
          "[game][title][archipelago][assets]") {
    const SessionGuard guard;
    test::FakeRenderDevice device;
    const Fixture f;
    TitleScene scene;
    // Outside the assertion: without the title assets titleContext() skips the test.
    const auto context = titleContext(f);
    REQUIRE(scene.open(device, context));
    FakeConnector connector;
    scene.setConnectorForTest(connector.fn());
    chooseArchipelago(scene);
    for (int i = 0; i < 5; ++i) {
        scene.step(1, down());
    }
    scene.step(1, confirm()); // the Back row

    CHECK_FALSE(scene.connectFormOpen());
    CHECK(scene.startMenuOpen());
    CHECK(connector.calls == 0);
    const auto* client = ArchipelagoClient::current();
    CHECK((client == nullptr || !client->archipelagoModeSelected()));
}

TEST_CASE("the loading text is plain unless an Archipelago attempt is under way",
          "[game][title][archipelago][assets]") {
    const SessionGuard guard;
    test::FakeRenderDevice device;
    const Fixture f;
    TitleScene scene;
    // Outside the assertion: without the title assets titleContext() skips the test.
    const auto context = titleContext(f);
    REQUIRE(scene.open(device, context));
    CHECK(scene.loadingText() == "Loading...");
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

TEST_CASE("a refused connection returns to the connection form and clears the mode",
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
    CHECK(scene.connectFormOpen());
    CHECK_FALSE(scene.startMenuOpen());
    CHECK(scene.connectForm().status() == TitleScene::kMessageRefused);
    CHECK(ticksToStart(scene, kHoldTicks) == kHoldTicks + 1);
}

TEST_CASE("a client that never started also returns to the connection form",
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
    CHECK(scene.connectFormOpen());
    CHECK_FALSE(scene.startMenuOpen());
    CHECK(scene.connectForm().status() == TitleScene::kMessageNotStarted);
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
    CHECK(scene.connectFormOpen());
    CHECK_FALSE(scene.startMenuOpen());
    CHECK(scene.connectForm().status() == TitleScene::kMessageCancelled);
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
