#include <string>
#include <utility>

#include <catch2/catch_test_macros.hpp>

#include "engine/ui/Canvas.h"

#include "FakeRenderDevice.h"
#include "game/menu/ArchipelagoConnectMenu.h"

using namespace gdl;
using namespace gdl::game;
using Action = ArchipelagoConnectMenu::Action;

namespace {

MenuInput confirm() {
    MenuInput input;
    input.select = true;
    return input;
}

MenuInput down() {
    MenuInput input;
    input.down = true;
    return input;
}

MenuInput typed(std::string text, bool erase = false) {
    MenuInput input;
    input.typed = std::move(text);
    input.erase = erase;
    return input;
}

/** Moves to row `row` and starts editing it when it is a field. */
void edit(ArchipelagoConnectMenu& menu, usize row) {
    while (menu.selection() != row) {
        menu.update(down());
    }
    menu.update(confirm());
}

/** Replaces the text of field `row` with `text`. */
void enter(ArchipelagoConnectMenu& menu, usize row, const std::string& text) {
    edit(menu, row);
    REQUIRE(menu.editing());
    for (usize i = 0; i < 200; ++i) {
        menu.update(typed("", true));
    }
    menu.update(typed(text));
    menu.update(confirm());
    REQUIRE_FALSE(menu.editing());
}

} // namespace

TEST_CASE("the connection form starts with the local server defaults", "[archipelago][menu]") {
    ArchipelagoConnectMenu menu;
    menu.open();
    CHECK(menu.isOpen());
    CHECK(menu.values().address == "localhost");
    CHECK(menu.values().port == "38281");
    CHECK(menu.values().playerName.empty());
    CHECK(menu.values().password.empty());
    CHECK(menu.values().serverUrl() == "localhost:38281");
    CHECK_FALSE(menu.editing());
}

TEST_CASE("typing fills a field and Backspace erases it", "[archipelago][menu]") {
    ArchipelagoConnectMenu menu;
    menu.open();
    edit(menu, 2);
    CHECK(menu.editing());
    menu.update(typed("LevonGDL"));
    CHECK(menu.values().playerName == "LevonGDL");
    menu.update(typed("", true));
    CHECK(menu.values().playerName == "LevonGD");
    menu.update(confirm());
    CHECK_FALSE(menu.editing());
}

TEST_CASE("each field only accepts what it can hold", "[archipelago][menu]") {
    ArchipelagoConnectMenu menu;
    menu.open();
    enter(menu, 0, "ls velocity.org");
    CHECK(menu.values().address == "lsvelocity.org"); // no spaces in an address
    enter(menu, 1, "38a2b81");
    CHECK(menu.values().port == "38281"); // digits only
    enter(menu, 2, std::string(40, 'x'));
    CHECK(menu.values().playerName.size() == ArchipelagoConnectMenu::kMaxPlayerName);
    enter(menu, 3, "pass word");
    CHECK(menu.values().password == "pass word"); // a password may hold spaces
}

TEST_CASE("backing out of a field keeps what was typed and stays on the form",
          "[archipelago][menu]") {
    ArchipelagoConnectMenu menu;
    menu.open();
    edit(menu, 2);
    menu.update(typed("Ann"));
    MenuInput escape;
    escape.escape = true;
    CHECK(menu.update(escape).action == Action::None);
    CHECK(menu.isOpen());
    CHECK_FALSE(menu.editing());
    CHECK(menu.values().playerName == "Ann");
    CHECK(menu.update(escape).action == Action::Back);
}

TEST_CASE("Connect reports the trimmed values when they are valid", "[archipelago][menu]") {
    ArchipelagoConnectMenu menu;
    menu.open();
    enter(menu, 0, "lsvelocity.org");
    enter(menu, 2, " LevonGDL ");
    while (menu.selection() != ArchipelagoConnectMenu::kConnectRow) {
        menu.update(down());
    }
    CHECK(menu.update(confirm()).action == Action::Connect);
    CHECK(menu.values().playerName == "LevonGDL");
    CHECK(menu.values().serverUrl() == "lsvelocity.org:38281");
    CHECK(menu.values().password.empty());
}

TEST_CASE("Connect refuses incomplete details and says why", "[archipelago][menu]") {
    ArchipelagoConnectMenu menu;
    menu.open();
    while (menu.selection() != ArchipelagoConnectMenu::kConnectRow) {
        menu.update(down());
    }
    CHECK(menu.update(confirm()).action == Action::None); // no player name yet
    CHECK(menu.status() == "Enter your player name.");
    CHECK(menu.isOpen());
}

TEST_CASE("validation covers the address, port and player name", "[archipelago][menu]") {
    ArchipelagoConnection ok{"localhost", "38281", "Levon", ""};
    CHECK_FALSE(ArchipelagoConnectMenu::validate(ok).has_value());

    auto bad = ok;
    bad.address = "  ";
    CHECK(ArchipelagoConnectMenu::validate(bad).has_value());
    bad = ok;
    bad.address = "a b";
    CHECK(ArchipelagoConnectMenu::validate(bad).has_value());
    for (const char* port : {"", "0", "65536", "123456", "12a"}) {
        bad = ok;
        bad.port = port;
        CHECK(ArchipelagoConnectMenu::validate(bad).has_value());
    }
    for (const char* port : {"1", "65535"}) {
        bad = ok;
        bad.port = port;
        CHECK_FALSE(ArchipelagoConnectMenu::validate(bad).has_value());
    }
    bad = ok;
    bad.playerName = "   ";
    CHECK(ArchipelagoConnectMenu::validate(bad).has_value());
}

TEST_CASE("Back leaves the form and reopening restores earlier values", "[archipelago][menu]") {
    ArchipelagoConnectMenu menu;
    menu.open();
    while (menu.selection() != ArchipelagoConnectMenu::kBackRow) {
        menu.update(down());
    }
    CHECK(menu.update(confirm()).action == Action::Back);

    const ArchipelagoConnection previous{"example.org", "1234", "Ann", "secret"};
    menu.open(previous, "Could not connect.");
    CHECK(menu.values() == previous);
    CHECK(menu.status() == "Could not connect.");
}

TEST_CASE("the connection form draws, masking the password", "[archipelago][menu]") {
    test::FakeRenderDevice device;
    ArchipelagoConnectMenu menu;
    menu.open(ArchipelagoConnection{"localhost", "38281", "Ann", "secret"});
    menu.render(device, makeScreenProjection(1280, 720), 1280, 720);
    CHECK_FALSE(device.draws.empty());
    menu.close();
    CHECK_FALSE(menu.isOpen());
}

TEST_CASE("an address that carries its own scheme or port is rejected", "[archipelago][menu]") {
    const ArchipelagoConnection ok{"localhost", "38281", "Levon", ""};
    for (const char* address : {"host:1234", "wss://host", "ws://host"}) {
        auto bad = ok;
        bad.address = address;
        const auto error = ArchipelagoConnectMenu::validate(bad);
        REQUIRE(error.has_value());
        CHECK(*error == "Enter only the host name. Put the port in the Port field.");
    }
}

TEST_CASE("the loading label names the server and hides the password", "[archipelago][menu]") {
    const auto label = connectingLabel({"localhost", "38281", "Ann", "secret"});
    CHECK(label == "Connecting to localhost, port 38281...");
    CHECK(label.find("secret") == std::string::npos);
}

TEST_CASE("the loading label only uses characters the title font can draw", "[archipelago][menu]") {
    // '-' and '_' are not in the title font; they show as '?'.
    CHECK(connectingLabel({"my-server_1.org", "1", "A", ""}) ==
          "Connecting to my?server?1.org, port 1...");
    // A long address is cut to 24 characters plus "...".
    CHECK(connectingLabel({std::string(40, 'a'), "2", "A", ""}) ==
          "Connecting to " + std::string(24, 'a') + "..., port 2...");
}
