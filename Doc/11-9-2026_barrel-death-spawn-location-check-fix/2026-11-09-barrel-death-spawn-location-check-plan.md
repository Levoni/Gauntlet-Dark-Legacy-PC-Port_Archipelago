# Barrel Death Spawn Location Check Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use subagent-driven-development (recommended) to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** A location barrel that lets Death out reports its Archipelago location check when it breaks, while barrels that drop a pickup keep reporting only when the pickup is taken.

**Architecture:** `LevelFixtures::releaseBarrelContents` already tells "an enemy came out" (the `releaseEnemy` callback returned true, no placed item added) from "a pickup was placed" (`Breakables::noteReleased`, reported later by `checkTakenPickupLocation`). The enemy branch currently does nothing. A new small function in `ArchipelagoLocationChecks` reports the barrel's location with `obtained = false` (Death is not the seed's item, so the server's echo must still be applied). `releaseBarrelContents` calls it for the enemy branch only.

**Tech Stack:** C++ (CMake, Ninja, MSVC), Catch2. Spec: `Spec.md` in this folder. Intent: `intent.md`.

---

## Before you start

Read `Doc/verification-reference.md`. The commands below already apply it. Key points:

- Run every command from the repo root `c:\Users\levon\Documents\Repos\Gauntlet-Dark-Legacy-PC-Port`.
- Build only through `python scripts/devenv.py -- ...`. The test binary is `build\windows-ninja-debug\bin\tests.exe`.
- Ignore the `execute_pwsh` wrapper's "Exit Code". Always end a command with `"exit=$LASTEXITCODE"` and read that plus the Catch2 summary.
- Run one test tag per command. Use `-r compact`-style filtering with `Select-String`.
- Never run clang-format over `CMakeLists.txt`. This plan does not touch it (both test files are already registered).
- Existing tests are the API contract. Do not edit, skip, or weaken any. This plan only adds tests.
- Commit on branch `feat/archipelago`. Stage files by name, never `git add .`. Every commit body needs `Jira: <key>`; ask the user for the key before the first commit and reuse it.

### Build command (reuse in every task)

```powershell
$o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
$o | Select-String -Pattern "error|FAILED|LNK" | Select-Object -First 30
$o | Select-Object -Last 2
"exit=$LASTEXITCODE"
```

Green: last lines include `Linking CXX executable bin\tests.exe` and `exit=0`.

### Test command (reuse with a different tag)

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "TAG" 2>&1
"exit=$LASTEXITCODE"
$o | Select-String "FAILED|passed|failed" | Select-Object -Last 10
```

## Acceptance criteria to test mapping

| Spec acceptance criterion | Test | Task |
|-|-|-|
| Death barrel sends its check exactly once, item not marked as given (echo still applied) | `a barrel that lets Death out reports its location and leaves the echo to arrive` | 1 |
| Not sent when randomization off / not a valid location / not connected | `a barrel that lets Death out sends nothing when ...` (three cases) | 1 |
| Non-location barrel sends nothing | `a barrel that lets Death out and is not a location sends nothing` | 1 |
| Plain / non-holding barrel sends nothing | `a barrel that holds nothing never reports when it breaks` | 1 |
| Whole path: break a location barrel, Death comes out, one check sent, no pickup placed | `breaking a location barrel that lets Death out sends its check once` | 2 |
| Pickup barrel sends nothing on break, sends when taken | existing `a broken barrel's item reports the barrel's location when taken` and `... left lying reports nothing` (unchanged, rerun) | 2 |
| Barrel Death with randomization off / disconnected in the real fixture | two cases next to the test above | 2 |
| Docs match behavior | grep check | 3 |

Not automated: the server shows the location checked (spec acceptance, last item). Verify manually against a local Archipelago server after merge.

## File structure

| File | Change |
|-|-|
| `src/game/level/ArchipelagoLocationChecks.h` | Declare `checkBarrelEnemyRelease` |
| `src/game/level/ArchipelagoLocationChecks.cpp` | Define `checkBarrelEnemyRelease` |
| `src/game/level/LevelFixtures.cpp` | Call it from the enemy branch of `releaseBarrelContents` |
| `tests/game/level/ArchipelagoTakenPickupTests.cpp` | Asset-free tests for the new function (reuses `Session`, `OneBarrel`) |
| `tests/game/scenes/ArchipelagoBarrelCheckTests.cpp` | Real-level tests through `strikeBarrel` (reuses `BarrelDrop`) |
| `Doc/11-9-2026_barrel-location-check-fix/Spec.md` | Note the Death exception to non-goal "reporting a barrel when it breaks" |

No `CMakeLists.txt` change: both test files are already registered.

---

### Task 1: Report function with asset-free tests

**Files:**

- Modify: `src/game/level/ArchipelagoLocationChecks.h`
- Modify: `src/game/level/ArchipelagoLocationChecks.cpp`
- Test: `tests/game/level/ArchipelagoTakenPickupTests.cpp`

- [ ] **Step 1: Write the failing tests**

Append to the end of `tests/game/level/ArchipelagoTakenPickupTests.cpp` (after the last existing `TEST_CASE`, outside the anonymous namespace like the others). `Session`, `OneBarrel`, `kBarrelLocation`, `kAppleItem` already exist in that file; the barrel is at roster index 0 and `Session` caches an Apple for location 29.

```cpp
TEST_CASE("a barrel that lets Death out reports its location and leaves the echo to arrive",
          "[archipelago][barrel][death-release][receipts]") {
    Session s;
    Session::barrelsOn();
    OneBarrel level("death-reports");
    checkBarrelEnemyRelease("LEVELG1", level.barrels, 0);
    CHECK(s.sent == std::vector<int64_t>{kBarrelLocation});
    ArchipelagoClient::ingestItemReceivedForTest(kAppleItem); // the server's echo
    CHECK(s.pending() == std::vector<int64_t>{kAppleItem});   // Death was not the item: it arrives
}

TEST_CASE("a barrel that lets Death out is reported once however often it is asked",
          "[archipelago][barrel][death-release]") {
    Session s;
    Session::barrelsOn();
    OneBarrel level("death-once");
    checkBarrelEnemyRelease("LEVELG1", level.barrels, 0);
    checkBarrelEnemyRelease("LEVELG1", level.barrels, 0);
    CHECK(s.sent == std::vector<int64_t>{kBarrelLocation});
}

TEST_CASE("a barrel that lets Death out sends nothing with barrel randomization off or invalid",
          "[archipelago][barrel][death-release]") {
    Session s;
    const auto value = GENERATE(as<std::string_view>{}, "", "false", "0", "maybe", "[1]");
    if (!value.empty()) {
        Session::barrelsOn(value);
    }
    OneBarrel level("death-off");
    checkBarrelEnemyRelease("LEVELG1", level.barrels, 0);
    CHECK(s.sent.empty());
}

TEST_CASE("a barrel that lets Death out sends nothing when the location is not in the seed",
          "[archipelago][barrel][death-release]") {
    Session s;
    Session::barrelsOn();
    ArchipelagoClient::ingestValidLocationsForTest("[62]");
    OneBarrel level("death-unlisted");
    checkBarrelEnemyRelease("LEVELG1", level.barrels, 0);
    CHECK(s.sent.empty());
}

TEST_CASE("a barrel that lets Death out sends nothing before the connection is ready",
          "[archipelago][barrel][death-release]") {
    Session s(/*ready=*/false);
    Session::barrelsOn();
    OneBarrel level("death-offline");
    checkBarrelEnemyRelease("LEVELG1", level.barrels, 0);
    CHECK(s.sent.empty());
}

TEST_CASE("a barrel that lets Death out and is not a location sends nothing",
          "[archipelago][barrel][death-release]") {
    Session s;
    Session::barrelsOn();
    OneBarrel level("death-not-a-location");
    checkBarrelEnemyRelease("LEVELX9", level.barrels, 0); // no such level in the seed
    CHECK(s.sent.empty());
}

TEST_CASE("an out-of-range barrel index reports nothing",
          "[archipelago][barrel][death-release]") {
    Session s;
    Session::barrelsOn();
    OneBarrel level("death-range");
    checkBarrelEnemyRelease("LEVELG1", level.barrels, 7);
    CHECK(s.sent.empty());
}
```

- [ ] **Step 2: Declare the function so the tests compile**

In `src/game/level/ArchipelagoLocationChecks.h`, add after the `checkTakenPickupLocation` declaration (before the closing `} // namespace gdl::game`):

```cpp
/** Reports the location of the item-holding barrel at roster @p barrelIndex when breaking it
 * let an enemy out (Death) instead of placing a pickup, so no later pickup will report it.
 * The barrel's item was not handed to the player, so the server's echo of it is still applied.
 * No-op for an out-of-range index, a barrel that holds no item, or any gate
 * checkLevelLocation enforces. Game thread only. */
void checkBarrelEnemyRelease(std::string_view levelName, const Breakables& barrels,
                             usize barrelIndex);
```

- [ ] **Step 3: Build and confirm the expected red**

Run the build command. Expected: a link error `LNK2019: unresolved external symbol ... checkBarrelEnemyRelease` and `LNK1120`, with `exit=-1` (verification-reference §13). That is the TDD red.

- [ ] **Step 4: Implement**

In `src/game/level/ArchipelagoLocationChecks.cpp`, add after `checkTakenPickupLocation` (before `} // namespace gdl::game`):

```cpp
void checkBarrelEnemyRelease(std::string_view levelName, const Breakables& barrels,
                             usize barrelIndex) {
    if (barrelIndex >= barrels.size()) {
        return;
    }
    const auto& barrel = barrels.barrel(barrelIndex);
    if (barrel.kind != BreakableStrike::Kind::Holding) {
        return;
    }
    // Death is no pickup and not the seed's item: report the barrel now (nothing will be taken
    // later) and leave the server's item to arrive by echo.
    checkLevelLocation(levelName, barrel.instance, /*obtained=*/false);
}
```

- [ ] **Step 5: Build, then run the tests**

Run the build command (expect `exit=0`). Then the test command with tag `[death-release]` (expect `All tests passed`, 7 cases counting the GENERATE case once). Then, in a separate command, tag `[taken-pickup]` to confirm the existing tests still pass.

- [ ] **Step 6: Format changed lines and commit**

```powershell
$cf = "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\Llvm\x64\bin\clang-format.exe"
foreach ($f in (git diff --name-only -- src tests | Where-Object { $_ -match '\.(cpp|h|cc|hpp)$' })) {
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
git add src/game/level/ArchipelagoLocationChecks.h src/game/level/ArchipelagoLocationChecks.cpp tests/game/level/ArchipelagoTakenPickupTests.cpp
git commit -m "feat: report a barrel location when Death is let out" -m "Adds checkBarrelEnemyRelease with asset-free tests. Jira: <key>"
```

Rebuild only if formatting changed anything (then rerun `[death-release]`).

---

### Task 2: Wire it into the barrel break, with real-level tests

**Files:**

- Modify: `src/game/level/LevelFixtures.cpp` (`releaseBarrelContents`, about lines 1238-1275)
- Test: `tests/game/scenes/ArchipelagoBarrelCheckTests.cpp`

- [ ] **Step 1: Write the failing tests**

In `tests/game/scenes/ArchipelagoBarrelCheckTests.cpp`:

(a) Add this method to `struct BarrelDrop`, directly after `breakBarrel()`:

```cpp
    /** Breaks the barrel as the level's opponents answer for Death: an enemy is let out and no
     * pickup is placed. */
    void breakBarrelLettingDeathOut() {
        LevelFixtures::Events events{};
        events.releaseEnemy = [](s32, const Vec3&, s32) { return true; };
        const usize before = world.placedItems().size();
        fixtures.strikeBarrel(barrelIndex(), 10000, -1, {}, events);
        REQUIRE(world.placedItems().size() == before); // nothing lies on the floor to take
    }
```

(b) Append these test cases at the end of the file:

```cpp
TEST_CASE("breaking a location barrel that lets Death out sends its check once",
          "[pickups][archipelago][location-check][barrel][death-release][assets]") {
    BarrelDrop f(true);
    f.breakBarrelLettingDeathOut();
    CHECK(f.sent == std::vector<int64_t>{kBarrelLocation});
    f.fixtures.strikeBarrel(f.barrelIndex(), 10000, -1, {}, {}); // already broken
    CHECK(f.sent == std::vector<int64_t>{kBarrelLocation});
}

TEST_CASE("a barrel that lets Death out sends nothing with barrel randomization off",
          "[pickups][archipelago][location-check][barrel][death-release][assets]") {
    BarrelDrop f(true);
    ArchipelagoClient::ingestSlotOptionForTest(ArchipelagoClient::kBarrelRandomizationKey, "false");
    f.breakBarrelLettingDeathOut();
    CHECK(f.sent.empty());
}

TEST_CASE("a barrel that lets Death out sends nothing while not connected",
          "[pickups][archipelago][location-check][barrel][death-release][assets]") {
    BarrelDrop f(false);
    f.breakBarrelLettingDeathOut();
    CHECK(f.sent.empty());
}
```

(c) Do not edit any existing test. The existing cases `a broken barrel's item reports the barrel's location when taken` and `a broken barrel whose item is left lying reports nothing` are the regression tests for "pickup barrels still report only on pickup".

- [ ] **Step 2: Build and run to confirm the red**

Run the build command (expect `exit=0`: this compiles against the existing API). Then the test command with tag `[death-release][assets]`. Expected: `breaking a location barrel that lets Death out sends its check once` FAILS with `f.sent == {29}` evaluating to an empty vector. The two "sends nothing" cases already pass; that is fine, they guard the gates after the wiring. If the output says `skipped`, the game data was not found; stop and tell the user (verification-reference §8).

- [ ] **Step 3: Wire the report into `releaseBarrelContents`**

In `src/game/level/LevelFixtures.cpp`, replace this block:

```cpp
    const usize itemsAfter = m_resources->world.placedItems().size();
    if (released && itemsAfter > itemsBefore) {
        m_barrels.noteReleased(struck.index, itemsAfter - 1);
    }
```

with:

```cpp
    const usize itemsAfter = m_resources->world.placedItems().size();
    if (released && itemsAfter > itemsBefore) {
        m_barrels.noteReleased(struck.index, itemsAfter - 1);
    } else if (released && !pickup) {
        // An enemy (Death) came out and no pickup lies on the floor, so nothing will ever be
        // taken to report this barrel. Report it now. A caller that publishes the pickup owns
        // its own undo, so only this direct, committed path reports.
        checkBarrelEnemyRelease(m_resources->world.ref().directoryName(), m_barrels, struck.index);
    }
```

`LevelFixtures.cpp` already includes `game/level/ArchipelagoLocationChecks.h` (it calls `checkLevelLocation`); do not add another include.

- [ ] **Step 4: Build and run the tests**

Run the build command (expect `exit=0`). Then, one command each:

- tag `[death-release]` (new tests, both files): expect `All tests passed`.
- tag `[barrel]`: existing barrel tests including the pickup regressions: expect `All tests passed`.
- tag `[archipelago]`: expect `All tests passed`. A run this size can return empty output on rerun (verification-reference §15 note); trust the first full capture.
- test name `"a barrel that lets Death out*"` is not needed; tags cover it.
- tag `[level-fixtures]`: the shared fixture tests that exercise `releaseBarrelContents` (including the Death-barrel case in `LevelFixturesTests.cpp` that has no Archipelago client, so nothing is sent): expect `All tests passed`.

If anything fails, compare against a clean checkout before blaming this change (verification-reference "Known pre-existing test failure"): only `PlaySceneLocalRewindTests.cpp:109` (G2) is a known failure.

- [ ] **Step 5: Format changed lines, then commit**

Run the format loop from Task 1 Step 6, then:

```powershell
git add src/game/level/LevelFixtures.cpp tests/game/scenes/ArchipelagoBarrelCheckTests.cpp
git commit -m "fix: send the barrel location check when Death is let out" -m "A location barrel that releases Death leaves no pickup, so its check was never sent. Pickup barrels still report only when the pickup is taken. Jira: <key>"
```

---

### Task 3: Docs

**Files:**

- Modify: `Doc/11-9-2026_barrel-location-check-fix/Spec.md` (Non-Goals, "Reporting a barrel when it breaks ... See Decision D3")

- [ ] **Step 1: Update the non-goal**

Replace the line

```
- Reporting a barrel when it breaks (rather than when its item is collected). See Decision D3.
```

with

```
- Reporting a barrel when it breaks (rather than when its item is collected), except when it lets Death out: Death leaves no pickup, so that barrel reports when it breaks (`Doc/11-9-2026_barrel-death-spawn-location-check-fix/Spec.md`). See Decision D3.
```

- [ ] **Step 2: Find other docs that state barrel timing**

```powershell
Select-String -Path Doc\*\*.md -Pattern "barrel" | Where-Object { $_.Line -match "pick|collect|taken" } | Select-Object Path, LineNumber -First 20
```

Open each hit that says a barrel reports only when its item is collected. Add the same Death exception sentence. Mark completed steps in any `*_PLAN.md` that is about this barrel fix. Do not touch unrelated text.

- [ ] **Step 3: Commit**

```powershell
git add Doc/11-9-2026_barrel-location-check-fix/Spec.md Doc/11-9-2026_barrel-death-spawn-location-check-fix
git commit -m "docs: note the Death exception to barrel check timing" -m "Jira: <key>"
```

Add any other doc file you edited in Step 2 to the `git add` by name.

---

### Task 4: Final verification and QA hand-off

- [ ] **Step 1:** Run the full formatting check on touched C++ files (no diff expected after the Task 1 loop):

```powershell
$cf = "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\Llvm\x64\bin\clang-format.exe"
git diff --name-only origin/main...HEAD -- src tests | Where-Object { $_ -match '\.(cpp|h)$' } | ForEach-Object { & $cf --dry-run $_ 2>&1 | Select-String "ArchipelagoLocationChecks|ArchipelagoTakenPickupTests|ArchipelagoBarrelCheckTests|LevelFixtures.cpp" }
```

Pre-existing violations elsewhere in these files are expected (verification-reference "Formatting"); only lines you changed must be clean.

- [ ] **Step 2:** Lint the change (needs clang-tidy path first):

```powershell
$env:CLANG_TIDY = "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\Llvm\x64\bin\clang-tidy.exe"
$o = python scripts/lint.py --changed origin/main --quick --profile fast 2>&1
"exit=$LASTEXITCODE"
$o | Select-Object -Last 15
```

If `releaseBarrelContents` now trips a complexity check, move the new `else if` body plus its condition into a small file-local function in `LevelFixtures.cpp`; do not add a lint suppression.

- [ ] **Step 3:** Run the `qa-review` skill as a reviewer who did not implement this. Give it: the acceptance criteria in `Spec.md` section 18 (and the intent's), `git diff origin/main...HEAD`, and the two test files. Resolve or explicitly accept every critical and high finding in writing before opening the PR.

- [ ] **Step 4:** Rebase on the latest default branch, open the PR with `gh pr create --fill`, and record the QA findings count, resolved count, and any accepted risk in the PR description. State that no existing test was changed.

---

## Self-review against the spec

| Spec item | Covered by |
|-|-|
| FR-001 send check when Death released from a location barrel | Task 1 function, Task 2 wiring and test |
| FR-002 once | `...reported once...` (Task 1), `...sends its check once` (Task 2); second strike on a broken barrel is a no-op |
| FR-003 not handed to the player | `obtained=false`; Task 1 echo test asserts the item is delivered |
| FR-004 pickup barrels unchanged | wiring only touches the enemy branch (`else if`); existing barrel tests rerun in Task 2 Step 4 |
| FR-005 gates | Task 1 off/invalid/unlisted/offline cases; Task 2 off/offline cases |
| FR-006 Death spawn unchanged | `releaseEnemy` call and its result are untouched; the existing Death-barrel test in `LevelFixturesTests.cpp` reruns under `[level-fixtures]` |
| FR-007 committed-only | report fires only on the direct path (`!pickup`); `strikeBarrel` with a publisher never reaches this code. No caller of the publisher exists in the repo today, noted in the code comment |
| Docs | Task 3 |

Placeholder scan: the only deferred value is the Jira key, which the user supplies before the first commit (the repo rule requires `Jira: <key>` in each commit body).

Type consistency: the function is `checkBarrelEnemyRelease(std::string_view, const Breakables&, usize)` in the header, definition, tests, and the call site. `LevelFixtures::Events`, `Breakables::barrel`, `Breakables::size`, `BreakableStrike::Kind::Holding`, and `struck.index` are existing names.
