# Lich-Defeat Goal Completion Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use subagent-driven-development (recommended) or executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** When the Lich (`bossType` 41) is defeated in Archipelago mode while connected, report the seed's goal to the server exactly once per connection via `completeStory()` / `CLIENT_GOAL`.

**Architecture:** Add a static `ArchipelagoClient::notifyBossDefeated(int32_t bossType)` that mirrors the existing `notify*` family (active-instance + mode gate), gates on `isConnected()`, reports only for the Lich, and sets a once-per-session boolean guard (`m_goalReported`) reset on reconnect in `onItemClear`. A test observer (`setGoalObserverForTest`) intercepts the report so unit tests need no live server. The single call site is `BossSequence::fallen`, next to the existing `notifyShardEarned(order)`.

**Tech Stack:** C++20, Catch2 tests, CMake + Ninja via `python scripts/devenv.py`, Windows/PowerShell.

---

## Verification setup (read before building — from `Doc/verification-reference.md`)

All commands run from the repo root. **Never** run `cmake`/`ninja` directly; always go through `scripts/devenv.py`. **Never** trust the `execute_pwsh` wrapper's "Exit Code" line — print and read `"exit=$LASTEXITCODE"` as the last statement and judge success on that plus the Catch2 / linker summary.

**Build the tests target** (capture + filter; §3):
```powershell
$o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
$o | Select-String -Pattern "error|FAILED|LNK" | Select-Object -First 30
$o | Select-Object -Last 2
"exit=$LASTEXITCODE"
```
A clean build ends with `[N/N] Linking CXX executable bin\tests.exe` and `exit=0`.

**Run the tests** (narrow tag; capture then read code, §7):
```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[check]" 2>&1
"exit=$LASTEXITCODE"
$o | Select-String "All tests passed|failed|test cases"
```
Trust `All tests passed (...)` plus `exit=0`. A failing test shows a nonzero exit (e.g. `exit=42`) with `N failed`.

**Expected TDD red (§10, §13):** a pre-implementation build fails at **compile** with `C2039` ("is not a member", `exit=2`) if the method is undeclared, or at **link** with `LNK2019`/`LNK1120` (`exit=-1`) if declared-but-undefined. Either, naming `notifyBossDefeated` / `setGoalObserverForTest`, is the expected red — not a tooling failure.

**Cost notes:**
- This feature touches only `ArchipelagoClient.h`, `ArchipelagoClient.cpp`, `BossSequence.cpp`, and the existing test file `tests/engine/archipelago/ArchipelagoLocationCheckTests.cpp`. `ArchipelagoClient.h` has moderate fan-out (§13: editing `ArchipelagoClient` + a test and relinking is sub-minute), nothing like the ~950-file `WorldLayout.h`. Batch the header edits (Task 1 does all of them at once) so the header-triggered rebuild happens only once.
- Reuse the **existing** test file (already tagged `[archipelago][check]`, already registered in CMake). This avoids any `tests/CMakeLists.txt` edit and the clang-format-on-CMake hazard (§14).
- Run only `[check]` (subset of `[archipelago]`) during TDD. Run the full `[archipelago]` (226 cases, confirmed green baseline) once at the end as a regression gate.
- Known pre-existing failure `PlaySceneLocalRewindTests.cpp:109` is unrelated and is NOT in `[archipelago]`/`[check]`; ignore it.

**Formatting (only changed lines, never CMake — §14):**
```powershell
$cf = "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\Llvm\x64\bin\clang-format.exe"
foreach ($f in (git diff --name-only -- src tests)) {
  if ($f -notmatch '\.(cpp|h|hpp|cc)$') { continue }
  $r = @()
  foreach ($l in (git diff -U0 -- $f)) {
    if ($l -match '^@@ -\d+(?:,\d+)? \+(\d+)(?:,(\d+))? @@') {
      $s = [int]$Matches[1]; $c = if ($Matches[2]) { [int]$Matches[2] } else { 1 }
      if ($c -gt 0) { $r += "--lines=$s`:$($s + $c - 1)" }
    }
  }
  if ($r.Count) { & $cf -i @r $f }
}
```

**Commits:** branch `feat/archipelago`. No Jira ticket for this work; use `Jira: none` in the commit body (per the user and `Doc/verification-reference.md`). Stage files by name; never `git add .` (untracked `.datapkg-cache/`, `.kiro/`, `AGENTS.md`, `build_output.txt` must stay unstaged).

---

## File Structure

- `src/engine/archipelago/ArchipelagoClient.h` — declare the new static method, the test observer setter, and the `m_goalReported` guard member. (Modify)
- `src/engine/archipelago/ArchipelagoClient.cpp` — define `notifyBossDefeated`, `setGoalObserverForTest`, the `g_goalObserver` global, route `completeStory()` through the observer, and reset the guard in `onItemClear`. (Modify)
- `src/game/bosses/BossSequence.cpp` — add the one call in `fallen`, next to `notifyShardEarned(order)`. (Modify)
- `tests/engine/archipelago/ArchipelagoLocationCheckTests.cpp` — add the goal-completion test cases. (Modify; already in CMake, tagged `[archipelago][check]`)

Spec reference: `Doc/11-6-2026_lich-defeat-goal-completion/Spec.md` (FR-001…FR-012, AC-1…AC-11).

---

## Task 1: Add the goal-completion API, guard, and observer to ArchipelagoClient

Implements FR-001…FR-012 and the test seam. One header edit (batched) + the `.cpp` definitions, so the header rebuild happens once. TDD: the test in Step 1 fails to build until the method and observer exist.

**Files:**
- Modify: `src/engine/archipelago/ArchipelagoClient.h`
- Modify: `src/engine/archipelago/ArchipelagoClient.cpp`
- Test: `tests/engine/archipelago/ArchipelagoLocationCheckTests.cpp`

### Context: exact anchors (verified against current source)

- `ArchipelagoClient.cpp` globals block (around lines 52–57):
  ```cpp
  // Static instance for callback access
  std::atomic<ArchipelagoClient*> g_instance{nullptr};

  // The leaked session client once session() has run (game thread only).
  ArchipelagoClient* g_session = nullptr;

  std::function<void(int64_t)> g_detectionObserver; // TEST ONLY, game thread
  ```
- `completeStory()` (around lines 512–520):
  ```cpp
  void ArchipelagoClient::completeStory() {
      if (!isConnected()) {
          log::warn("Archipelago: Cannot complete story - client not connected");
          return;
      }

      try {
          AP_StoryComplete();
          log::info("Archipelago: Story marked as complete");
      } catch (const std::exception& e) {
          log::error("Archipelago: Failed to mark story as complete: {}", e.what());
      }
  }
  ```
- `onItemClear()` one-shot resets (around lines 787–789):
  ```cpp
      self->storeValidLocations({}, false);
      self->m_scoutsRequested.store(false);
      self->m_sessionBound.store(false);
  ```
- `notifyShardEarned` (around lines 1073–1087) is the structural template to copy.
- `setDetectionObserverForTest` (around lines 1043–1045) is the observer-setter template.

- [ ] **Step 1: Write the failing tests**

  Append to `tests/engine/archipelago/ArchipelagoLocationCheckTests.cpp` (the file already `#include`s `ArchipelagoClient.h` and `ProgressionItems.h` and uses `using namespace gdl::archipelago;`):

  ```cpp
  TEST_CASE("notifyBossDefeated reports the goal for the Lich when connected",
            "[archipelago][check][goal]") {
      ArchipelagoClient::resetSessionForTest();
      ArchipelagoClient client;
      client.markActive();
      client.setArchipelagoModeSelected(true);
      client.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready);
      int reports = 0;
      client.setGoalObserverForTest([&] { ++reports; });

      const auto result = ArchipelagoClient::notifyBossDefeated(41); // the Lich
      CHECK(result.has_value());
      CHECK(reports == 1);
  }

  TEST_CASE("notifyBossDefeated does nothing for a non-goal boss", "[archipelago][check][goal]") {
      ArchipelagoClient::resetSessionForTest();
      ArchipelagoClient client;
      client.markActive();
      client.setArchipelagoModeSelected(true);
      client.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready);
      int reports = 0;
      client.setGoalObserverForTest([&] { ++reports; });

      CHECK_FALSE(ArchipelagoClient::notifyBossDefeated(35).has_value()); // the Dragon
      CHECK_FALSE(ArchipelagoClient::notifyBossDefeated(42).has_value()); // the Temple's boss
      CHECK(reports == 0);
  }

  TEST_CASE("notifyBossDefeated does nothing when mode is off", "[archipelago][check][goal]") {
      ArchipelagoClient::resetSessionForTest();
      ArchipelagoClient client;
      client.markActive();
      client.setArchipelagoModeSelected(false);
      client.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready);
      int reports = 0;
      client.setGoalObserverForTest([&] { ++reports; });
      CHECK_FALSE(ArchipelagoClient::notifyBossDefeated(41).has_value());
      CHECK(reports == 0);
  }

  TEST_CASE("notifyBossDefeated does nothing when there is no active client",
            "[archipelago][check][goal]") {
      ArchipelagoClient::resetSessionForTest(); // leaves no active client
      CHECK_FALSE(ArchipelagoClient::notifyBossDefeated(41).has_value());
  }

  TEST_CASE("notifyBossDefeated does not consume the guard when not connected",
            "[archipelago][check][goal]") {
      ArchipelagoClient::resetSessionForTest();
      ArchipelagoClient client;
      client.markActive();
      client.setArchipelagoModeSelected(true);
      int reports = 0;
      client.setGoalObserverForTest([&] { ++reports; });

      client.setConnectStateForTest(ArchipelagoClient::ConnectState::Connecting); // not connected
      CHECK_FALSE(ArchipelagoClient::notifyBossDefeated(41).has_value());
      CHECK(reports == 0);

      client.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready); // now connected
      CHECK(ArchipelagoClient::notifyBossDefeated(41).has_value());
      CHECK(reports == 1);
  }

  TEST_CASE("notifyBossDefeated reports at most once per session", "[archipelago][check][goal]") {
      ArchipelagoClient::resetSessionForTest();
      ArchipelagoClient client;
      client.markActive();
      client.setArchipelagoModeSelected(true);
      client.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready);
      int reports = 0;
      client.setGoalObserverForTest([&] { ++reports; });

      CHECK(ArchipelagoClient::notifyBossDefeated(41).has_value());
      CHECK_FALSE(ArchipelagoClient::notifyBossDefeated(41).has_value()); // suppressed
      CHECK(reports == 1);
  }

  TEST_CASE("notifyBossDefeated re-arms after a reconnect", "[archipelago][check][goal]") {
      ArchipelagoClient::resetSessionForTest();
      ArchipelagoClient client;
      client.markActive();
      client.setArchipelagoModeSelected(true);
      client.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready);
      int reports = 0;
      client.setGoalObserverForTest([&] { ++reports; });

      CHECK(ArchipelagoClient::notifyBossDefeated(41).has_value());
      ArchipelagoClient::ingestItemClearForTest(); // simulate a (re)connection
      CHECK(ArchipelagoClient::notifyBossDefeated(41).has_value());
      CHECK(reports == 2);
  }
  ```

  Rationale for the chosen boss ids: 41 is the Lich (confirmed in `LegendItems.cpp` row `{41, 7, ...}` and the mirror-shard spec); 35 (Dragon) and 42 (Temple) are non-goal sanity values. `setConnectStateForTest` and `ingestItemClearForTest` already exist on the class.

- [ ] **Step 2: Run the build to verify the tests fail to compile/link (expected red)**

  ```powershell
  $o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
  $o | Select-String -Pattern "error|FAILED|LNK" | Select-Object -First 30
  "exit=$LASTEXITCODE"
  ```
  Expected: `C2039` "notifyBossDefeated is not a member" / "setGoalObserverForTest is not a member" with `exit=2` (§10). This is the TDD red. Do not proceed to run `tests.exe`.

- [ ] **Step 3: Declare the API, observer, and guard in the header (batched header edit)**

  In `src/engine/archipelago/ArchipelagoClient.h`:

  (a) Add the static method declaration in the `public:` section, right after the `notifyShardEarned(...)` declaration (keep the doc-comment style of its neighbors):
  ```cpp
      /**
       * A boss was just defeated (its WorldLayout bossType). When Archipelago mode is selected,
       * the client is connected (isConnected()), the boss is a goal boss (currently only the
       * Lich, bossType 41), and the goal has not already been reported this session, reports goal
       * completion via completeStory() (AP_StoryComplete / CLIENT_GOAL), sets the once-per-session
       * guard, and returns the bossType. Returns nullopt in every other case. The guard is reset on
       * each (re)connection, so a reconnect can report again. Game thread only.
       */
      static std::optional<int32_t> notifyBossDefeated(int32_t bossType);
  ```

  (b) Add the test-observer setter in the TEST-ONLY block, right after `setSendObserverForTest`:
  ```cpp
      /** TEST ONLY: observes every goal report completeStory() would make (instead of hitting
       * APCpp). An empty function removes it. */
      void setGoalObserverForTest(std::function<void()> observer);
  ```

  (c) Add the guard member in the `private:` section, next to the other one-shot atomics (near `m_sessionBound`):
  ```cpp
      // One-shot guard for notifyBossDefeated(); set on the game thread after a connected report,
      // reset on the network thread at every (re)connection (onItemClear), like m_scoutsRequested.
      std::atomic<bool> m_goalReported{false};
  ```
  (`<atomic>`, `<functional>`, and `<optional>` are already included by the header.)

- [ ] **Step 4: Define the observer global, setter, report routing, guard reset, and the method in the `.cpp`**

  In `src/engine/archipelago/ArchipelagoClient.cpp`:

  (a) Add the observer global next to `g_detectionObserver` (around line 57):
  ```cpp
  std::function<void()> g_goalObserver; // TEST ONLY, game thread
  ```

  (b) Route `completeStory()` through the observer so tests need no live server. Replace the body of `completeStory()` with:
  ```cpp
  void ArchipelagoClient::completeStory() {
      if (!isConnected()) {
          log::warn("Archipelago: Cannot complete story - client not connected");
          return;
      }

      if (g_goalObserver) {
          g_goalObserver();
          log::info("Archipelago: Story marked as complete (observed)");
          return;
      }

      try {
          AP_StoryComplete();
          log::info("Archipelago: Story marked as complete");
      } catch (const std::exception& e) {
          log::error("Archipelago: Failed to mark story as complete: {}", e.what());
      }
  }
  ```

  (c) Reset the guard in `onItemClear()`, directly after `self->m_sessionBound.store(false);`:
  ```cpp
      self->m_goalReported.store(false);
  ```

  (d) Add the observer setter next to `setDetectionObserverForTest` (around line 1043):
  ```cpp
  void ArchipelagoClient::setGoalObserverForTest(std::function<void()> observer) {
      g_goalObserver = std::move(observer);
  }
  ```

  (e) Define `notifyBossDefeated` next to `notifyShardEarned` (around line 1087). It follows the `notify*` skeleton but gates on `isConnected()` and the guard, and sets the guard only after a connected report (FR-005, FR-011):
  ```cpp
  std::optional<int32_t> ArchipelagoClient::notifyBossDefeated(int32_t bossType) {
      ArchipelagoClient* const client = g_instance.load();
      constexpr int32_t kLichBossType = 41; // the town realm's boss; the only goal boss for now
      if (client == nullptr || !client->m_archipelagoModeSelected || bossType != kLichBossType) {
          return std::nullopt;
      }
      if (client->m_goalReported.load()) {
          return std::nullopt; // already reported this session
      }
      if (!client->isConnected()) {
          return std::nullopt; // not connected: do not consume the one allowed report
      }
      client->completeStory();
      client->m_goalReported.store(true);
      return bossType;
  }
  ```

- [ ] **Step 5: Rebuild to verify green**

  ```powershell
  $o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
  $o | Select-String -Pattern "error|FAILED|LNK" | Select-Object -First 30
  $o | Select-Object -Last 2
  "exit=$LASTEXITCODE"
  ```
  Expected: ends with `Linking CXX executable bin\tests.exe` and `exit=0`.

- [ ] **Step 6: Run the goal tests**

  ```powershell
  $o = & build\windows-ninja-debug\bin\tests.exe "[goal]" 2>&1
  "exit=$LASTEXITCODE"
  $o | Select-String "All tests passed|failed|test cases"
  ```
  Expected: `All tests passed (...)` across the 7 new cases and `exit=0`.

- [ ] **Step 7: Format changed source lines (not CMake) and commit**

  Run the formatting loop from the Verification setup section (it skips non-C/C++ files). Then:
  ```powershell
  git add src/engine/archipelago/ArchipelagoClient.h src/engine/archipelago/ArchipelagoClient.cpp tests/engine/archipelago/ArchipelagoLocationCheckTests.cpp
  git commit -m "feat: report Archipelago goal completion when the Lich is defeated" -m "Add ArchipelagoClient::notifyBossDefeated with a once-per-session guard reset on reconnect, routed through completeStory()/CLIENT_GOAL, plus a test observer. Reports only for the Lich (bossType 41) while connected." -m "Jira: none (not tracked by a ticket)"
  ```

---

## Task 2: Call notifyBossDefeated from BossSequence::fallen

Implements FR-008 and the call site in Spec section 7. One `.cpp` edit next to the existing `notifyShardEarned(order)` line.

**Files:**
- Modify: `src/game/bosses/BossSequence.cpp`
- Test: `tests/engine/archipelago/ArchipelagoLocationCheckTests.cpp` (call-site shape is covered by Task 1's unit tests; this task is verified by not breaking `[archipelago]` and by inspection)

### Context: exact anchor (verified)

In `BossSequence::fallen` the existing line (around line 268) is:
```cpp
    // In Archipelago mode with shard randomization on, beating the boss checks this realm's
    // mirror-shard location (self-gated and deduped inside the client; once per boss event).
    archipelago::ArchipelagoClient::notifyShardEarned(order);
```
`const LevelInfo* level = r.world.level();` is fetched near the top of `fallen` and `level` is already known non-null there (the function early-returns when `level == nullptr`). `level->bossType` is already read later for the `level->bossType < 42` branches, so the type is in scope.

- [ ] **Step 1: Add the call**

  Immediately after the `notifyShardEarned(order);` line above, add:
  ```cpp
      // In Archipelago mode, defeating a goal boss (currently only the Lich) reports the seed's
      // goal to the server (self-gated, connection-checked and once-per-session inside the client).
      archipelago::ArchipelagoClient::notifyBossDefeated(level->bossType);
  ```

- [ ] **Step 2: Rebuild the tests target**

  ```powershell
  $o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
  $o | Select-String -Pattern "error|FAILED|LNK" | Select-Object -First 30
  $o | Select-Object -Last 2
  "exit=$LASTEXITCODE"
  ```
  Expected: `Linking CXX executable bin\tests.exe`, `exit=0`. (This recompiles `BossSequence.cpp` and relinks; it does not touch the shared header again.)

- [ ] **Step 3: Regression — run the full archipelago tag and a boss-sequence check**

  ```powershell
  $o = & build\windows-ninja-debug\bin\tests.exe "[archipelago]" 2>&1
  "exit=$LASTEXITCODE"
  $o | Select-String "All tests passed|failed|test cases"
  ```
  Expected: `All tests passed (...)` and `exit=0`. The confirmed baseline is 226 `[archipelago]` cases green; the 7 new `[goal]` cases bring it to ~233. If any existing boss-sequence test now fails, it means a test runs `fallen` for the Lich with an active, connected, mode-on Archipelago client — investigate rather than editing the test (contract per AGENTS.md; see §15 of the verification reference for the precedent). Expected outcome is that those tests have no active client, so `notifyBossDefeated` no-ops exactly as `notifyShardEarned` already does there.

- [ ] **Step 4: Format changed lines (not CMake) and commit**

  Run the formatting loop, then:
  ```powershell
  git add src/game/bosses/BossSequence.cpp
  git commit -m "feat: report goal completion on Lich defeat from BossSequence" -m "Call ArchipelagoClient::notifyBossDefeated(level->bossType) next to notifyShardEarned in BossSequence::fallen." -m "Jira: none (not tracked by a ticket)"
  ```

---

## Self-Review

**1. Spec coverage:**

| Spec item | Task / step |
|-|-|
| FR-001 report via completeStory on Lich defeat | Task 1 Step 4(e); Task 2 Step 1 |
| FR-002 only bossType 41 | Task 1 Step 4(e) `bossType != kLichBossType`; test "non-goal boss" |
| FR-003 boss-keyed static entry point like notify* | Task 1 Step 4(e) |
| FR-004 mode + active-client gate | Task 1 Step 4(e); tests "mode off", "no active client" |
| FR-005 isConnected() gate, only via completeStory | Task 1 Step 4(e) |
| FR-006 completeStory/AP_StoryComplete/CLIENT_GOAL, no new location id | Task 1 Step 4(b)(e); no table change anywhere |
| FR-007 local Lich outcome unchanged | Task 2 (additive call only); Task 2 Step 3 regression |
| FR-008 fires from fallen, any party member, once per event | Task 2 Step 1 (placed at the single shard-notify site) |
| FR-009 return "reported" only on actual connected report | Task 1 Step 4(e) returns bossType only after completeStory; tests assert has_value/CHECK_FALSE |
| FR-010 at most once per session | Task 1 Step 4(e) guard; test "at most once per session" |
| FR-011 guard set only after connected attempt | Task 1 Step 4(e) order (isConnected check before store); test "does not consume the guard when not connected" |
| FR-012 guard reset on reconnect | Task 1 Step 4(c); test "re-arms after a reconnect" |
| AC-1…AC-11 | Task 1 Step 1 test cases + Task 2 Step 3 regression |
| Test seam `setGoalObserverForTest` (D7) | Task 1 Steps 3(b), 4(a)(b)(d) |

No gaps found. The deferred slot-data goal (D4) is intentionally out of scope.

**2. Placeholder scan:** No TBD/TODO/"handle edge cases"/"similar to Task N". All code is shown in full.

**3. Type consistency:** `notifyBossDefeated(int32_t)` returns `std::optional<int32_t>` in the header (Step 3a) and definition (Step 4e). `setGoalObserverForTest(std::function<void()>)` matches between header (3b), definition (4d), and test usage (`[&]{ ++reports; }`). Guard member `m_goalReported` is used identically in the header (3c), `onItemClear` reset (4c), and the method (4e). Observer global `g_goalObserver` is declared (4a), used in `completeStory` (4b), and set in the setter (4d). `ingestItemClearForTest` / `setConnectStateForTest` / `resetSessionForTest` / `markActive` are all existing members used as in the current test file.

---

## Execution Handoff

Plan complete and saved to `Doc/11-6-2026_lich-defeat-goal-completion/2026-11-06-lich-defeat-goal-completion-plan.md`. Two execution options:

1. **Subagent-Driven (recommended)** — I dispatch a fresh subagent per task, review between tasks, fast iteration.
2. **Inline Execution** — Execute tasks in this session with checkpoints for review.

Which approach?
