# Archipelago Connection Screen Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Choosing Archipelago on the title menu opens a form for address, port, player name and optional password; Connect starts Archipelago mode and the connection; a failed, refused or cancelled attempt returns to the form with the entries kept and a cause message.

**Architecture:** A self-contained `ArchipelagoConnectMenu` (no networking) owns the four entries, edit mode, validation and drawing, in the style of `NetplayMenu`. `TitleScene` owns it, opens it when Archipelago is chosen, starts the session client on Connect, holds the loading screen until the client is ready, and on failure stops the client and reopens the form. `Gauntlet` feeds the title text-entry input while a field is edited. Spec: `Spec.md` in this folder. Intent: `intent.md`.

**Tech Stack:** C++ (project standard), Catch2, CMake with the `windows-ninja-debug` preset, PowerShell.

---

## Read first

- Read `Doc/verification-reference.md` before building or testing. The rules that matter here:
  - Build only through `python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests` (never bare `cmake`/`ninja`).
  - The test binary is `build\windows-ninja-debug\bin\tests.exe`. Run the narrowest tag. Never run `ctest` for a quick check.
  - Capture output and print `"exit=$LASTEXITCODE"` as the last statement. The shell wrapper's own "Exit Code" line is meaningless (§10).
  - A TDD red may be a compile error (`C2039`, `exit=2`) or a link error (`LNK2019`, `exit=-1`). Both are valid reds (§10, §13).
  - Run each `tests.exe` tag in its own command (§11).
  - Never run clang-format on a `CMakeLists.txt` (§14).
  - Known unrelated failure: `PlaySceneLocalRewindTests.cpp:109` stack overflow. It is not ours.
- Existing tests are the API contract. The developer has replied "I UNDERSTAND — this is a breaking change." for exactly three tests in `tests/game/scenes/TitleSceneArchipelagoTests.cpp` (Task 4, Step 6). Do not change any other existing test.
- No Jira ticket for this work (user decision). Commit to branch `feat/archipelago`. Stage files by name only.
- The working tree already holds an uncommitted draft from earlier in this effort. It is listed below and is the starting point for this plan, not new work.

## File structure

| File | Status | Responsibility |
|-|-|-|
| `src/game/menu/ArchipelagoConnectMenu.h` / `.cpp` | Created (draft), finish in Task 2 | The form: entries, editing, validation, drawing, loading-screen label |
| `tests/game/menu/ArchipelagoConnectMenuTests.cpp` | Created (draft), extend in Task 2 | Form unit tests |
| `src/game/menu/MenuInput.h` / `.cpp` | Modified (draft), test in Task 3 | `readSharedMenuInput(..., typing)` text-entry mode |
| `tests/game/menu/MenuInputTests.cpp` | Modify in Task 3 | Typing-mode test |
| `src/game/scenes/TitleScene.h` / `.cpp` | Modified (draft), finish in Task 4 | Owns the form, connects, holds, handles failure causes |
| `tests/game/scenes/TitleSceneArchipelagoTests.cpp` | Modify in Task 4 | New scene tests; three confirmed breaking edits |
| `src/game/app/Gauntlet.cpp` | Modified (draft), clean in Task 1 | Typing input to the title; Escape does not quit while the form is open |
| `src/game/CMakeLists.txt`, `tests/CMakeLists.txt` | Modified (draft) | Register new source and test (already done; one line each) |
| `Doc/11-9-2026_archipelago-connection-screen/Spec.md` | Modify in Task 5 | Record confirmed decisions, the ':' rule, the loading font limit |

Unrelated files already modified in the tree (`Doc/verification-reference.md`, `docs/feature-discovery/*`) are NOT part of this work. Do not stage them.

---

## Task 1: Baseline and remove out-of-scope paste

**Files:**
- Modify: `src/game/app/Gauntlet.cpp` (the `updateTitle` function)

- [ ] **Step 1: Confirm branch and tree**

```powershell
git branch --show-current
git status --short
```
Expected: `feat/archipelago`. The status lists the draft files from the table above.

- [ ] **Step 2: Remove the Ctrl+V paste block (clipboard paste is out of scope)**

In `src/game/app/Gauntlet.cpp`, function `Gauntlet::updateTitle`, replace:

```cpp
    auto menu = readSharedMenuInput(input(), m_config, m_title.typing());
    if (m_title.typing() && input().isKeyDown(Key::LeftControl) && input().wasKeyPressed(Key::V)) {
        // Ctrl+V pastes the first line of the clipboard into the field being edited.
        const std::string clip = window().clipboardText();
        menu.typed += clip.substr(0, clip.find_first_of("\r\n"));
    }
    const TitleOutcome outcome = m_title.update(deltaSeconds, menu);
```
with:

```cpp
    const TitleOutcome outcome =
        m_title.update(deltaSeconds, readSharedMenuInput(input(), m_config, m_title.typing()));
```

- [ ] **Step 3: Confirm no paste remains**

```powershell
Select-String -Path src\game\app\Gauntlet.cpp -Pattern "clipboardText|Key::V"
```
Expected: matches only in `Gauntlet` code that existed before this work (for example `GauntletNetplay.cpp` is a different file and must not match). If a match shows in the `updateTitle` function, remove it.

- [ ] **Step 4: Baseline build (finds compile errors in the draft)**

```powershell
$o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
$o | Select-String -Pattern "error|FAILED" | Select-Object -First 30
$o | Select-Object -Last 2
"exit=$LASTEXITCODE"
```
Expected: `exit=0` and `Linking CXX executable bin\tests.exe`. If the draft has compile errors, fix them minimally in the draft files (the likely spots are `std::move` without `<utility>` in `ArchipelagoConnectMenuTests.cpp`, and the `const_cast` in `ArchipelagoConnectMenu::field`). Re-run until `exit=0`. This is a long first build (several minutes); pass `timeout` of 1800000.

- [ ] **Step 5: Run the draft form tests**

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[archipelago][menu]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed" | Select-Object -Last 8
```
Expected: `All tests passed`. Fix any failing draft test or draft behavior now, before building on it.

---

## Task 2: Form hardening: colon rule and loading-screen label

Two behaviors are added to the form component.

1. An address that contains `:` is rejected. The client appends `:port` itself, so `host:1234` or `wss://host` would produce a malformed server URL.
2. A pure function builds the loading-screen text. The title font (`fonts/font32.json`) only draws `! # $ % & ' ( ) , . / 0-9 ? A-Z a-z ~` (and spaces). Any other character is replaced by `?`, and the address is cut to 24 characters followed by `...`, so a long host cannot run off the screen.

**Files:**
- Modify: `src/game/menu/ArchipelagoConnectMenu.h`
- Modify: `src/game/menu/ArchipelagoConnectMenu.cpp`
- Test: `tests/game/menu/ArchipelagoConnectMenuTests.cpp`

- [ ] **Step 1: Write the failing tests**

Add to the top of `tests/game/menu/ArchipelagoConnectMenuTests.cpp` the include `#include <utility>`. Append these test cases at the end of the file:

```cpp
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
    CHECK(connectingLabel({"localhost", "38281", "Ann", "secret"}) ==
          "Connecting to localhost, port 38281...");
    CHECK(connectingLabel({"localhost", "38281", "Ann", "secret"}).find("secret") ==
          std::string::npos);
}

TEST_CASE("the loading label only uses characters the title font can draw",
          "[archipelago][menu]") {
    // '-' and '_' are not in the title font; they show as '?'.
    CHECK(connectingLabel({"my-server_1.org", "1", "A", ""}) ==
          "Connecting to my?server?1.org, port 1...");
    // A long address is cut to 24 characters plus "...".
    CHECK(connectingLabel({std::string(40, 'a'), "2", "A", ""}) ==
          "Connecting to " + std::string(24, 'a') + "..., port 2...");
}
```

- [ ] **Step 2: Run the build to verify it fails**

```powershell
$o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
$o | Select-String -Pattern "error|FAILED" | Select-Object -First 10
"exit=$LASTEXITCODE"
```
Expected: compile error `C3861`/`C2065` for `connectingLabel` (not declared), `exit=2`. This is the expected red.

- [ ] **Step 3: Declare `connectingLabel`**

In `src/game/menu/ArchipelagoConnectMenu.h`, after the closing brace of `class ArchipelagoConnectMenu` and before `} // namespace gdl::game`, add:

```cpp
/**
 * The loading-screen text while a connection is in progress, e.g.
 * "Connecting to localhost, port 38281...". The title font cannot draw every character, so
 * anything it lacks becomes '?' and a long address is cut to 24 characters plus "...".
 * Never contains the password.
 */
std::string connectingLabel(const ArchipelagoConnection& connection);
```

- [ ] **Step 4: Implement the colon rule and the label**

In `src/game/menu/ArchipelagoConnectMenu.cpp`:

Add `#include <format>` to the includes.

In the anonymous namespace (after `onlyDigits`), add:

```cpp
/** Whether the title bitmap font (font32) has a glyph for `c`. */
bool titleFontCanDraw(char c) {
    constexpr std::string_view kPunctuation = "!#$%&'(),./?~ ";
    return std::isalnum(static_cast<unsigned char>(c)) != 0 ||
           kPunctuation.find(c) != std::string_view::npos;
}
```

In `ArchipelagoConnectMenu::validate`, directly after the "cannot contain spaces" check, add:

```cpp
    if (address.find(':') != std::string::npos) {
        return "Enter only the host name. Put the port in the Port field.";
    }
```

After the `validate` function, add:

```cpp
std::string connectingLabel(const ArchipelagoConnection& connection) {
    constexpr usize kMaxShown = 24;
    std::string address = connection.address.substr(0, kMaxShown);
    for (char& c : address) {
        if (!titleFontCanDraw(c)) {
            c = '?';
        }
    }
    if (connection.address.size() > kMaxShown) {
        address += "...";
    }
    return std::format("Connecting to {}, port {}...", address, connection.port);
}
```
(`connectingLabel` is a free function in namespace `gdl::game`, outside the class, so define it after the class member functions, before the closing `} // namespace gdl::game`.)

- [ ] **Step 5: Run the build and tests to verify they pass**

```powershell
$o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
$o | Select-String -Pattern "error|FAILED" | Select-Object -First 10
"exit=$LASTEXITCODE"
```
Expected: `exit=0`. Then, as its own command:

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[archipelago][menu]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed" | Select-Object -Last 8
```
Expected: `All tests passed`, `exit=0`.

- [ ] **Step 6: Commit**

Format the changed lines of the two C++ files and the new test (new untracked files are formatted whole):

```powershell
$cf = "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\Llvm\x64\bin\clang-format.exe"
& $cf -i src\game\menu\ArchipelagoConnectMenu.h src\game\menu\ArchipelagoConnectMenu.cpp tests\game\menu\ArchipelagoConnectMenuTests.cpp
git add src/game/menu/ArchipelagoConnectMenu.h src/game/menu/ArchipelagoConnectMenu.cpp tests/game/menu/ArchipelagoConnectMenuTests.cpp src/game/CMakeLists.txt tests/CMakeLists.txt
git commit -m "feat: add Archipelago connection form component" -m "Form for address, port, player name and optional password with validation and a loading-screen label."
```
Note: `src/game/CMakeLists.txt` and `tests/CMakeLists.txt` each carry a one-line draft change. Verify with `git --no-pager diff --cached -- src/game/CMakeLists.txt tests/CMakeLists.txt` that each shows a single `+` line (§14). If either shows more, `git checkout -- <file>` and re-add the single line by hand.

---

## Task 3: Typing-mode input test

The draft added `readSharedMenuInput(input, config, typing)`. Prove it.

**Files:**
- Test: `tests/game/menu/MenuInputTests.cpp`
- (Source already modified: `src/game/menu/MenuInput.h`, `src/game/menu/MenuInput.cpp`)

- [ ] **Step 1: Write the test**

Append to `tests/game/menu/MenuInputTests.cpp` (it already includes `Input`, `GameConfig` and the `MenuInput` header; it qualifies calls as `gdl::game::`):

```cpp
TEST_CASE("a shared menu read in typing mode delivers typed text and keeps Enter",
          "[menu][input][archipelago]") {
    gdl::GameConfig config;
    gdl::Input input;
    input.beginPoll();
    input.addTypedChar('w');
    input.setKey(gdl::Key::Backspace, true);
    input.setKey(gdl::Key::Enter, true);

    const auto typing = gdl::game::readSharedMenuInput(input, config, true);
    CHECK(typing.typed == "w");
    CHECK(typing.erase);
    CHECK_FALSE(typing.back); // Backspace erases instead of going back
    CHECK(typing.select);     // Enter still confirms

    const auto plain = gdl::game::readSharedMenuInput(input, config);
    CHECK(plain.typed.empty());
    CHECK_FALSE(plain.erase);
}
```
If `GameConfig` is in namespace `gdl::game` in this file's context (see how the existing test at the top of the file declares `config`), use the same qualification the existing tests use for `GameConfig` and `Input`/`Key`. Copy the form used at lines 25-50 of the file.

- [ ] **Step 2: Build and run**

```powershell
$o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
$o | Select-String -Pattern "error|FAILED" | Select-Object -First 10
"exit=$LASTEXITCODE"
```
Expected: `exit=0`. Then:

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[menu][input][archipelago]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed" | Select-Object -Last 8
```
Expected: `All tests passed`. (The draft implementation was written before this test, so this passes immediately; to prove the test is meaningful, temporarily change `readPlayerMenuInput(input, config, player, typing)` to pass `false`, rebuild, see `typing.back` fail, then restore.)

- [ ] **Step 3: Also run the whole menu-input group to confirm no regression**

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[menu]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed" | Select-Object -Last 8
```
Expected: `All tests passed`. If a pre-existing `[menu]` test fails, check with `git stash` per `verification-reference.md` before assuming it is yours.

- [ ] **Step 4: Commit**

```powershell
$cf = "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\Llvm\x64\bin\clang-format.exe"
git diff -U0 -- src/game/menu/MenuInput.h src/game/menu/MenuInput.cpp tests/game/menu/MenuInputTests.cpp | Select-String '^@@'   # review changed ranges, then format only those ranges (see verification-reference "Formatting")
git add src/game/menu/MenuInput.h src/game/menu/MenuInput.cpp tests/game/menu/MenuInputTests.cpp
git commit -m "feat: add typing mode to the shared menu input read" -m "Letters, digits, space and Backspace type or erase instead of steering while a text field is edited."
```

---

## Task 4: Title scene: form, connect, failure causes, loading label

**Files:**
- Modify: `src/game/scenes/TitleScene.h`
- Modify: `src/game/scenes/TitleScene.cpp`
- Test: `tests/game/scenes/TitleSceneArchipelagoTests.cpp`

Design in brief:
- `LoadHold` becomes `{None, Wait, Cancelled, Refused, NotStarted}`. `archipelagoHold` maps: Ready → None; Connecting → Wait, or Cancelled when Back is pressed; Refused → Refused; anything else (Idle) → NotStarted.
- `cancelLoading(cause)` clears the mode, stops the session client, and reopens the form with the entries kept and the cause message. It no longer opens the Local / Netplay / Archipelago menu.
- A test seam `setConnectorForTest` replaces the real network start, so scene tests never open a socket.
- `loadingText()` returns the connecting label while an Archipelago attempt is in progress, otherwise the normal "Loading...".
- Back from the form returns to the Local / Netplay / Archipelago menu with Archipelago highlighted.

- [ ] **Step 1: Write the failing tests (new cases)**

In `tests/game/scenes/TitleSceneArchipelagoTests.cpp`, add `#include <string>` and `#include <utility>` at the top. Below `ticksToStart`, add the helpers:

```cpp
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
```

Add `#include "game/menu/ArchipelagoConnectMenu.h"` to the includes. Then append these test cases before the closing `} // namespace`:

```cpp
TEST_CASE("choosing Archipelago opens the connection form and connects to nothing",
          "[game][title][archipelago][assets]") {
    const SessionGuard guard;
    test::FakeRenderDevice device;
    const Fixture f;
    TitleScene scene;
    REQUIRE(scene.open(device, f.context(test::assetOrSkip("TITLE/textures.ngc")
                                             .parent_path()
                                             .parent_path())));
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
    REQUIRE(scene.open(device, f.context(test::assetOrSkip("TITLE/textures.ngc")
                                             .parent_path()
                                             .parent_path())));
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
    REQUIRE(scene.open(device, f.context(test::assetOrSkip("TITLE/textures.ngc")
                                             .parent_path()
                                             .parent_path())));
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
    REQUIRE(scene.open(device, f.context(test::assetOrSkip("TITLE/textures.ngc")
                                             .parent_path()
                                             .parent_path())));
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
    REQUIRE(scene.open(device, f.context(test::assetOrSkip("TITLE/textures.ngc")
                                             .parent_path()
                                             .parent_path())));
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
    REQUIRE(scene.open(device, f.context(test::assetOrSkip("TITLE/textures.ngc")
                                             .parent_path()
                                             .parent_path())));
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
    REQUIRE(scene.open(device, f.context(test::assetOrSkip("TITLE/textures.ngc")
                                             .parent_path()
                                             .parent_path())));
    CHECK(scene.loadingText() == "Loading...");
}
```

- [ ] **Step 2: Run the build to verify it fails**

```powershell
$o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
$o | Select-String -Pattern "error|FAILED" | Select-Object -First 10
"exit=$LASTEXITCODE"
```
Expected: compile error for `TitleScene::Connector`, `setConnectorForTest`, `loadingText`, `kMessageNotStarted` (not members), `exit=2`. Expected red.

- [ ] **Step 3: Update `TitleScene.h`**

Add `#include <functional>` to the includes. In the public section add (next to `connectFormOpen`):

```cpp
    /** What the player is told when an Archipelago attempt ends without a connection. */
    static constexpr std::string_view kMessageCancelled = "Connection cancelled.";
    static constexpr std::string_view kMessageRefused =
        "The server refused the connection. Check the player name and password.";
    static constexpr std::string_view kMessageNotStarted =
        "Could not start the connection. Check the address and port.";

    /** The loading-screen text: the connecting label during an Archipelago attempt. */
    std::string loadingText() const;

    /** Starts the connection for the entered details; false when it could not start. */
    using Connector = std::function<bool(const ArchipelagoConnection&)>;
    /** TEST ONLY: replaces the real network start so scene tests open no socket. */
    void setConnectorForTest(Connector connector) { m_connector = std::move(connector); }
```

Replace the private declarations:

```cpp
    enum class LoadHold : u8 { None, Wait, Cancel };
    static LoadHold archipelagoHold(const MenuInput& input);
    TitleOutcome stepLoading(s32 ticks, const MenuInput& input);
    void cancelLoading();
```
with:

```cpp
    enum class LoadHold : u8 { None, Wait, Cancelled, Refused, NotStarted };
    static LoadHold archipelagoHold(const MenuInput& input);
    TitleOutcome stepLoading(s32 ticks, const MenuInput& input);
    void cancelLoading(LoadHold cause);
```

Add the member next to `m_lastConnection`:

```cpp
    Connector m_connector; ///< TEST ONLY; empty means the real client
```
Remove the member `std::string m_connectNotice;` and its comment (the notice now travels with `cancelLoading`). Also remove `#include <string>` only if nothing else needs it (keep it; `std::string` is used by `loadingText`).

- [ ] **Step 4: Update `TitleScene.cpp`**

(a) Constants. In the anonymous namespace after `kQuitRow`, add:

```cpp
constexpr usize kArchipelagoRow = 2; ///< where Archipelago stands in the Local / Netplay menu
```

(b) `openConnectForm` — it no longer carries a notice. Replace:

```cpp
void TitleScene::openConnectForm() {
    m_titleMenu.close();
    m_connectMenu.open(m_lastConnection, std::move(m_connectNotice));
    m_connectNotice.clear();
}
```
with:

```cpp
void TitleScene::openConnectForm() {
    m_titleMenu.close();
    m_connectMenu.open(m_lastConnection);
}
```

(c) `stepConnectForm`. Replace the whole function with:

```cpp
void TitleScene::stepConnectForm(const MenuInput& rawInput) {
    m_glowHidden = true;
    m_idle = kIdleTicks;
    const auto event = m_connectMenu.update(rawInput);
    if (event.action == ArchipelagoConnectMenu::Action::Back) {
        playMenuSound(kSoundSelect);
        m_connectMenu.close();
        openTitleMenu(true);
        m_titleMenu.focus(kArchipelagoRow);
    } else if (event.action == ArchipelagoConnectMenu::Action::Connect) {
        playMenuSound(kSoundSelect);
        m_lastConnection = m_connectMenu.values();
        const bool started =
            m_connector ? m_connector(*m_lastConnection) : selectArchipelago(*m_lastConnection);
        if (started) {
            m_connectMenu.close();
            m_loadingTimer = kLoadingTicks;
        } else {
            m_connectMenu.setStatus(std::string(kMessageNotStarted));
        }
    }
}
```

(d) `archipelagoHold`. Replace its switch with:

```cpp
    switch (client->connectState()) {
    case archipelago::ArchipelagoClient::ConnectState::Ready: return LoadHold::None;
    case archipelago::ArchipelagoClient::ConnectState::Connecting:
        return input.back || input.pointerBack ? LoadHold::Cancelled : LoadHold::Wait;
    case archipelago::ArchipelagoClient::ConnectState::Refused: return LoadHold::Refused;
    default: return LoadHold::NotStarted; // Idle: init/start failed
    }
```

(e) `stepLoading`. Replace:

```cpp
    if (hold == LoadHold::Cancel) {
        cancelLoading();
        return TitleOutcome::Running;
    }
```
with:

```cpp
    if (hold != LoadHold::None && hold != LoadHold::Wait) {
        cancelLoading(hold);
        return TitleOutcome::Running;
    }
```

(f) `cancelLoading`. Replace the whole function (and its comment) with:

```cpp
/**
 * Abandons an Archipelago start and returns to the connection form with the entries kept and
 * a message saying why. The attempt is stopped so it cannot keep retrying behind the menu.
 */
void TitleScene::cancelLoading(LoadHold cause) {
    log::warn("Archipelago: connection did not complete; returning to the connection form");
    m_loadingTimer = 0;
    clearArchipelagoMode();
    archipelago::ArchipelagoClient::shutdownSession();
    m_glowHidden = false;
    m_idle = kIdleTicks;
    m_startMenu = false;
    m_quitConfirm = false;
    std::string_view message = kMessageNotStarted;
    if (cause == LoadHold::Cancelled) {
        message = kMessageCancelled;
    } else if (cause == LoadHold::Refused) {
        message = kMessageRefused;
    }
    m_connectMenu.open(m_lastConnection, std::string(message));
}
```

(g) `loadingText`. Add after `beginLoadingForTest`:

```cpp
std::string TitleScene::loadingText() const {
    const auto* const client = archipelago::ArchipelagoClient::current();
    if (m_lastConnection.has_value() && client != nullptr && client->archipelagoModeSelected()) {
        return connectingLabel(*m_lastConnection);
    }
    return std::string(text("title.loading"));
}
```

(h) `render`. Replace `drawGlowText(kTextCenterX, kTextY, text("title.loading"));` with `drawGlowText(kTextCenterX, kTextY, loadingText());`.

(i) The remaining draft references to `selectArchipelago`, which now takes the connection, are already in place from the draft. Check that the failure status string in the old draft ("Could not start the connection. Check the details.") no longer exists:

```powershell
Select-String -Path src\game\scenes\TitleScene.cpp -Pattern "Check the details|m_connectNotice"
```
Expected: no matches.

- [ ] **Step 5: Run the build, then the new tests**

```powershell
$o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
$o | Select-String -Pattern "error|FAILED" | Select-Object -First 10
"exit=$LASTEXITCODE"
```
Expected: `exit=0`. Then in its own command:

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[game][title][archipelago]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed|skipped" | Select-Object -Last 12
```
Expected at this point: the seven new tests pass, and exactly the three tests listed in Step 6 FAIL (they assert the old return-to-menu behavior). Any other failure is a bug in this task; fix it. If a new test fails only because the menu needs more `down` presses to reach Archipelago (the `OptionMenu` may skip disabled rows), adjust only the helper `chooseArchipelago`, not the product code.

- [ ] **Step 6: Replace the three confirmed-breaking assertions (user replied "I UNDERSTAND — this is a breaking change.")**

Touch ONLY these three test cases in `tests/game/scenes/TitleSceneArchipelagoTests.cpp`. Change nothing else in the file's other existing tests.

1. `"a refused connection returns to the title menu and clears the mode"` — rename to `"a refused connection returns to the connection form and clears the mode"`. Replace its final block:

```cpp
    CHECK(scene.startMenuOpen());
    CHECK(ticksToStart(scene, kHoldTicks) == kHoldTicks + 1);
```
with:

```cpp
    CHECK(scene.connectFormOpen());
    CHECK_FALSE(scene.startMenuOpen());
    CHECK(scene.connectForm().status() == TitleScene::kMessageRefused);
    CHECK(ticksToStart(scene, kHoldTicks) == kHoldTicks + 1);
```

2. `"a client that never started also returns to the title menu"` — rename to `"a client that never started also returns to the connection form"`. Replace `CHECK(scene.startMenuOpen());` with:

```cpp
    CHECK(scene.connectFormOpen());
    CHECK_FALSE(scene.startMenuOpen());
    CHECK(scene.connectForm().status() == TitleScene::kMessageNotStarted);
```

3. `"backing out while waiting cancels the Archipelago start"` — replace `CHECK(scene.startMenuOpen());` with:

```cpp
    CHECK(scene.connectFormOpen());
    CHECK_FALSE(scene.startMenuOpen());
    CHECK(scene.connectForm().status() == TitleScene::kMessageCancelled);
```

In each, the lines `CHECK_FALSE(scene.loading());` and `CHECK_FALSE(ArchipelagoClient::current()->archipelagoModeSelected());` stay as they are (mode cleared and loading stopped still hold).

- [ ] **Step 7: Run the title and Archipelago groups**

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[game][title][archipelago]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed|skipped" | Select-Object -Last 12
```
Expected: `All tests passed`, `exit=0`. Then, as separate commands:

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[title]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed" | Select-Object -Last 8
```
```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[archipelago]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed" | Select-Object -Last 8
```
Expected: `All tests passed` for both. If `[archipelago]` fails somewhere outside the title tests, isolate with `git stash push -- src tests` per `verification-reference.md` to see whether it is pre-existing.

- [ ] **Step 8: Commit**

```powershell
git add src/game/scenes/TitleScene.h src/game/scenes/TitleScene.cpp tests/game/scenes/TitleSceneArchipelagoTests.cpp
git commit -m "feat: ask for Archipelago server details before connecting" -m "Choosing Archipelago opens a form for address, port, player name and optional password. Connect starts Archipelago mode; the game proceeds only once the client is ready. A refused, unstartable or cancelled attempt stops the client and returns to the form with the entries kept and a message." -m "BREAKING TEST CHANGE (confirmed by the developer): three tests in TitleSceneArchipelagoTests.cpp now expect the connection form, not the Local/Netplay menu, after a refused, never-started or cancelled connection."
```

---

## Task 5: Application wiring check, docs, full verification

**Files:**
- Verify: `src/game/app/Gauntlet.cpp`
- Modify: `Doc/11-9-2026_archipelago-connection-screen/Spec.md`

- [ ] **Step 1: Confirm the `Gauntlet.cpp` wiring**

```powershell
git --no-pager diff HEAD -- src/game/app/Gauntlet.cpp
```
Expected diff, and nothing else:
- `updateTitle` calls `m_title.update(deltaSeconds, readSharedMenuInput(input(), m_config, m_title.typing()))`.
- The Escape-quits condition reads `!(m_title.isOpen() && (m_title.optionsOpen() || m_title.connectFormOpen()))`.

If it was already committed in an earlier step, `git --no-pager diff HEAD~3 -- src/game/app/Gauntlet.cpp` shows the same. Commit it (stage by name) if still uncommitted:

```powershell
git add src/game/app/Gauntlet.cpp
git commit -m "feat: route typing input to the Archipelago form and keep Escape from quitting"
```

- [ ] **Step 2: Update the spec with the decisions made since it was written**

In `Doc/11-9-2026_archipelago-connection-screen/Spec.md`:
- Section 5.5 message table: add the row "Address containing `:` or a scheme → Enter only the host name; put the port in the Port field". Change "Server refused" text intent to match `kMessageRefused`, and add the exact texts of the three failure messages.
- FR-009: add "or an address containing `:`".
- Section 20: move R1, R2, R3 from Recommendations to Confirmed decisions (D5 no connect timeout, D6 connecting message on the loading screen, D7 address row highlighted first). Add D8: the user confirmed the three title tests may be replaced.
- Assumption A4: replace with "Schemes (`ws://`, `wss://`) and ports typed into the address are rejected; the player is told to enter only the host name."
- Add to section 9 or 17: "The loading screen uses the title bitmap font, which has no `:`, `-`, `_`. Those characters are shown as `?` on the loading screen only (the form itself uses the system font and shows them correctly). The label reads `Connecting to <address>, port <port>...`, and addresses over 24 characters are cut."
- Section 17: replace the "may be changed only after..." sentence with "The developer confirmed the change; the PR/commit flags it."
- Section 21: replace both questions with "No known open questions."

- [ ] **Step 3: Format only the changed C++ lines**

Use the loop in `verification-reference.md` "Formatting", restricted to C++ sources (never `CMakeLists.txt`, §14):

```powershell
$cf = "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\Llvm\x64\bin\clang-format.exe"
foreach ($f in (git diff --name-only origin/feat/archipelago...HEAD -- src tests | Where-Object { $_ -match '\.(cpp|h)$' })) {
  & $cf --dry-run $f 2>&1 | Select-String "ArchipelagoConnectMenu|MenuInput|TitleScene|Gauntlet.cpp" | Select-Object -First 3
}
```
For the new files (`ArchipelagoConnectMenu.*`, `ArchipelagoConnectMenuTests.cpp`) run `& $cf -i <file>` (whole file). For modified existing files format only the lines you changed using the loop from the reference. Rebuild afterwards (Step 4).

- [ ] **Step 4: Full verification builds and runs**

```powershell
$o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
$o | Select-String -Pattern "error|FAILED" | Select-Object -First 10
"exit=$LASTEXITCODE"
```
Expected `exit=0`. Then each in its own command: `"[game][title][archipelago]"`, `"[title]"`, `"[menu]"`, `"[archipelago]"`. Expected: `All tests passed` for every tag. Netplay screen tests must still pass:

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[netplay-menu]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed" | Select-Object -Last 4
```
(Local/Netplay start behavior is unchanged: the three `kMenuLocal`/`kMenuNetplay` branches were not edited; existing test "choosing Local is never held" covers it.)

- [ ] **Step 5: Lint**

```powershell
$env:CLANG_TIDY = "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\Llvm\x64\bin\clang-tidy.exe"
python scripts/lint.py --changed origin/main --quick --profile fast
"exit=$LASTEXITCODE"
```
Expected `exit=0`. See `verification-reference.md` "Lint" if `compile_commands.json` is missing. Fix findings in the files from this plan only.

- [ ] **Step 6: Password-in-logs check (AC12)**

```powershell
Select-String -Path src\game\scenes\TitleScene.cpp,src\game\menu\ArchipelagoConnectMenu.cpp,src\game\app\Gauntlet.cpp -Pattern "log::.*password"
```
Expected: no matches. The only `log::` in the connect path (`selectArchipelago`) prints `connection.serverUrl()` and `connection.playerName` only. Note: `ArchipelagoClient::init` logs `serverUrl` and never the password (already true: it logs game name and server only).

- [ ] **Step 7: Manual end-to-end (AC4, AC13, AC15) — requires a person at the keyboard**

Launch the game with the normal command for this repo (the developer runs it; do not start a long-running process from the agent). Then:
1. Title → Start → Archipelago. The form appears, nothing connects (check the log has no "Connecting to" line yet), the address row is highlighted.
2. Select Player name, type letters including `w`, `a`, `s`, `d`. The menu does not move; the text appears. Press Backspace: one character erased. Press Enter: editing ends.
3. Select Password, type `abc`: shows `***`.
4. Press Escape on the form (not editing): returns to the Local / Netplay / Archipelago menu with Archipelago highlighted; the game does not quit. Reopen: the entries are still there.
5. Connect with no server running: the loading screen shows `Connecting to localhost, port 38281...` and stays. Press Back: the form returns with "Connection cancelled." and the entries intact.
6. Connect to a running Archipelago server with a wrong player name: form returns with the refused message. Fix the name, Connect: the game proceeds to play.
7. Check the log: no line contains the password.
Record the result of each step in the commit/PR description.

- [ ] **Step 8: Commit the spec update**

```powershell
git add Doc/11-9-2026_archipelago-connection-screen/intent.md Doc/11-9-2026_archipelago-connection-screen/Spec.md Doc/11-9-2026_archipelago-connection-screen/2026-11-09-archipelago-connection-screen-plan.md
git commit -m "docs: add Archipelago connection screen intent, spec and plan"
```
(Do not stage `Doc/verification-reference.md` or `docs/feature-discovery/*`; they are unrelated changes.) If any command in this task taught you something new about the build or test tools, add it to `Doc/verification-reference.md` as a numbered item and commit that file separately.

---

## Self-review against the spec

| Spec item | Where covered |
|-|-|
| FR-001, AC1 (form first, no connection) | Task 4 test "choosing Archipelago opens the connection form and connects to nothing" |
| FR-002, FR-003, AC2 (entries, defaults) | Task 1 Step 5 (draft form tests), Task 4 first test |
| FR-004 to FR-007, AC3 (field rules) | Draft form tests (Task 1 Step 5) |
| FR-008, FR-009, AC5 (trim, validation) | Draft form tests; Task 2 colon rule; Task 4 "unusable entry" test |
| FR-010, AC6 (Connect starts mode and connection) | Task 4 "Connect hands the entries to the client" |
| FR-011, AC9 (old client stopped, new entries used) | `selectArchipelago` shuts down an initialised client before init (draft); `cancelLoading` calls `shutdownSession`; Task 4 "next Connect uses the edited entries" (seam level); real client level is Task 5 Step 7 |
| FR-012, AC7 (hold until ready) | Task 4 same test (Connecting holds, Ready starts); existing hold tests unchanged |
| FR-013, FR-014, AC8 (cancel/refuse/not-started → form, entries kept, message) | Task 4 Step 6 (three replaced tests) + "cannot start" test |
| FR-015, AC10 (Back) | Task 4 "Back on the form returns to the mode choice" |
| FR-016, AC14 (Local/Netplay never keep mode) | Existing test "choosing Local is never held"; branches unedited |
| FR-017 (memory only) | Entries are `TitleScene` members; no file write added (Task 5 Step 6 search) |
| FR-018, AC12 (password not logged) | Task 5 Step 6 |
| FR-019, AC13 (typing mode, Escape) | Task 3 test; Task 5 Step 1 wiring; Task 5 Step 7 manual |
| FR-020 (keyboard/controller/mouse) | Draft form navigation; Task 5 Step 7 manual (mouse is manual only) |
| AC4 (password masked) | Draft form render test; Task 5 Step 7 manual |
| R2 loading message | Task 2 label + Task 4 `loadingText` test |
| AC11 (reopen restores) | Draft form test "Back leaves the form and reopening restores earlier values" |

Known gaps stated honestly: mouse interaction and the real network connection are covered only by the manual run in Task 5 Step 7. The real `selectArchipelago` path (shutting down a stale client and calling the Archipelago library) has no automated test because it opens a socket; the connector seam covers everything up to that call.
