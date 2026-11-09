# Floor Location Check for Gold/Keys Pickups Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** A floor location (runestone, gargoyle key, legend, barrel contents) swapped to Gold or a Key/Key Ring reports its Archipelago location check when the pickup is taken.

**Architecture:** `PartyPickups::take` sends Gold/Keys down `takeCurrency` and returns before the existing `checkLevelLocation` call. The fix reports the location in that branch too, only when the currency pickup was accepted and actually taken, through one small shared helper used by both branches. The resolver, toggles, seed validity, dedupe and trace-level logging in `checkLevelLocation` / `ArchipelagoClient::checkLocation` are unchanged.

**Tech Stack:** C++ (CMake, Ninja, Catch2). Source spec: `Spec.md` in this folder. Build and test commands: `Doc/verification-reference.md`.

---

## Ground rules

- Run every build and test through `python scripts/devenv.py -- ...` and read `"exit=$LASTEXITCODE"`, never the wrapper's own exit code (verification-reference §1, §10).
- Do not edit, delete, skip, or weaken any existing test (AGENTS.md "Existing tests are the API contract"). This plan only adds tests.
- Do not run the known crashing case `PlaySceneLocalRewindTests.cpp` level `G2`.
- Commits are made only when the user asks. `AGENTS.md` requires a `Jira:` line in the commit body; `verification-reference.md` says this branch has no Jira requirement unless the user says so. Ask the user which applies before the first commit.
- Stage files by name. Never `git add .`. Never run clang-format over `CMakeLists.txt`.

## Facts the engineer needs

- `src/game/party/PartyPickups.cpp`, `PartyPickups::take` (about line 357 onward) has two branches. The first handles `ItemKind::Gold` and `ItemKind::Keys` through `takeCurrency` and returns `.left`. The second (everything else) calls `checkLevelLocation(world.ref().directoryName(), instance)` right after `judgePickup` succeeds.
- `takeCurrency` returns a `PickupDecision { bool accepted = true; std::optional<s32> left; }` (`src/game/level/PlacedItems.h`). A refused pickup returns `{}` (`left` empty). A publisher failure returns `{.accepted = false}`. A taken pickup returns `{.left = taking.left}`, so `left` holds a value (0 when all taken, more when partly taken). So **taken means `accepted && left.has_value()`**.
- `checkLevelLocation` is declared in `src/game/level/ArchipelagoLocationChecks.h`. It is a no-op without an Archipelago client, a known location, or the type toggle. `ArchipelagoClient::checkLocation` additionally requires `connectState()==Ready`, a valid location, and dedupes per session. The send logs at `trace` level (kept as is).
- Item names in the seed map as: `"Key Ring"` -> `KEYRING` (a Keys pickup of 3), `"Key"` -> `KEY`, `"Gold"` -> `TREAS_GOLD`, `"Apple"` -> `APPLE`.
- Town - Fields (`LEVELG1`): runestone is location 62 / instance 466; gargoyle key is location 64 / instance 465. Town - Cemetary (`LEVELG3`): legend is location 1077 / instance 441.
- Existing fixtures to copy from: `RunestoneG1` and `GargoyleKeyG1` in `tests/game/level/ArchipelagoLevelWorldTests.cpp`, and the theft test in `tests/game/party/PartyPickupsTests.cpp` (around line 929) for building `PartyPickups::Services` and calling `collect`.
- Barrel contents are dropped as placed items and are taken through the same `take` function, so the shared fix covers them. There is no new barrel test in this plan; Task 5 asks for a manual check.

## File structure

| File | Change | Responsibility |
|-|-|-|
| `src/game/party/PartyPickups.cpp` | Modify | Add `reportTakenLocation` helper; call it from both `take` branches |
| `tests/game/scenes/PartyPickupsArchipelagoTests.cpp` | Modify (append) | New pickup-level tests; already registered in `tests/CMakeLists.txt` |
| `tests/engine/archipelago/ArchipelagoLocationCheckTests.cpp` | Modify (append) | Data test for all 13 runestone locations |

No new files, no CMake edits.

---

### Task 1: Write the failing pickup-level tests (reproduce the bug)

**Files:**
- Modify: `tests/game/scenes/PartyPickupsArchipelagoTests.cpp` (append before the closing `} // namespace`)

- [ ] **Step 1: Add the includes the new tests need**

At the top of the file, with the other includes, add any that are missing from this list (the file already includes `<array>`, `<cstdint>`, `<filesystem>`, `<string>`, `<string_view>`, `<vector>`, `LevelCatalog.h`, `PartyPickups.h`, `FakeRenderDevice.h`, `TestSupport.h`):

```cpp
#include "game/level/LevelWorld.h"
#include "game/level/PlacedItems.h"
```

- [ ] **Step 2: Add the fixture and tests**

Append inside the anonymous namespace, after the last existing `TEST_CASE`:

```cpp
/** The real LEVELG1 or LEVELG3 loaded in Archipelago mode with one floor location assigned
 * @p item. Records every location check the game sends. Skips without the game data. */
struct FloorLocation {
    ArchipelagoClient client;
    test::FakeRenderDevice device;
    LevelWorld world;
    std::vector<int64_t> sent;

    FloorLocation(std::string_view level, int64_t locationId, std::string_view item,
                  std::string_view toggleKey = {}, bool connected = true) {
        const auto root = test::assetOrSkip("LEVELS/LEVELG1/WORLDS.PS2")
                              .parent_path()
                              .parent_path()
                              .parent_path();
        ArchipelagoClient::resetSessionForTest();
        client.markActive();
        client.setArchipelagoModeSelected(true);
        client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
        if (connected) {
            client.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready);
        }
        if (!toggleKey.empty()) {
            ArchipelagoClient::ingestSlotOptionForTest(toggleKey, "true");
        }
        ArchipelagoClient::ingestValidLocationsForTest("[" + std::to_string(locationId) + "]");
        client.cacheAssignmentForTest(locationId, std::string(item));
        client.setSendObserverForTest([this](int64_t id) { sent.push_back(id); });
        LevelCatalog catalog;
        REQUIRE(catalog.load(root));
        REQUIRE(world.load(device, root, *catalog.byName(level)));
    }
    ~FloorLocation() { ArchipelagoClient::resetSessionForTest(); }
    FloorLocation(const FloorLocation&) = delete;
    FloorLocation& operator=(const FloorLocation&) = delete;

    /** The placed pickup standing for layout instance @p instance. */
    usize pickupOf(s32 instance) const {
        const PlacedItems& placed = world.placedItems();
        for (usize i = 0; i < placed.size(); ++i) {
            if (placed.item(i).instance == instance) {
                return i;
            }
        }
        FAIL("no placed pickup for layout instance " << instance);
        return placed.size();
    }

    /** One character carrying @p keys keys stands on placed pickup @p item; the party collects.
     * Returns whether the pickup was taken. */
    bool collectAt(usize item, s32 keys = 0) {
        std::array<PlayerRuntime, 1> players;
        players[0].actor.spawn(0, {}, nullptr, world.placedItems().item(item).position, 0);
        players[0].actor.save().progress().inventory.keys = keys;
        LevelFixtures fixtures;
        PartyHud hud;
        LevelSoundscape audio;
        const ClassDataSet classes;
        const PartyPickups::Services services{.world = world,
                                              .fixtures = fixtures,
                                              .hud = hud,
                                              .audio = audio,
                                              .classes = classes,
                                              .sounds = nullptr,
                                              .help = {},
                                              .openMessage = {},
                                              .challengeCoin = {}};
        PartyPickups pickups;
        pickups.collect(device, players, services);
        return world.placedItems().item(item).taken;
    }
};

constexpr s32 kFieldsRunestone = 466;
constexpr s32 kFieldsGargoyleKey = 465;
constexpr s32 kCemetaryLegend = 441;

TEST_CASE("a runestone location swapped to a Key Ring reports its check when taken",
          "[pickups][archipelago][location-check][runestone][assets]") {
    FloorLocation g1("G1", 62, "Key Ring");
    const usize item = g1.pickupOf(kFieldsRunestone);
    REQUIRE(g1.world.placedItems().item(item).name == "KEYRING");
    CHECK(g1.sent.empty()); // lying on the floor reports nothing
    CHECK(g1.collectAt(item));
    CHECK(g1.sent == std::vector<int64_t>{62});
}

TEST_CASE("a runestone location swapped to Gold reports its check when taken",
          "[pickups][archipelago][location-check][runestone][assets]") {
    FloorLocation g1("G1", 62, "Gold");
    const usize item = g1.pickupOf(kFieldsRunestone);
    REQUIRE(g1.world.placedItems().item(item).name == "TREAS_GOLD");
    CHECK(g1.collectAt(item));
    CHECK(g1.sent == std::vector<int64_t>{62});
}

TEST_CASE("a runestone location swapped to an ordinary item still reports exactly once",
          "[pickups][archipelago][location-check][runestone][assets]") {
    FloorLocation g1("G1", 62, "Apple");
    const usize item = g1.pickupOf(kFieldsRunestone);
    CHECK(g1.collectAt(item));
    CHECK(g1.sent == std::vector<int64_t>{62});
}

TEST_CASE("a Key Ring location that is refused reports nothing until it is taken",
          "[pickups][archipelago][location-check][runestone][assets]") {
    FloorLocation g1("G1", 62, "Key Ring");
    const usize item = g1.pickupOf(kFieldsRunestone);
    CHECK_FALSE(g1.collectAt(item, /*keys=*/9)); // a full ring of keys cannot take more
    CHECK(g1.sent.empty());
    CHECK(g1.collectAt(item, /*keys=*/0));
    CHECK(g1.sent == std::vector<int64_t>{62});
}

TEST_CASE("a Key Ring location taken while not connected still gives the item and sends nothing",
          "[pickups][archipelago][location-check][runestone][assets]") {
    FloorLocation g1("G1", 62, "Key Ring", {}, /*connected=*/false);
    const usize item = g1.pickupOf(kFieldsRunestone);
    CHECK(g1.collectAt(item));
    CHECK(g1.sent.empty());
}

TEST_CASE("a gargoyle key location swapped to a Key Ring reports its check when taken",
          "[pickups][archipelago][location-check][gargoyle][assets]") {
    FloorLocation g1("G1", 64, "Key Ring", ArchipelagoClient::kGargoyleKeyRandomizationKey);
    const usize item = g1.pickupOf(kFieldsGargoyleKey);
    REQUIRE(g1.world.placedItems().item(item).name == "KEYRING");
    CHECK(g1.collectAt(item));
    CHECK(g1.sent == std::vector<int64_t>{64});
}

TEST_CASE("a legend location swapped to a Key Ring reports its check when taken",
          "[pickups][archipelago][location-check][legend][assets]") {
    FloorLocation g3("G3", 1077, "Key Ring", ArchipelagoClient::kLegendRandomizationKey);
    const usize item = g3.pickupOf(kCemetaryLegend);
    REQUIRE(g3.world.placedItems().item(item).name == "KEYRING");
    CHECK(g3.collectAt(item));
    CHECK(g3.sent == std::vector<int64_t>{1077});
}

TEST_CASE("ordinary floor gold that is not a location reports nothing",
          "[pickups][archipelago][location-check][assets]") {
    FloorLocation g1("G1", 62, "Key Ring");
    const auto& records = g1.world.layout().itemInfos();
    const auto record = std::ranges::find_if(records, [](const ItemInfo& info) {
        return info.type == ItemInfo::kPowerup && info.name == "TREAS_GOLD";
    });
    REQUIRE(record != records.end());
    const Vec3 spot{10.7f, 10.2f, -60.5f};
    REQUIRE(g1.world.placeItemRecord(
        g1.device, static_cast<s32>(std::distance(records.begin(), record)), spot, 10));
    const usize item = g1.world.placedItems().size() - 1;
    CHECK(g1.collectAt(item));
    CHECK(g1.sent.empty());
}
```

- [ ] **Step 3: Build the tests target**

Run (from the repository root):

```powershell
$o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
$o | Select-String -Pattern "error|FAILED" | Select-Object -First 30
$o | Select-Object -Last 2
"exit=$LASTEXITCODE"
```

Expected: `exit=0` and `Linking CXX executable bin\tests.exe`. If a name does not compile (`PlacedItems::Item::position`, `ItemInfo::kPowerup`, `setOwnSlotForTest`, `ingestSlotOptionForTest` signature), fix the test to match the real declaration; do not change production code for this step.

- [ ] **Step 4: Run the new tests and confirm they fail for the right reason**

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[location-check]" 2>&1
"exit=$LASTEXITCODE"
$o | Select-String "FAILED|passed|failed|skipped"
```

Expected (the red state):
- Fail: Key Ring runestone, Gold runestone, refused-then-taken, gargoyle key, legend. Each ends with `sent` empty where `{62}` / `{64}` / `{1077}` was expected.
- Pass: the Apple runestone, not-connected, and ordinary-gold tests.
- A skipped result means the game data was not found; stop and fix the asset lookup before going on (verification-reference §8).

If the Key Ring runestone test does **not** fail, the root cause in the spec is wrong. Stop and report to the user instead of continuing.

- [ ] **Step 5: Commit (only when the user asks)**

```powershell
git add tests/game/scenes/PartyPickupsArchipelagoTests.cpp
git commit -m "test: reproduce missing location check for Gold/Keys floor pickups"
```

---

### Task 2: Report the location from the Gold/Keys branch

**Files:**
- Modify: `src/game/party/PartyPickups.cpp` (the `take` function, about lines 357-420)

- [ ] **Step 1: Add the shared helper**

Immediately above `std::optional<s32> PartyPickups::take(` (and its leading doc comment), add. If the file already has an anonymous namespace nearby, put it inside that one; otherwise add this block:

```cpp
namespace {

/** Reports the floor location a taken pickup stands for (barrel contents, runestone, legend,
 * gargoyle key). checkLevelLocation enforces the per-type toggle, seed validity and once-only
 * dedupe, so a pickup that is not a location, or whose toggle is off, sends nothing. */
void reportTakenLocation(const LevelWorld& world, const Pickup& pickup) {
    checkLevelLocation(world.ref().directoryName(),
                       static_cast<int64_t>(world.placedItems().item(pickup.item).instance));
}

} // namespace
```

Check that `Pickup` and `LevelWorld` are visible at that point (they are used by `take` below it).

- [ ] **Step 2: Use the helper in the generic branch**

Replace this block in `take`:

```cpp
    // Report the floor location once the pickup is actually taken (barrel contents, runestone,
    // legend, gargoyle key). checkLevelLocation enforces the per-type toggle, seed validity, and
    // once-only dedupe, so a non-location or toggle-off pickup sends nothing.
    checkLevelLocation(world.ref().directoryName(),
                       static_cast<int64_t>(world.placedItems().item(pickup.item).instance));
```

with:

```cpp
    reportTakenLocation(world, pickup);
```

- [ ] **Step 3: Report from the currency branch**

In the `if (pickup.subtype == static_cast<s32>(ItemKind::Gold) || ...Keys)` block, change the start of the statement from

```cpp
        return takeCurrency(pickup, players, services.world, services.fixtures, services.classes,
```

to

```cpp
        const PickupDecision decision =
            takeCurrency(pickup, players, services.world, services.fixtures, services.classes,
```

(keep the lambda body exactly as it is), and change its ending from

```cpp
                            })
            .left;
    }
```

to

```cpp
                            });
        // Taken means accepted with a remainder recorded: a refused pickup leaves `left`
        // empty and a failed publish is not accepted, so neither reports.
        if (decision.accepted && decision.left.has_value()) {
            reportTakenLocation(services.world, pickup);
        }
        return decision.left;
    }
```

Do not change anything else in the branch. Re-indent the lambda only as `clang-format` requires (Task 4).

- [ ] **Step 4: Build**

Same build command as Task 1 Step 3. Expected: `exit=0`.

- [ ] **Step 5: Run the new tests and confirm they pass**

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[location-check]" 2>&1
"exit=$LASTEXITCODE"
$o | Select-String "FAILED|passed|failed|skipped"
```

Expected: `All tests passed`, `exit=0`.

- [ ] **Step 6: Run the neighbouring suites for regressions**

Run each in its own command (verification-reference §11):

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[pickups]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed" | Select-Object -Last 5
```

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[archipelago]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed" | Select-Object -Last 5
```

Expected: no failures. A failure in an existing test is a regression in this change: stop, do not edit that test, and tell the user.

- [ ] **Step 7: Commit (only when the user asks)**

```powershell
git add src/game/party/PartyPickups.cpp
git commit -m "fix: report location checks for Gold and Keys floor pickups"
```

---

### Task 3: Cover all 13 runestone locations

**Files:**
- Modify: `tests/engine/archipelago/ArchipelagoLocationCheckTests.cpp` (append; no new includes are needed beyond what the chest tests at lines ~148-178 already use)

- [ ] **Step 1: Add the data-driven test**

Append, matching the setup of the existing "checkLevelLocation sends a chest location..." test in the same file (reset session, client active, mode selected, connect state Ready, valid ids, send observer). Use this body:

```cpp
TEST_CASE("checkLevelLocation sends each of the 13 runestone locations",
          "[archipelago][location-check][runestone]") {
    struct Row {
        const char* level;
        int64_t instance;
        int64_t id;
    };
    const auto row = GENERATE(
        Row{"LEVELG1", 466, 62}, Row{"LEVELG4", 453, 1565}, Row{"LEVELB1", 97, 2520},
        Row{"LEVELA3", 251, 7050}, Row{"LEVELK3", 475, 9090}, Row{"LEVELK1", 192, 10129},
        Row{"LEVELD2", 347, 11571}, Row{"LEVELC1", 429, 13574}, Row{"LEVELI2", 505, 16604},
        Row{"LEVELI3", 596, 17095}, Row{"LEVELJ6", 609, 20116}, Row{"LEVELJ4", 439, 20566},
        Row{"LEVELH3", 545, 24588});
    CAPTURE(row.level, row.instance, row.id);

    gdl::archipelago::ArchipelagoClient::resetSessionForTest();
    gdl::archipelago::ArchipelagoClient client;
    client.markActive();
    client.setArchipelagoModeSelected(true);
    client.setConnectStateForTest(gdl::archipelago::ArchipelagoClient::ConnectState::Ready);
    gdl::archipelago::ArchipelagoClient::ingestValidLocationsForTest(
        "[" + std::to_string(row.id) + "]");
    std::vector<int64_t> sent;
    client.setSendObserverForTest([&](int64_t id) { sent.push_back(id); });

    gdl::game::checkLevelLocation(row.level, row.instance);
    CHECK(sent == std::vector<int64_t>{row.id});
    gdl::game::checkLevelLocation(row.level, row.instance); // once only
    CHECK(sent == std::vector<int64_t>{row.id});
    gdl::archipelago::ArchipelagoClient::resetSessionForTest();
}
```

If the file does not already include `<catch2/generators/catch_generators.hpp>`, add it. Runestones have no type toggle, so no slot option is set.

- [ ] **Step 2: Build and run**

Build as in Task 1 Step 3, then:

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[location-check][runestone]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed"
```

Expected: `All tests passed`. This test passes without the fix because the resolver was never broken; it guards the 13 ids and instances against table drift.

- [ ] **Step 3: Commit (only when the user asks)**

```powershell
git add tests/engine/archipelago/ArchipelagoLocationCheckTests.cpp
git commit -m "test: cover every runestone location in the location check resolver"
```

---

### Task 4: Format, lint, and full checks

**Files:** the three files above.

- [ ] **Step 1: Format only changed lines of C++ sources**

Use the loop in `Doc/verification-reference.md` ("Formatting"), restricted to `*.cpp` and `*.h` (never `CMakeLists.txt`):

```powershell
$cf = "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\Llvm\x64\bin\clang-format.exe"
foreach ($f in (git diff --name-only -- src tests | Where-Object { $_ -match '\.(cpp|h)$' })) {
  $r = @()
  foreach ($l in (git diff -U0 -- $f)) {
    if ($l -match '^@@ -\d+(?:,\d+)? \+(\d+)(?:,(\d+))? @@') {
      $s = [int]$Matches[1]; $c = if ($Matches[2]) { [int]$Matches[2] } else { 1 }
      if ($c -gt 0) { $r += "--lines=$s`:$($s + $c - 1)" }
    }
  }
  if ($r.Count) { & $cf -i @r $f }
}
git --no-pager diff --stat
```

Expected: only the three files above changed.

- [ ] **Step 2: Lint**

```powershell
$env:CLANG_TIDY = "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\Llvm\x64\bin\clang-tidy.exe"
python scripts/lint.py --changed origin/main --quick --profile fast
"exit=$LASTEXITCODE"
```

Expected: `exit=0`. Fix any finding in the new code (for example the helper or test fixture). Do not add suppressions without a reason.

- [ ] **Step 3: Rebuild and rerun the final suites**

Rebuild, then run `"[location-check]"`, `"[pickups]"`, and `"[archipelago]"` as separate commands. Expected: all pass. The one allowed failure anywhere is the known `PlaySceneLocalRewindTests.cpp` G2 crash, and only if you ran that suite.

- [ ] **Step 4: Commit any formatting changes (only when the user asks)**

---

### Task 5: Manual verification, QA review, and hand-off

- [ ] **Step 1: Manual check in the game (AC-10)**

Run the game with trace logging, connected to an Archipelago server whose seed puts a Key Ring on Town - Fields Runestone. Pick it up.
- Expected local log line: `Archipelago: Sent location check for location 62` (trace level).
- Expected server log: the received check for location 62.
- Barrel contents are not covered by an automated test. If a seed puts Gold or Keys in a barrel, smash it and pick up the contents. Expect the same two log lines for that barrel's location id. Report the result.

- [ ] **Step 2: Independent QA review**

Before any PR, run the `qa-review` skill as `AGENTS.md` requires, giving the reviewer: the acceptance criteria in `Spec.md` section 18, `git diff origin/HEAD...HEAD`, and the test files above. Resolve every critical or high finding or record accepted risk in writing.

- [ ] **Step 3: Update documentation**

No product docs change. Tick the steps in this plan. If any command in `Doc/verification-reference.md` failed and you found a fix, add it there.

- [ ] **Step 4: Open the PR (only when the user asks)**

Use `gh pr create --fill`. Describe the root cause, the fix, the tests added, and the QA review counts.

---

## Self-review against `Spec.md`

| Spec item | Covered by |
|-|-|
| FR-001, AC-1, AC-2 (Key Ring and Gold runestone) | Task 1 tests 1-2, fix in Task 2 |
| FR-002, AC-5 (report only when taken) | Task 1 refused test; `accepted && left.has_value()` in Task 2 Step 3 |
| FR-003, AC-6 (same resolver, dedupe) | Reuses `checkLevelLocation`; dedupe asserted in Task 3 |
| FR-004, AC-3 (other item types still report once) | Task 1 Apple test |
| FR-005, AC-4 (non-location gold) | Task 1 ordinary-gold test |
| FR-006, AC-11 (all 13 runestones) | Task 3 |
| FR-007, AC-8 (pickup effects unchanged) | Branch body untouched; tests assert the pickup is taken; `[pickups]` suite in Task 2 Step 6 |
| FR-008 (trace-level log unchanged) | No logging changes; Task 5 Step 1 |
| AC-7 (not connected) | Task 1 not-connected test |
| AC-9 (chest checks unchanged) | `[archipelago]` suite in Task 2 Step 6 |
| AC-10 (manual) | Task 5 Step 1 |
| Gargoyle key, legend (decision: fix all affected types) | Task 1 gargoyle and legend tests; barrel by manual check |
| Speculative evaluation (spec section 7) | The new call sits in `take`, the same place as the existing generic call, so it runs on exactly the passes the existing check does. No new rewind handling is added. |
