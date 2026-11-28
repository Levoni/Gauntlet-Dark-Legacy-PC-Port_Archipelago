# Archipelago-Owned Mirror Shards Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use subagent-driven-development (recommended) or executing-plans to implement this plan task-by-task. Steps use checkbox (`- [x]`) syntax for tracking.

**Goal:** In every Archipelago session, the session's shard set answers for the party regardless of the `shard_item_randomization` slot option; a boss defeated at a location the seed offers reports that location, and a boss defeated anywhere else grants the game's own mirror shard into the same set.

**Architecture:** `ProgressionState` (already owned by `ArchipelagoClient`) keeps one session-wide shard mask. A new `ProgressionAccess::active` flag, stamped by `ArchipelagoClient::progression()`, replaces the option flag as the switch every shard reader uses. `ArchipelagoClient::notifyShardEarned` becomes the single decision point: report the location, grant a default shard, or defer until the connection is ready. Held shards are still mirrored into each character save so the tower's window ceremony keeps working, and saves written by an Archipelago session are tagged so they cannot be loaded into a local or netplay game.

**Tech Stack:** C++20, Catch2 tests, CMake + Ninja through `python scripts/devenv.py`, nlohmann JSON for character saves.

**Source documents (same folder):** `intent.md`, `Spec.md` (v1.3). Requirement ids below are `Spec.md` FR/AC ids. Verification reference: `Doc/verification-reference.md` — read it first; its pitfalls are cited as VR §N.

---

## Execution record (completed 2026-11-28)

All steps are ticked. Commits on `feat/archipelago`, base `16d46c66`: `fbb38be9` (compile fix, developer-authorized), `2f397408` T1, `f310d98e` T2, `ee76f00a` T3, `6dc0015b` T4, `d7ce411b` T5, `7f16e04c` T6, `9454a9bc` T7, `74e0cc3b` (deferred-report logging, `shutdown()` reset, stale comments, clang-tidy static-call sites in tests), `49bc41a9` (this record + VR §19), `670650a7` (the option-off contract tests, developer-authorized after the first report).

**Follow-up after the QA review.** The independent review (0 critical, 4 high, 5 medium, 5 low) is closed out as follows.

- **H-1, cross-mode save writes** — fixed in `9540347b` at the developer's request: `SelectLane.cpp:280-284` skips a slot the other mode wrote when saving, and `SaveMenu.cpp:46-52` (`available()`) and `SaveMenu.cpp:79-90` (the slot list) do the same for the unused menu path. Loading still lists the slot, labelled and inert, per FR-023. Covered by `tests/game/scenes/SelectLaneTests.cpp:887-935` and `tests/game/menu/SaveMenuTests.cpp:142-176`.
- **H-2, the frame drain was untested** — `tests/engine/archipelago/ArchipelagoLocationCheckTests.cpp:562-589` now drives the real call site: it initializes the client (`AP_Init` records the server and registers callbacks; `start()` is never called, so no socket opens), defers a shard while offline, and asserts `updateDebugInfo()` reports it once when the connection returns and never repeats it. Every other shard test reaches `reportDeferredShards` through `drainDeferredShardsForTest`.
- **H-3, shard gating had no green test** — closed by `670650a7`: `tests/game/level/TowerAccessProgressionTests.cpp:134-235` now exercises both directions of `TowerAccess.cpp:97-104` (`items.active ? items.shardMask : m_shards`) — earned shards alone leave the temple, underworld and battlefield shut, session shards open them — and the whole tag is green.
- **H-4, the boss award gate had no session test** — `tests/game/bosses/BossSequenceTests.cpp:202-250` adds two cases: a session boss fall reports `shardLocationId(orderOf(7))` and writes no shard into either save, and a seed that does not offer that realm self-grants it (`shardMask == 1 << 8`) while still writing no vanilla shard.
- **M-1, M-2, M-3, L-1, L-2** were fixed in `74e0cc3b` (honest deferred-report counts, a warning when a new item list drops queued shards, `shutdown()` clears `m_deferredShards`, two stale comments).
- **Left as-is, for the developer:** M-4 (the save's mode flag is re-derived at write time, so a save written after `shutdown()` re-stamps an Archipelago slot as local), M-5 (FR-023's "surfaced to the player" is met only by a `log::warn` plus the generic failure text), L-3 (`ProgressionAccess::shards` is now unread in `src/`), L-4 (`kMostShardOrder` is 15 while `kShardItemCount` is 10), L-5 (stack `ArchipelagoClient`s in tests leak the session mode into neighbouring save tests).
- **Full suite after `9540347b`:** `test cases: 5084 | 4956 passed | 10 failed | 118 skipped`, `assertions: 9885177 | 9885163 passed | 14 failed` — the same ten pre-existing sites as the base commit, so the save-list change regressed nothing.

**Environment deviations from the plan.** Toolchain is VS 2022 Community (MSVC 14.44.35207) plus scoop `cmake` 4.5.1 and `ninja` — the plan's VS 18 paths do not exist on this machine. `python scripts/tests.py` (Task 8 Step 4) does not exist; CI runs `python -m unittest discover -s tests/scripts -v`. The shell here is git-bash, so the PowerShell snippets were translated and every command's exit code was still captured.

**Task 0 baseline vs final.** Baseline before any change: the `tests` target did not compile — `tests/game/players/ProgressionConsumersTests.cpp(43): error C3615: constexpr function 'anonymous-namespace'::orderBit cannot result in a constant expression` (pre-existing on `16d46c66`; fixed in `fbb38be9` by dropping `constexpr`, developer-authorized). With that fix, the full suite on the base commit and on this branch both fail the same 15 assertions beyond the expected ones, so **no test regressed**.

Full suite while the contract tests were still red (`tests.exe "~[gpu]~[native-console-validation]"`, 5082 cases / 9885138 assertions): **21 failed cases / 26 failed assertions / 118 skipped** = 11 expected-red assertions from the old option-off contract (`ProgressionConsumersTests.cpp:80,98,122,144,168,241`; `TowerAccessProgressionTests.cpp:144,180,203`; `PlaySceneProgressionTests.cpp:181,182`) plus 15 pre-existing or environmental: `ArchipelagoLevelWorldTests.cpp:384`, `PauseMenuTests.cpp:102` and `:167`×2, `LevelOpponentsTests.cpp:362`, `PlaySceneG4Tests.cpp:100`, `TitleSceneTests.cpp:341,444,448,450`, `PlaySceneTests.cpp:3557`×2, `NativeAgreementSceneTests.cpp:309`, `OnlineCompletionTests.cpp:163`, and `CombatantTests.cpp:1235` (scratch-directory collision from concurrent runs; passes in isolation). The four not listed in VR §19 (`PauseMenuTests`, `LevelOpponentsTests`, `PlaySceneG4Tests`, `TitleSceneTests`) were reproduced on a `baseline-check` checkout of `16d46c66`, which is dated 2026-11-26 — VR §19's list is from 2026-11-10 and is stale.

**Final full suite, after `670650a7` updated the contract tests: 5082 cases / 4954 passed / 10 failed / 118 skipped, 9885152 assertions / 14 failed.** Every remaining failure is on the pre-existing list above — `ArchipelagoLevelWorldTests.cpp:384`, `PauseMenuTests.cpp:102` and `:167`×2, `LevelOpponentsTests.cpp:362`, `PlaySceneG4Tests.cpp:100`, `TitleSceneTests.cpp:341,444,448,450`, `PlaySceneTests.cpp:3557`×2, `NativeAgreementSceneTests.cpp:309`, `OnlineCompletionTests.cpp:163` — and `CombatantTests.cpp:1235` did not recur once nothing else was sharing the `gdl-tests` scratch directory. Nothing shard-, progression-, tower-, boss- or save-related fails. A full run takes about 2.5 h on this machine, not the ~75 min VR §15 quotes.

**Task 8 Step 2 tags, after `670650a7`.** `[archipelago]` 429 cases / 1 failed (only the pre-existing `ArchipelagoLevelWorldTests.cpp:384`), `[progression-view]` All tests passed (84 assertions / 22 cases), `[tower-access]` All tests passed (708 / 33), `[boss-sequence]` All tests passed (263 / 13), `[game][players]` 261 cases / 260 passed / 1 skipped / 0 failed, and both PlayScene shard cases pass by name (425 assertions). Before that commit the same tags showed 11 / 6 / 1 / 6 failures, all from the expected-red list; `[levelworld]` 1 failure is the pre-existing `ArchipelagoLevelWorldTests.cpp:384`. Green: `[console]` 4 cases / 19 assertions, `[game][players][save]` 124 / 13, `[save][autosave]` 36 / 5 (the plan's `[game][auto-save]` tag does not exist), `[select]` 999 / 50.

**Task 8 Step 4.** `python -m unittest discover -s tests/scripts -v`: 436 tests, errors=6, skipped=23 — 5 installer-icon errors from the Windows Store python stub and `KeyError: 'gargoyle'` in `tests/scripts/test_gen_archipelago_locations.py:123`; both reproduced in a clean worktree at `16d46c66`.

**Task 8 Step 5.** `python scripts/lint.py --changed HEAD~8 --quick --profile fast` exits 1 because it reports any finding: 6468 findings over 16 TUs, of which 6253 are `modernize-use-designated-initializers` in the generated `src/engine/archipelago/ArchipelagoLocations.inc` under local clang-tidy 16.0.5 (CI runs the full profile on ubuntu-24.04). Only 4 findings sit on lines this plan added — `ArchipelagoLocationCheckTests.cpp:143,160,530,552` calling the static `ingestValidLocationsForTest` through an instance — fixed in `74e0cc3b`; 11 identical pre-existing sites were left alone.

**Independent QA review** (adversarial, before any PR): 0 critical, 4 high, 5 medium, 5 low; no functional defect found in `grantShard`, `notifyShardEarned`, `active`, or the reader switch. Medium/low items fixed in `74e0cc3b`. The four high items are open for the developer: cross-mode save **writes** are not blocked (FR-023 only mandates loads), and there are no green tests for the FR-008 drain path, `TowerAccess.cpp:97-104` shard gating, or `BossSequence.cpp:252,259` `shardsFromItems`.

**Second authorization (developer, after the first report).** The ten option-off assertions listed as expected-red were outside the three files authorized above, so they were reported rather than edited. The developer replied "I UNDERSTAND - this is a breaking change.", which authorizes exactly `tests/game/players/ProgressionConsumersTests.cpp`, `tests/game/level/TowerAccessProgressionTests.cpp` and `tests/game/scenes/PlaySceneProgressionTests.cpp` — and `670650a7` touches only those three. The renamed cases now assert the session set, mirroring their option-on twins; the boss case additionally asserts `ArchipelagoClient::progression().shardMask == orderBit(kTownWorld)` so the new grant path is covered. The historical plan in `Doc/10-31-2026_archipelago-progression-items-locations/` still quotes the old test names and was left as a record.

---

## Ground rules for the implementer

**Process (confirmed by the developer):** no Jira ticket and no pull request. Commit on the current branch `feat/archipelago`. Every commit body ends with `Jira: none (confirmed by developer)`. Stage files by name; never `git add .` or `git add -A` (untracked folders such as `.kiro/`, `.datapkg-cache/`, `AGENTS.md` and `build_output.txt` must stay out of commits).

**Authorized breaking test changes (developer said "I UNDERSTAND - this is a breaking change."):** you may change or delete exactly these existing assertions, and no others —

1. `tests/game/players/ProgressionViewTests.cpp` — the tests that assert readers fall back to the character's own shards when the shard option is off (`:40-45`, `:55-58`, `:68-69`, `:101`, `:115-117`, `:127-128`).
2. `tests/engine/archipelago/ArchipelagoLocationCheckTests.cpp:135` — `"notifyShardEarned does nothing when shard randomization is off"`.
3. `tests/engine/archipelago/ArchipelagoProgressionTests.cpp:340` — `"the seed alone decides which mirror shard locations it uses"`, specifically the `REQUIRE_FALSE(ArchipelagoClient::progression().shards)` line.

If any other existing test turns red, **stop and report it** rather than editing it. `Doc/verification-reference.md` §15 records a previous change where a default-off gate broke 22 unrelated tests; the fix there was authorization, not silent edits.

**Verification rules used throughout this plan:**

- Build only through `python scripts/devenv.py -- ...` (VR §1). Never run bare `cmake`, `ninja` or `cl`.
- The test binary is `build\windows-ninja-debug\bin\tests.exe` (VR §2). Do not use `ctest` (VR §5).
- Always capture output and print `"exit=$LASTEXITCODE"`; the harness's own "Exit Code: 0" line is not evidence (VR §7, §10).
- Run one `tests.exe` tag per command call (VR §11). Use the narrowest tag (VR §6); tags written back to back are AND, a comma is OR.
- Use `timeout` 1800000 for builds. A header edit rebuilds roughly 950 files (VR §3).
- A compile error (`error C2039`/`C2065`, exit 2) or a link error (`LNK2019`/`LNK1120`, exit -1) is a valid TDD red (VR §13).
- The first build after a `CMakeLists.txt` edit can fail once during regeneration (VR §17). Never edit and build in the same parallel batch.
- Format only changed C++ lines with the VS `clang-format.exe`; never over `CMakeLists.txt` (VR "Formatting", VR §14). This plan edits no CMake file.
- Known pre-existing failures on a clean checkout (VR §19): `PlaySceneLocalRewindTests.cpp:109` stack overflow and `:379` debug break, plus some TitleScene/PlayScene/OnlineCompletion/NativeAgreementScene failures. Do not chase them; note them in the final report.

---

## Files

| File | Change |
|-|-|
| `src/engine/archipelago/ProgressionState.h` | add `ProgressionAccess::active`, `ProgressionState::grantShard(int32_t)` |
| `src/engine/archipelago/ProgressionState.cpp` | implement `grantShard` |
| `tests/engine/archipelago/ProgressionStateTests.cpp` | new `grantShard` tests |
| `src/engine/archipelago/ArchipelagoClient.cpp` | stamp `active` in `progression()`; rewrite `notifyShardEarned`; add `grantShard`, `reportDeferredShards`; drain in `updateDebugInfo`; clear the deferred set in `onItemClear` |
| `src/engine/archipelago/ArchipelagoClient.h` | declare `grantShard`, `reportDeferredShards`, `m_deferredShards`, `drainDeferredShardsForTest`; reword the `notifyShardEarned` comment |
| `src/game/players/ProgressionView.h` / `.cpp` | switch the three readers from `items.shards` to `items.active`; reword the doc comments |
| `src/game/level/TowerAccess.cpp` | `worldOpen` reads `items.active` |
| `src/game/bosses/BossSequence.cpp` | skip the per-player vanilla award when `progression().active` |
| `src/game/console/ConsoleCommands.cpp` | status line counts the seen shards; `unlockTower` grants into the session set in an Archipelago game |
| `tests/game/players/ProgressionViewTests.cpp` | rewrite the option-off tests (authorized) |
| `tests/engine/archipelago/ArchipelagoLocationCheckTests.cpp` | replace the option-off test; add default-award, ignore and deferral tests (authorized) |
| `tests/engine/archipelago/ArchipelagoProgressionTests.cpp` | update the `progression().shards` assertion (authorized) |
| `tests/game/console/ConsoleCommandsTests.cpp` | new `unlockTower` Archipelago test |
| `src/game/characters/CharacterSave.h` | `CharacterSave::archipelago`, `SaveSlotInfo::archipelago`, `SaveSlots::usable(usize)` |
| `src/game/characters/CharacterSave.cpp` | write/read the JSON flag, stamp on write, refuse mismatched loads, carry the flag into the slot listing |
| `src/game/scenes/SelectLane.cpp` | mark and disable slots whose mode does not match the session |
| `data/text/en.json` | `files.archipelago`, `files.local` labels |
| `tests/game/characters/CharacterSaveTests.cpp` | flag round-trip, legacy default, tag-on-write, refuse-on-load |
| `Doc/10-31-2026_archipelago-progression-items-locations/Spec.md`, `Doc/11-3-2026_mirror-shard-randomizer-locations/Spec.md` | superseded notes on the shard requirements this plan replaces |

---

## Task 0: Baseline the tags this plan touches

Do not start Task 1 on a red baseline. Record every count — the final report compares against them.

- [x] **Step 1: Confirm the branch and a clean tracked tree.**

  ```powershell
  git branch --show-current
  git status --short --untracked-files=no
  ```

  Expected: `feat/archipelago` and no output from `git status`. If the tree is dirty, stop and report the files.

- [x] **Step 2: Build the tests target.**

  ```powershell
  $o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
  $o | Select-String -Pattern "error|FAILED" | Select-Object -First 30
  $o | Select-Object -Last 2
  "exit=$LASTEXITCODE"
  ```

  Use `timeout` 1800000. Expected: ends with `Linking CXX executable bin\tests.exe` (or `ninja: no work to do`) and `exit=0`.

- [x] **Step 3: Baseline `[archipelago]`** (own call, VR §11).

  ```powershell
  $o = & build\windows-ninja-debug\bin\tests.exe "[archipelago]" 2>&1
  "exit=$LASTEXITCODE"
  $o | Select-String "FAILED|passed|failed" | Select-Object -Last 6
  ```

  Expected: `All tests passed (N assertions in M test cases)` and `exit=0`. Write down N and M.

- [x] **Step 4: Baseline `[progression-view]`** (own call).

  ```powershell
  $o = & build\windows-ninja-debug\bin\tests.exe "[progression-view]" 2>&1
  "exit=$LASTEXITCODE"
  $o | Select-String "FAILED|passed|failed" | Select-Object -Last 6
  ```

  Expected: `All tests passed` and `exit=0`. These are the tests the authorized breaking change rewrites.

- [x] **Step 5: Baseline `[game][players][save]`, `[console]` and `[boss-sequence]`** (three separate calls, same shape).

  ```powershell
  $o = & build\windows-ninja-debug\bin\tests.exe "[game][players][save]" 2>&1
  "exit=$LASTEXITCODE"
  $o | Select-String "FAILED|passed|failed" | Select-Object -Last 6
  ```

  Expected for each: `All tests passed` and `exit=0`.

---

## Task 1: `ProgressionState::grantShard` and `ProgressionAccess::active`

Spec FR-010 (the game can grant a shard into the session set), FR-002 (a session flag distinct from the option). No behavior changes yet: nothing reads `active` and nothing calls `grantShard`.

**Files:** `src/engine/archipelago/ProgressionState.h`, `src/engine/archipelago/ProgressionState.cpp`, `tests/engine/archipelago/ProgressionStateTests.cpp`

- [x] **Step 1: Write the failing tests.** Append to `tests/engine/archipelago/ProgressionStateTests.cpp`:

  ```cpp
  TEST_CASE("grantShard records the game's own mirror shards in the session set",
            "[archipelago][progression][shard]") {
      ProgressionState state;
      CHECK(state.grantShard(1));
      CHECK(state.grantShard(9));  // Temple
      CHECK(state.grantShard(10)); // Underworld
      CHECK_FALSE(state.grantShard(1));  // already held
      CHECK_FALSE(state.grantShard(0));  // below the tower's first shard
      CHECK_FALSE(state.grantShard(11)); // the battlefield has no mirror shard
      const ProgressionAccess items = state.access();
      CHECK(items.shardMask == static_cast<uint16_t>((1U << 1) | (1U << 9) | (1U << 10)));
      CHECK_FALSE(items.shards); // granting a shard is not the world turning an option on
  }

  TEST_CASE("grantShard bumps the revision only when the set changes",
            "[archipelago][progression][shard]") {
      ProgressionState state;
      const uint32_t before = state.access().revision;
      REQUIRE(state.grantShard(4));
      CHECK(state.access().revision == before + 1);
      CHECK_FALSE(state.grantShard(4));
      CHECK(state.access().revision == before + 1);
  }
  ```

- [x] **Step 2: Build and confirm the red.**

  ```powershell
  $o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
  $o | Select-String -Pattern "error C|FAILED" | Select-Object -First 10
  $o | Select-Object -Last 2
  "exit=$LASTEXITCODE"
  ```

  Use `timeout` 1800000. Expected: `error C2039: 'grantShard': is not a member of 'gdl::archipelago::ProgressionState'` (or C2660/C2664 on the call) and `exit=2`.

- [x] **Step 3: Implement.**

  In `src/engine/archipelago/ProgressionState.h`, inside `struct ProgressionAccess`, immediately after `bool shards = false;`:

  ```cpp
      // True while the running session is an Archipelago game. Stamped by
      // ArchipelagoClient::progression(), never by ProgressionState. Every shard reader uses this
      // instead of an option flag: the seed decides which shards are locations, not the client
      // (Spec FR-002).
      bool active = false;
  ```

  Also reword the `shards` field comment so nobody reads it as a behaviour switch:

  ```cpp
      // The world's `shard_item_randomization` slot option. Logged for support only; it must not
      // decide shard behaviour (Spec FR-003).
      bool shards = false;
  ```

  In the same header, in `class ProgressionState` after `bool addItem(int64_t itemId);`:

  ```cpp
      // Grants one of the game's own mirror shards into the session set (Spec FR-010): used when
      // the seed does not offer that realm's mirror shard location, and by the developer console.
      // `order` is the tower's shard order, 1 to archipelago::kShardItemCount. True when the bit
      // was new.
      bool grantShard(int32_t order);
  ```

  In `src/engine/archipelago/ProgressionState.cpp`, after `addItem`:

  ```cpp
  bool ProgressionState::grantShard(int32_t order) {
      if (order < 1 || order > kShardItemCount) {
          return false; // the tower, the temple and the battlefield are the only shard orders
      }
      std::lock_guard<std::mutex> guard(m_mutex);
      const bool added = setBit(m_access.shardMask, static_cast<uint16_t>(1U << order));
      if (added) {
          ++m_access.revision;
      }
      return added;
  }
  ```

  `kShardItemCount` and `kShardItemBase` already come from `ProgressionItems.h`, which this `.cpp` includes.

- [x] **Step 4: Build and run green.**

  ```powershell
  $o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
  $o | Select-String -Pattern "error C|FAILED" | Select-Object -First 10
  "exit=$LASTEXITCODE"
  $o = & build\windows-ninja-debug\bin\tests.exe "[archipelago][progression]" 2>&1
  "exit=$LASTEXITCODE"
  $o | Select-String "FAILED|passed|failed" | Select-Object -Last 6
  ```

  Expected: `exit=0` for the build, then `All tests passed` and `exit=0`.

- [x] **Step 5: Format the changed lines and commit.**

  ```powershell
  $cf = "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\Llvm\x64\bin\clang-format.exe"
  foreach ($f in git diff --name-only -- src tests) {
    $lines = (git diff -U0 -- $f | Select-String -Pattern '^@@ ' |
      ForEach-Object { ($_ -split ' ')[2] }) -join ','
    if ($lines) { & $cf --style=file --lines="$lines" $f }
  }
  git diff --stat
  ```

  Expected: only the files you touched appear.

  ```powershell
  git add src/engine/archipelago/ProgressionState.h src/engine/archipelago/ProgressionState.cpp tests/engine/archipelago/ProgressionStateTests.cpp
  git commit -m "feat: let the Archipelago session grant its own mirror shards" -m "ProgressionState::grantShard adds a default shard to the session set and ProgressionAccess gains an `active` session flag. Nothing reads either yet." -m "Jira: none (confirmed by developer)"
  ```

---

## Task 2: Stamp `active` and move every reader onto it

Spec FR-001 (one shard answer in an Archipelago session), FR-002, FR-003 (the option decides nothing), FR-004 (save shard bits are never read in an Archipelago session). **This is the authorized breaking change to `ProgressionViewTests.cpp`.**

**Files:** `src/engine/archipelago/ArchipelagoClient.cpp`, `src/game/players/ProgressionView.h`, `src/game/players/ProgressionView.cpp`, `src/game/level/TowerAccess.cpp`, `src/game/bosses/BossSequence.cpp`, `src/game/console/ConsoleCommands.cpp`, `tests/game/players/ProgressionViewTests.cpp`

- [x] **Step 1: Rewrite the authorized tests first.** In `tests/game/players/ProgressionViewTests.cpp`, replace the assertions that expect the character's own shards when the shard option is off with the new contract. The fixture in that file already builds an Archipelago session (`Seed seed;` selects the mode; `Seed seed(false)` leaves it unselected) and publishes options through `ingestSlotOptionForTest`. Use these:

  ```cpp
  TEST_CASE("an Archipelago session answers with the session set even with the option off",
            "[progression-view][shard]") {
      const Seed seed; // Archipelago mode selected, no slot option published
      CHECK_FALSE(progression().shards); // the world's option is off
      CHECK(progression().active);       // the session still owns shard state
      Relics relics;
      relics.addShard(3); // a shard this session never earned
      CHECK(shardsSeen(relics) == 0);
      CHECK_FALSE(shardSeen(relics, 3));
  }

  TEST_CASE("the session's held shards are mirrored into a save with the option off",
            "[progression-view][shard]") {
      const Seed seed;
      ArchipelagoClient::ingestItemReceivedForTest(1085); // Mountain, tower order 2
      Relics relics;
      REQUIRE(addOwnedShards(relics));
      CHECK(relics.shards == (1U << 2));
      CHECK(relics.pendingShards == (1U << 2)); // newly earned, so the ceremony will play
      CHECK_FALSE(addOwnedShards(relics));      // already mirrored
  }

  TEST_CASE("a local or netplay game keeps the character's own shards", "[progression-view][shard]") {
      const Seed seed(false); // Archipelago mode not selected
      CHECK_FALSE(progression().active);
      Relics relics;
      relics.addShard(5);
      CHECK(shardsSeen(relics) == (1U << 5));
      CHECK(shardSeen(relics, 5));
      CHECK_FALSE(addOwnedShards(relics));
  }
  ```

  Keep every other test in the file unchanged, including `"relicsSeen leaves every other field untouched"`.

- [x] **Step 2: Run the tag and confirm the red.**

  ```powershell
  $o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
  $o | Select-String -Pattern "error C|FAILED" | Select-Object -First 10
  "exit=$LASTEXITCODE"
  $o = & build\windows-ninja-debug\bin\tests.exe "[progression-view]" 2>&1
  "exit=$LASTEXITCODE"
  $o | Select-String "FAILED|passed|failed|ERROR" | Select-Object -First 20
  ```

  Expected: build `exit=0`; the test run reports failures on `progression().active` (it is never stamped) and on the option-off mirror, and `exit` is non-zero.

- [x] **Step 3: Stamp the flag.** In `src/engine/archipelago/ArchipelagoClient.cpp`, replace `progression()` (around `:1169`):

  ```cpp
  ProgressionAccess ArchipelagoClient::progression() {
      const ArchipelagoClient* const client = g_instance.load();
      if (client == nullptr || !client->m_archipelagoModeSelected) {
          return {};
      }
      ProgressionAccess items = client->m_progression.access();
      // An Archipelago session owns shard state for the whole party. The stamp comes from the mode
      // the player chose, not from a slot option, so an outage or a seed that publishes no options
      // cannot hand shard answers back to the character saves (Spec FR-002).
      items.active = true;
      return items;
  }
  ```

- [x] **Step 4: Move the readers.** Four edits:

  `src/game/players/ProgressionView.cpp` — in `shardsSeen`, `relicsSeen` and `addOwnedShards`, change `items.shards` to `items.active`:

  ```cpp
  u16 shardsSeen(const Relics& relics) {
      const ProgressionAccess items = ArchipelagoClient::progression();
      return items.active ? items.shardMask : relics.shards;
  }
  ```

  `src/game/level/TowerAccess.cpp:98` — inside `worldOpen(s32 world, const ProgressionAccess& items)`:

  ```cpp
      const u16 shards = items.active ? items.shardMask : m_shards;
  ```

  `src/game/bosses/BossSequence.cpp:252`:

  ```cpp
      const bool shardsFromItems = archipelago::ArchipelagoClient::progression().active;
  ```

  `src/game/console/ConsoleCommands.cpp:1146` — the status line must count what the player can actually see:

  ```cpp
                                 std::popcount(shardsSeen(progress.relics)),
  ```

  and add the include to the `game/...` block in the same file, keeping the existing alphabetical order (it goes after `game/level/TowerAccess.h`):

  ```cpp
  #include "game/players/ProgressionView.h"
  ```

- [x] **Step 5: Reword the reader documentation.** In `src/game/players/ProgressionView.h`, replace the three doc comments above `shardsSeen`, `shardSeen`/`relicsSeen` and `addOwnedShards`:

  ```cpp
  /**
   * How readers of a character's shards see them. In an Archipelago session the shards are the
   * session's one set for the whole party, whatever the seed's shard option says; in a local or
   * netplay game they are the ones the character earned. The tower's window ceremony, the HUD,
   * the inventory panel, Sumner's hints, the rune meter and the console all read through these.
   */
  u16 shardsSeen(const Relics& relics);

  /** Whether the shard of tower order `order` (0 to 15) is seen. */
  bool shardSeen(const Relics& relics, s32 order);

  /** A copy of `relics` whose shards, and pending shards, are the seen ones. */
  Relics relicsSeen(const Relics& relics);

  /**
   * In an Archipelago session, adds every shard the session holds that the character lacks, as
   * newly earned (so the window ceremony plays on the next return to the tower). True if any was
   * added; always false in a local or netplay game.
   */
  bool addOwnedShards(Relics& relics);
  ```

- [x] **Step 6: Build and run green.**

  ```powershell
  $o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
  $o | Select-String -Pattern "error C|FAILED" | Select-Object -First 10
  "exit=$LASTEXITCODE"
  $o = & build\windows-ninja-debug\bin\tests.exe "[progression-view]" 2>&1
  "exit=$LASTEXITCODE"
  $o | Select-String "FAILED|passed|failed" | Select-Object -Last 6
  ```

  Expected: `exit=0` for the build, then `All tests passed` and `exit=0`.

- [x] **Step 7: Run the consumer tags** (three separate calls, VR §11):

  ```powershell
  $o = & build\windows-ninja-debug\bin\tests.exe "[archipelago]" 2>&1
  "exit=$LASTEXITCODE"
  $o | Select-String "FAILED|passed|failed" | Select-Object -Last 6
  ```

  then the same with `[boss-sequence]`, then with `[levelworld]`.

  Expected: all three `All tests passed`, `exit=0`. If `[archipelago]` fails on one of the three authorized tests, that is Task 3's job — note it and continue. Any other failure: stop and report.

- [x] **Step 8: Format and commit.**

  ```powershell
  git add src/engine/archipelago/ArchipelagoClient.cpp src/game/players/ProgressionView.h src/game/players/ProgressionView.cpp src/game/level/TowerAccess.cpp src/game/bosses/BossSequence.cpp src/game/console/ConsoleCommands.cpp tests/game/players/ProgressionViewTests.cpp
  git commit -m "feat: let the Archipelago session own mirror shards in every session" -m "ProgressionAccess::active replaces the shard_item_randomization option as the switch every shard reader uses, so held shards count with the option off and save shard bits are never read in an Archipelago session. Breaking test change authorized by the developer (I UNDERSTAND): ProgressionViewTests' option-off fallback assertions now assert the session set." -m "Jira: none (confirmed by developer)"
  ```

---

## Task 3: `notifyShardEarned` decides — report, or grant the game's own shard

Spec FR-007 (valid location and connected → report the check), FR-009 (not valid → default award, nothing reported), FR-003 (the option never gates the call), FR-011 (orders with no shard are ignored). **Authorized breaking change to `ArchipelagoLocationCheckTests.cpp:135` and `ArchipelagoProgressionTests.cpp:340`.**

**Files:** `src/engine/archipelago/ArchipelagoClient.h`, `src/engine/archipelago/ArchipelagoClient.cpp`, `tests/engine/archipelago/ArchipelagoLocationCheckTests.cpp`, `tests/engine/archipelago/ArchipelagoProgressionTests.cpp`

- [x] **Step 1: Write the failing tests.** In `tests/engine/archipelago/ArchipelagoLocationCheckTests.cpp`, delete the test `"notifyShardEarned does nothing when shard randomization is off"` (`:135`) and add these in its place. Reuse the file's existing fixture: it exposes `sent` (the vector filled by `setSendObserverForTest`), calls `setConnectStateForTest(ConnectState::Ready)`, and calls `ArchipelagoClient::resetSessionForTest()` at the start of each case.

  ```cpp
  TEST_CASE("notifyShardEarned reports a valid mirror shard location with the option off",
            "[archipelago][check][shard]") {
      ArchipelagoClient::resetSessionForTest();
      sent.clear();
      client.setArchipelagoModeSelected(true);
      client.setConnectStateForTest(ConnectState::Ready);
      ArchipelagoClient::ingestValidLocationsForTest("[25508]"); // Town only
      const auto id = ArchipelagoClient::notifyShardEarned(1);
      REQUIRE(id.has_value());
      CHECK(*id == 25508);
      CHECK(sent == std::vector<int64_t>{25508});
      CHECK(ArchipelagoClient::progression().shardMask == 0); // a reported shard is not granted
  }

  TEST_CASE("notifyShardEarned grants the game's own shard when the seed omits the location",
            "[archipelago][check][shard]") {
      ArchipelagoClient::resetSessionForTest();
      sent.clear();
      client.setArchipelagoModeSelected(true);
      client.setConnectStateForTest(ConnectState::Ready);
      ArchipelagoClient::ingestValidLocationsForTest("[]"); // the seed offers no shard location
      CHECK_FALSE(ArchipelagoClient::notifyShardEarned(1).has_value());
      CHECK(sent.empty()); // nothing is reported for a shard the seed never offered
      CHECK((ArchipelagoClient::progression().shardMask & (1U << 1)) != 0);
      CHECK_FALSE(ArchipelagoClient::notifyShardEarned(1).has_value()); // idempotent
      CHECK((ArchipelagoClient::progression().shardMask & (1U << 1)) != 0);
  }

  TEST_CASE("notifyShardEarned ignores orders with no mirror shard",
            "[archipelago][check][shard]") {
      ArchipelagoClient::resetSessionForTest();
      sent.clear();
      client.setArchipelagoModeSelected(true);
      client.setConnectStateForTest(ConnectState::Ready);
      ArchipelagoClient::ingestValidLocationsForTest("[25508]");
      CHECK_FALSE(ArchipelagoClient::notifyShardEarned(0).has_value());  // the tower
      CHECK_FALSE(ArchipelagoClient::notifyShardEarned(11).has_value()); // the battlefield
      CHECK(sent.empty());
      CHECK(ArchipelagoClient::progression().shardMask == 0);
  }

  TEST_CASE("grantShard is refused outside an Archipelago session", "[archipelago][check][shard]") {
      ArchipelagoClient::resetSessionForTest();
      CHECK_FALSE(ArchipelagoClient::grantShard(1)); // no session selected
      client.setArchipelagoModeSelected(true);
      CHECK(ArchipelagoClient::grantShard(1));
      CHECK_FALSE(ArchipelagoClient::grantShard(11));
      CHECK(ArchipelagoClient::progression().shardMask == (1U << 1));
  }
  ```

- [x] **Step 2: Update the authorized assertion in `ArchipelagoProgressionTests.cpp`.** In `"the seed alone decides which mirror shard locations it uses"` (`:340`), replace the first line's assertion so it checks the session flag rather than the option:

  ```cpp
      REQUIRE_FALSE(ArchipelagoClient::progression().shards); // the option starts off
      CHECK(ArchipelagoClient::progression().active);         // the session owns shards anyway
  ```

- [x] **Step 3: Build and confirm the red.**

  ```powershell
  $o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
  $o | Select-String -Pattern "error C|FAILED" | Select-Object -First 10
  "exit=$LASTEXITCODE"
  ```

  Use `timeout` 1800000. Expected: `error C2039: 'grantShard': is not a member of 'gdl::archipelago::ArchipelagoClient'` and `exit=2`.

- [x] **Step 4: Declare the new API.** In `src/engine/archipelago/ArchipelagoClient.h`, replace the comment above `static std::optional<int64_t> notifyShardEarned(int32_t order);` (`:316`) and add `grantShard` beside it:

  ```cpp
      // Called when a realm boss falls. The seed decides: if this seed offers that realm's mirror
      // shard location the check is reported and the shard comes back as an item; if it does not,
      // the game grants its own mirror shard into the session set and nothing is reported. The
      // world's shard option decides nothing. Orders with no mirror shard (the tower, the
      // battlefield) are ignored. Returns the reported location id, if any (Spec FR-007, FR-009).
      static std::optional<int64_t> notifyShardEarned(int32_t order);

      // Grants one of the game's own mirror shards into the session set. False outside an
      // Archipelago session, for an order with no shard, or when the shard is already held.
      static bool grantShard(int32_t order);
  ```

- [x] **Step 5: Implement.** In `src/engine/archipelago/ArchipelagoClient.cpp`, read `notifyShardEarned` (around `:1244`) and replace its whole body, then add `grantShard` above it:

  ```cpp
  bool ArchipelagoClient::grantShard(int32_t order) {
      ArchipelagoClient* const client = g_instance.load();
      if (client == nullptr || !client->m_archipelagoModeSelected) {
          return false;
      }
      if (!client->m_progression.grantShard(order)) {
          return false;
      }
      log::info("Archipelago: Mirror shard granted by the game (order {})", order);
      return true;
  }

  std::optional<int64_t> ArchipelagoClient::notifyShardEarned(int32_t order) {
      ArchipelagoClient* const client = g_instance.load();
      if (client == nullptr || !client->m_archipelagoModeSelected) {
          return std::nullopt;
      }
      const int64_t locationId = shardLocationId(order);
      if (locationId == 0) {
          return std::nullopt; // the tower and the battlefield have no mirror shard
      }
      if (!client->isValidLocation(locationId)) {
          grantShard(order); // the seed never offered this shard: the game keeps its own
          return std::nullopt;
      }
      if (client->connectState() != ConnectState::Ready) {
          // The seed does offer this location, so the shard must come back as an item. Report it
          // when the connection returns (Spec FR-008); granting it here would hand out an item the
          // server still owes.
          client->m_deferredShards.fetch_or(static_cast<uint16_t>(1U << order),
                                           std::memory_order_relaxed);
          log::info("Archipelago: Mirror shard check deferred until the connection is ready "
                    "(location {})",
                    locationId);
          return std::nullopt;
      }
      const auto detected = client->detectLocation(locationId);
      if (detected) {
          client->checkLocation(*detected);
      }
      return detected;
  }
  ```

  `m_deferredShards` is added in Task 4; if you build before Task 4, expect one `error C2039: 'm_deferredShards'` — in that case do Task 4's header edit now and continue.

- [x] **Step 6: Build and run green.**

  ```powershell
  $o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
  $o | Select-String -Pattern "error C|FAILED" | Select-Object -First 10
  "exit=$LASTEXITCODE"
  $o = & build\windows-ninja-debug\bin\tests.exe "[archipelago][check]" 2>&1
  "exit=$LASTEXITCODE"
  $o | Select-String "FAILED|passed|failed" | Select-Object -Last 6
  ```

  Expected: `exit=0` for the build, then `All tests passed` and `exit=0`.

- [x] **Step 7: Run `[archipelago][progression]`** (own call). Expected: `All tests passed`, `exit=0`.

- [x] **Step 8: Format and commit.**

  ```powershell
  git add src/engine/archipelago/ArchipelagoClient.h src/engine/archipelago/ArchipelagoClient.cpp tests/engine/archipelago/ArchipelagoLocationCheckTests.cpp tests/engine/archipelago/ArchipelagoProgressionTests.cpp
  git commit -m "feat: decide mirror shard reporting from the seed, not the shard option" -m "notifyShardEarned reports the location when the seed offers it and grants the game's own mirror shard into the session set when it does not. shard_item_randomization is now log-only. Breaking test changes authorized by the developer (I UNDERSTAND): the option-off notifyShardEarned test and the progression().shards assertion in the seed-decides test." -m "Jira: none (confirmed by developer)"
  ```

---

## Task 4: Defer a shard earned while the connection is down

Spec FR-008 (defer, then report when the connection returns), FR-014 (a new seed clears the deferred set), AC-13, AC-14, AC-18.

**Files:** `src/engine/archipelago/ArchipelagoClient.h`, `src/engine/archipelago/ArchipelagoClient.cpp`, `tests/engine/archipelago/ArchipelagoLocationCheckTests.cpp`

- [x] **Step 1: Write the failing test.** Append to `tests/engine/archipelago/ArchipelagoLocationCheckTests.cpp`, using the same fixture as Task 3:

  ```cpp
  TEST_CASE("a shard earned while the connection is down is reported when it returns",
            "[archipelago][check][shard]") {
      ArchipelagoClient::resetSessionForTest();
      sent.clear();
      client.setArchipelagoModeSelected(true);
      client.setConnectStateForTest(ConnectState::Ready);
      ArchipelagoClient::ingestValidLocationsForTest("[25508]");
      client.setConnectStateForTest(std::nullopt); // the socket drops; the location list survives
      CHECK_FALSE(ArchipelagoClient::notifyShardEarned(1).has_value());
      CHECK(sent.empty());
      CHECK(ArchipelagoClient::progression().shardMask == 0); // offered by the seed: not granted
      client.drainDeferredShardsForTest();
      CHECK(sent.empty()); // still offline: nothing to report yet
      client.setConnectStateForTest(ConnectState::Ready);
      client.drainDeferredShardsForTest();
      CHECK(sent == std::vector<int64_t>{25508});
      client.drainDeferredShardsForTest();
      CHECK(sent == std::vector<int64_t>{25508}); // the deferred set is empty now
  }

  TEST_CASE("a new seed clears deferred shard checks", "[archipelago][check][shard]") {
      ArchipelagoClient::resetSessionForTest();
      sent.clear();
      client.setArchipelagoModeSelected(true);
      client.setConnectStateForTest(ConnectState::Ready);
      ArchipelagoClient::ingestValidLocationsForTest("[25508]");
      client.setConnectStateForTest(std::nullopt);
      CHECK_FALSE(ArchipelagoClient::notifyShardEarned(1).has_value());
      ArchipelagoClient::ingestItemClearForTest(); // the Connected packet of the new session
      client.setConnectStateForTest(ConnectState::Ready);
      client.drainDeferredShardsForTest();
      CHECK(sent.empty()); // the old seed's shard is not reported into the new one
  }
  ```

- [x] **Step 2: Build and confirm the red.**

  ```powershell
  $o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
  $o | Select-String -Pattern "error C|FAILED" | Select-Object -First 10
  "exit=$LASTEXITCODE"
  ```

  Use `timeout` 1800000. Expected: `error C2039: 'drainDeferredShardsForTest': is not a member of ...` and `exit=2`.

- [x] **Step 3: Add the state and the hook.** In `src/engine/archipelago/ArchipelagoClient.h`, in the `TEST ONLY` block after `void ingestItemClearForTest();`:

  ```cpp
      // Runs the deferred mirror shard pass a game frame would run. Tests use it instead of
      // waiting for updateDebugInfo.
      void drainDeferredShardsForTest() { reportDeferredShards(); }
  ```

  In the private members block, next to the four randomization `std::atomic<bool>` flags:

  ```cpp
      // Mirror shard orders earned while the connection was down, by tower order. Set on the game
      // thread when a boss falls, cleared on the network thread when a new session's Connected
      // packet wipes the session, drained on the game thread (Spec FR-008, FR-014).
      std::atomic<uint16_t> m_deferredShards{0};
  ```

  Also declare, in the private method area next to `void checkLocation(int64_t locationId, bool obtained);`:

  ```cpp
      // Reports mirror shard checks that were deferred while the connection was down.
      void reportDeferredShards();
  ```

- [x] **Step 4: Implement the drain.** In `src/engine/archipelago/ArchipelagoClient.cpp`, add after `notifyShardEarned`:

  ```cpp
  void ArchipelagoClient::reportDeferredShards() {
      const uint16_t deferred = m_deferredShards.exchange(0, std::memory_order_relaxed);
      if (deferred == 0) {
          return;
      }
      if (connectState() != ConnectState::Ready) {
          m_deferredShards.fetch_or(deferred, std::memory_order_relaxed); // still offline
          return;
      }
      for (s32 order = 1; order <= kShardItemCount; ++order) {
          if ((deferred & static_cast<uint16_t>(1U << order)) == 0) {
              continue;
          }
          const auto detected = detectLocation(shardLocationId(order));
          if (detected) {
              checkLocation(*detected);
          }
      }
      log::info("Archipelago: Deferred mirror shard checks resolved ({})", std::popcount(deferred));
  }
  ```

  Add `#include <bit>` to the standard-library include block of `ArchipelagoClient.cpp` if it is not already there (`std::popcount`).

- [x] **Step 5: Run it every frame and clear it with the session.** In `ArchipelagoClient::updateDebugInfo()` (around `:1267`), insert the call between `pumpReceipts();` and the `m_debugInfoPrinted` early return, so it runs whether or not the debug line has been printed:

  ```cpp
      pollScouts();
      pumpReceipts();
      reportDeferredShards();
  ```

  In `onItemClear()` (around `:915`), next to the other session resets:

  ```cpp
      m_deferredShards.store(0, std::memory_order_relaxed);
  ```

- [x] **Step 6: Build and run green.**

  ```powershell
  $o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
  $o | Select-String -Pattern "error C|FAILED" | Select-Object -First 10
  "exit=$LASTEXITCODE"
  $o = & build\windows-ninja-debug\bin\tests.exe "[archipelago][check]" 2>&1
  "exit=$LASTEXITCODE"
  $o | Select-String "FAILED|passed|failed" | Select-Object -Last 6
  ```

  Expected: `exit=0` for the build, then `All tests passed` and `exit=0`.

- [x] **Step 7: Format and commit.**

  ```powershell
  git add src/engine/archipelago/ArchipelagoClient.h src/engine/archipelago/ArchipelagoClient.cpp tests/engine/archipelago/ArchipelagoLocationCheckTests.cpp
  git commit -m "feat: defer mirror shard checks earned while the connection is down" -m "A boss defeated offline parks its shard order in m_deferredShards; updateDebugInfo reports it once the connection is Ready again, and the Connected packet of a new session clears it." -m "Jira: none (confirmed by developer)"
  ```

---

## Task 5: The developer console grants shards into the session set

Spec FR-006: in an Archipelago session `unlockTower` must not write shard bits into the save, because no reader would see them.

**Files:** `src/game/console/ConsoleCommands.cpp`, `tests/game/console/ConsoleCommandsTests.cpp`

- [x] **Step 1: Write the failing test.** Append to `tests/game/console/ConsoleCommandsTests.cpp` (that file already calls `ConsoleCommands::unlockTower(save)` on a `CharacterSave`). Add `#include "engine/archipelago/ArchipelagoClient.h"` and `#include "game/level/TowerAccess.h"` if the file lacks them.

  ```cpp
  TEST_CASE("unlockTower puts mirror shards in the session during an Archipelago game",
            "[console][unlock-tower][shard]") {
      ArchipelagoClient::resetSessionForTest();
      {
          ArchipelagoClient client; // a session client that never connects
          client.markActive();
          client.setArchipelagoModeSelected(true);
          CharacterSave save;
          save.name = "HERO";
          ConsoleCommands::unlockTower(save);
          CHECK(save.progress().relics.shards == 0); // the save is not the shard answer here
          CHECK(ArchipelagoClient::progression().shardMask == TowerAccess::kBattlefieldShards);
      }
      ArchipelagoClient::resetSessionForTest();
      CharacterSave save;
      save.name = "HERO";
      ConsoleCommands::unlockTower(save);
      CHECK(save.progress().relics.shards == TowerAccess::kBattlefieldShards); // a local game
      CHECK(ArchipelagoClient::progression().shardMask == 0);
  }
  ```

  `markActive()` and `setArchipelagoModeSelected` are the same hooks `tests/game/players/ProgressionViewTests.cpp` uses. `TowerAccess::kBattlefieldShards` is `0x7FE`, so the expected mask is bits 1 to 10.

- [x] **Step 2: Build and run, and confirm the red.**

  ```powershell
  $o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
  $o | Select-String -Pattern "error C|FAILED" | Select-Object -First 10
  "exit=$LASTEXITCODE"
  $o = & build\windows-ninja-debug\bin\tests.exe "[console][unlock-tower]" 2>&1
  "exit=$LASTEXITCODE"
  $o | Select-String "FAILED|passed|failed|ERROR" | Select-Object -First 20
  ```

  Expected: build `exit=0`; the run fails on `save.progress().relics.shards == 0` and on `progression().shardMask`, with a non-zero `exit`.

- [x] **Step 3: Implement.** In `src/game/console/ConsoleCommands.cpp`, inside `unlockTower` (around `:1160`), replace the shard loop:

  ```cpp
      // In an Archipelago session the shard answer is the session's set, so the console grants
      // there; writing save bits would be invisible to every reader (Spec FR-006).
      const bool archipelago = archipelago::ArchipelagoClient::progression().active;
      for (s32 order = 1; (TowerAccess::kBattlefieldShards >> order) != 0; ++order) {
          if ((TowerAccess::kBattlefieldShards & (1U << order)) == 0) {
              continue;
          }
          if (archipelago) {
              archipelago::ArchipelagoClient::grantShard(order);
          } else {
              progress.relics.addShard(order);
          }
      }
  ```

  Add `#include "engine/archipelago/ArchipelagoClient.h"` to the include block if it is not present. In this file the `game/...` includes start at `game/characters/ClassData.h`; the engine include goes in its own block before them, matching how other `game/` translation units order them.

- [x] **Step 4: Build and run green.**

  ```powershell
  $o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
  $o | Select-String -Pattern "error C|FAILED" | Select-Object -First 10
  "exit=$LASTEXITCODE"
  $o = & build\windows-ninja-debug\bin\tests.exe "[console]" 2>&1
  "exit=$LASTEXITCODE"
  $o | Select-String "FAILED|passed|failed" | Select-Object -Last 6
  ```

  Expected: `exit=0` for the build, then `All tests passed` and `exit=0`.

- [x] **Step 5: Format and commit.**

  ```powershell
  git add src/game/console/ConsoleCommands.cpp tests/game/console/ConsoleCommandsTests.cpp
  git commit -m "feat: the console unlocks the tower through the Archipelago shard set" -m "Jira: none (confirmed by developer)"
  ```

---

## Task 6: Tag saves so Archipelago progress cannot cross into another mode

Spec FR-021 (the flag in the save JSON, no format version bump), FR-022 (the slot listing carries it), FR-023 (load refused in both directions, surfaced to the player), FR-024 (vanilla save rules unchanged), G7, AC-10, AC-10b, AC-10c.

**Files:** `src/game/characters/CharacterSave.h`, `src/game/characters/CharacterSave.cpp`, `src/game/scenes/SelectLane.cpp`, `data/text/en.json`, `tests/game/characters/CharacterSaveTests.cpp`

- [x] **Step 1: Write the failing tests.** Append to `tests/game/characters/CharacterSaveTests.cpp`. Reuse the temporary-directory pattern from the existing `"save slots list, write and read the directory"` test (`:313`) — a `std::filesystem::temp_directory_path()` folder with a unique name, removed at the end. Add `#include "engine/archipelago/ArchipelagoClient.h"` if the file lacks it.

  ```cpp
  TEST_CASE("the archipelago flag round-trips and old saves read as local",
            "[game][players][save][archipelago]") {
      CharacterSave save;
      save.name = "HERO";
      CHECK_FALSE(CharacterSave::fromJson(save.toJson()).archipelago); // written before the flag
      save.archipelago = true;
      CHECK(CharacterSave::fromJson(save.toJson()).archipelago);
      const std::string legacy = R"({"name":"HERO","character":0})";
      CHECK_FALSE(CharacterSave::fromJson(legacy).archipelago); // a save from before this feature
  }

  TEST_CASE("an Archipelago session tags the save it writes and a local session refuses it",
            "[game][players][save][archipelago]") {
      const auto directory = std::filesystem::temp_directory_path() / "gdl_save_tag_test";
      std::filesystem::remove_all(directory);
      SaveSlots slots;
      REQUIRE(slots.open(directory, 4));
      slots.refresh();
      CharacterSave save;
      save.name = "HERO";
      {
          ArchipelagoClient client;
          client.markActive();
          client.setArchipelagoModeSelected(true);
          REQUIRE(slots.write(0, save));
          CHECK(slots.slot(0).archipelago);       // the listing knows (FR-022)
          CHECK(slots.usable(0));                 // same mode as the session
          CharacterSave loaded;
          CHECK(slots.load(0, loaded));           // an Archipelago save loads here
          CHECK(loaded.archipelago);
          client.setArchipelagoModeSelected(false); // the player starts a local game
          CHECK_FALSE(slots.usable(0));
          CharacterSave refused;
          CHECK_FALSE(slots.load(0, refused));    // refused in the other direction (FR-023)
      }
      ArchipelagoClient::resetSessionForTest();
      std::filesystem::remove_all(directory);
  }
  ```

- [x] **Step 2: Build and confirm the red.**

  ```powershell
  $o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
  $o | Select-String -Pattern "error C|FAILED" | Select-Object -First 10
  "exit=$LASTEXITCODE"
  ```

  Use `timeout` 1800000. Expected: `error C2039: 'archipelago': is not a member of 'gdl::game::CharacterSave'` and `exit=2`.

- [x] **Step 3: Add the fields.** In `src/game/characters/CharacterSave.h`, in `struct CharacterSave` after `bool autoAttack = true;`:

  ```cpp
      // True when an Archipelago session wrote this save. Archipelago progress must never be
      // carried into a local or netplay game (netplay desync guard, Spec FR-021).
      bool archipelago = false;
  ```

  In `struct SaveSlotInfo` after `s32 color = 0;`:

  ```cpp
      bool archipelago = false; // the save in this slot came from an Archipelago session
  ```

  In `class SaveSlots`, next to `bool load(usize index, CharacterSave& out) const;`:

  ```cpp
      // Whether this slot's save may be loaded by the running session: an Archipelago save belongs
      // to an Archipelago game and a local save to a local or netplay game (Spec FR-023).
      bool usable(usize index) const;
  ```

- [x] **Step 4: Read and write the flag.** In `src/game/characters/CharacterSave.cpp`:

  In `CharacterSave::toJson()` (around `:285`), next to the other top-level `root[...]` writes:

  ```cpp
      root["archipelago"] = archipelago;
  ```

  In `CharacterSave::fromJson()` (around `:309`), beside the other `root.value(...)` reads so a save written before this feature reads as local:

  ```cpp
      save.archipelago = root.value("archipelago", false);
  ```

  Do **not** change `kSaveFormatVersion` (still `1`): the field is optional in both directions.

- [x] **Step 5: Add the mode helper and stamp the flag on write.** In `src/game/characters/CharacterSave.cpp`, add an anonymous-namespace helper just above `SaveSlots::write` (around `:486`). The engine include is not in this file yet, so add `#include "engine/archipelago/ArchipelagoClient.h"` to the include block:

  ```cpp
  namespace {
  // Whether the running session is an Archipelago game. Null when no session client exists, which
  // is the local and netplay case (Spec FR-021).
  bool archipelagoSession() {
      const ArchipelagoClient* const client = ArchipelagoClient::current();
      return client != nullptr && client->archipelagoModeSelected();
  }
  } // namespace
  ```

  `ArchipelagoClient::current()` returns a non-const `ArchipelagoClient*` (used the same way at `src/game/scenes/TitleScene.cpp:72`); binding it to a `const ArchipelagoClient*` is fine.

  Inside `SaveSlots::write(usize index, const CharacterSave& save)` (around `:486`), stamp the flag on the copy that is written to disk, so the caller's save is untouched:

  ```cpp
      CharacterSave stamped = save;
      stamped.archipelago = archipelagoSession();
      if (!replaceTextFile(path(index), stamped.toJson())) {
          return false;
      }
  ```

  Replace the existing `replaceTextFile(path(index), save.toJson())` call with that block, and set `m_slots[index].archipelago = stamped.archipelago;` where the function updates the cached `SaveSlotInfo` fields.

- [x] **Step 6: Carry the flag into the slot listing and refuse mismatched loads.** In `SaveSlots::refresh()` (around `:409-432`), where each existing slot's `name`, `character` and `color` are read from the parsed save, also set:

  ```cpp
          info.archipelago = save.archipelago;
  ```

  In `SaveSlots::load(usize index, CharacterSave& out) const` (around `:473`), after the `exists` guard and before parsing:

  ```cpp
      // An Archipelago save holds progress a local or netplay game was never given, and a local
      // save holds shards and levels an Archipelago session does not own. Either direction breaks
      // the mode's own rules, and netplay would desync (Spec FR-023).
      if (m_slots[index].archipelago != archipelagoSession()) {
          log::warn("Archipelago: slot {} is a {} save; the running session is {}", index + 1,
                    m_slots[index].archipelago ? "Archipelago" : "local",
                    archipelagoSession() ? "Archipelago" : "local");
          return false;
      }
  ```

  Add `usable()` next to it:

  ```cpp
  bool SaveSlots::usable(usize index) const {
      return index < m_slots.size() && m_slots[index].exists &&
             m_slots[index].archipelago == archipelagoSession();
  }
  ```

- [x] **Step 7: Surface it in the load list.** In `src/game/scenes/SelectLane.cpp`, inside `openListMenu(State state)` (around `:270-295`), where each `MenuItem` is built from a `SaveSlotInfo`, mark the mismatched slots and disable them. The existing code is `item.text = info.exists ? info.name : std::string(text(info.occupied ? "files.unreadable" : "select.empty"));` and `item.enabled = state == State::SavePick || info.exists;` — extend it:

  ```cpp
      // A save written by the other mode is shown but not selectable, so the player can see why
      // the slot is dead (Spec FR-023).
      const bool mismatched = info.exists && !m_saves.usable(i);
      if (mismatched) {
          item.text = info.name + " (" + std::string(text(info.archipelago ? "files.archipelago"
                                                                           : "files.local")) + ")";
      }
      item.enabled = state == State::SavePick || (info.exists && !mismatched);
  ```

  `SelectLane` holds the `SaveSlots` as `m_saves` (it already reads `m_saves.slot(i)` in this loop). If the member has a different name in that scope, use whatever `m_saves.slot(i)` is called through.

  Add the two labels to `data/text/en.json` next to `"files.unreadable"`:

  ```json
  "files.archipelago": "ARCHIPELAGO SAVE",
  "files.local": "NOT ARCHIPELAGO",
  ```

- [x] **Step 8: Build and run green.**

  ```powershell
  $o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
  $o | Select-String -Pattern "error C|FAILED" | Select-Object -First 10
  "exit=$LASTEXITCODE"
  $o = & build\windows-ninja-debug\bin\tests.exe "[game][players][save]" 2>&1
  "exit=$LASTEXITCODE"
  $o | Select-String "FAILED|passed|failed" | Select-Object -Last 6
  ```

  Expected: `exit=0` for the build, then `All tests passed` and `exit=0`.

- [x] **Step 9: Run `[game][players]` and `[game][auto-save]`** (two separate calls, VR §11). Expected: `All tests passed`, `exit=0` each. If the auto-save tag is not registered under that name, run the tag printed by `tests/game/characters/AutoSaveTests.cpp` instead.

- [x] **Step 10: Format and commit.**

  ```powershell
  git add src/game/characters/CharacterSave.h src/game/characters/CharacterSave.cpp src/game/scenes/SelectLane.cpp data/text/en.json tests/game/characters/CharacterSaveTests.cpp
  git commit -m "feat: tag saves written by an Archipelago session and refuse cross-mode loads" -m "CharacterSave carries an archipelago flag in the JSON (format version stays 1), SaveSlots records it per slot, refuses a load whose mode does not match the running session, and SelectLane marks the dead slot." -m "Jira: none (confirmed by developer)"
  ```

---

## Task 7: Mark the superseded shard rules in the earlier documents

Spec §0 names two documents whose shard rules this feature replaces. Their IDs and location names stay valid — only the option-gating sentences change.

**Files:** `Doc/10-31-2026_archipelago-progression-items-locations/Spec.md`, `Doc/11-3-2026_mirror-shard-randomizer-locations/Spec.md`

- [x] **Step 1: Add the note to the progression-items spec.** In `Doc/10-31-2026_archipelago-progression-items-locations/Spec.md`, directly above requirement FR-013 (the rule that readers use owned shard items when the shard option is on), insert:

  ```markdown
  > **Superseded for mirror shards (2026-11-25)** by
  > `Doc/11-25-2026_archipelago-owned-mirror-shards/Spec.md` v1.3: in any Archipelago session the
  > session's shard set is the answer whether or not `shard_item_randomization` is on, and the
  > option is log-only. The item ids, location ids and names in this document are unchanged.
  ```

- [x] **Step 2: Add the note to the mirror-shard-locations spec.** In `Doc/11-3-2026_mirror-shard-randomizer-locations/Spec.md`, directly above requirement FR-010 (all ten shard locations are always in the table and the export; only the seed's `valid_locations` decides use), insert:

  ```markdown
  > **Extended (2026-11-25)** by `Doc/11-25-2026_archipelago-owned-mirror-shards/Spec.md` v1.3: the
  > ten locations and their ids are unchanged, and a boss defeat now also grants the game's own
  > mirror shard when the seed does not offer that realm's location.
  ```

- [x] **Step 3: Commit the documents.**

  ```powershell
  git add Doc/10-31-2026_archipelago-progression-items-locations/Spec.md Doc/11-3-2026_mirror-shard-randomizer-locations/Spec.md
  git commit -m "docs: mark the superseded mirror shard option rules" -m "Jira: none (confirmed by developer)"
  ```

---

## Task 8: Final verification and report

Follow `Doc/verification-reference.md` §12-§15.

- [x] **Step 1: Confirm the build is clean.**

  ```powershell
  $o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug 2>&1
  $o | Select-String -Pattern "error|FAILED" | Select-Object -First 10
  "exit=$LASTEXITCODE"
  ```

  Expected: `exit=0`.

- [x] **Step 2: Run the touched tags, one tag per call** (VR §11). Each call is its own tool call with `timeout` 1800000, capture `$LASTEXITCODE`, and print only the summary lines:

  ```powershell
  $o = & build\windows-ninja-debug\bin\tests.exe "[archipelago]" 2>&1
  "exit=$LASTEXITCODE"
  $o | Select-String "FAILED|passed|failed" | Select-Object -Last 6
  ```

  Repeat that block for: `[archipelago]`, `[progression-view]`, `[boss-sequence]`, `[levelworld]`, `[console]`, `[game][players][save]`, `[game][players]`.

  Expected: `All tests passed` and `exit=0` for every tag.

- [x] **Step 3: Run the full suite once** (VR §15).

  ```powershell
  $o = & build\windows-ninja-debug\bin\tests.exe 2>&1
  "exit=$LASTEXITCODE"
  $o | Select-String "FAILED|test cases:|assertions:" | Select-Object -Last 12
  ```

  Compare against the Task 0 baseline. Any new failure is a regression: stop, report the failing test name and message, and do not continue. Known pre-existing failures are listed in VR §19 — anything not on that list and not in the Task 0 baseline is new.

- [x] **Step 4: Run the script tests.**

  ```powershell
  $o = python scripts/tests.py 2>&1
  "exit=$LASTEXITCODE"
  $o | Select-String "FAILED|OK|Ran " | Select-Object -Last 6
  ```

  Expected: `OK` and `exit=0`.

- [x] **Step 5: Lint the changed files** (VR §13).

  ```powershell
  $env:CLANG_TIDY = "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\Llvm\x64\bin\clang-tidy.exe"
  $o = python scripts/lint.py --changed origin/main --quick --profile fast 2>&1
  "exit=$LASTEXITCODE"
  $o | Select-String -Pattern "error|warning" | Select-Object -First 20
  ```

  Expected: `exit=0`. Fix anything it reports in files this plan touched; do not add suppression comments.

- [x] **Step 6: Tick every box in this plan** and note the baseline and final test counts at the top of the plan file.

- [x] **Step 7: Commit the plan document.**

  ```powershell
  git add Doc/11-25-2026_archipelago-owned-mirror-shards/2026-11-25-archipelago-owned-mirror-shards-plan.md
  git commit -m "docs: implementation plan for Archipelago-owned mirror shards" -m "Jira: none (confirmed by developer)"
  ```

- [x] **Step 8: Report to the developer** — baseline vs final test counts, lint result, every commit made, and the two manual checks that unit tests cannot cover: connect to a seed with `shard_item_randomization` off and confirm a defeated realm boss reports its mirror shard location and the shard arrives as an item; and confirm a realm the seed does not offer still awards its mirror shard and opens its route. Then offer the QA review (`qa-review` skill) before any PR.

---

## Self-review against the spec

| Spec item | Where it is covered |
| --- | --- |
| FR-001 readers answer from the session set | Task 2 Steps 4-6 |
| FR-002 `ProgressionAccess::active`, stamped in `progression()` | Task 1 Step 4, Task 2 Step 3 |
| FR-003 `shard_item_randomization` is log-only | Task 2 Step 1 (test), Task 2 Step 4 (readers), Task 3 Step 5 (`notifyShardEarned`) |
| FR-004 save shard bits are never read in a session | Task 2 Step 4 (`TowerAccess.cpp:98`, `BossSequence.cpp:252`) |
| FR-005 held shards mirrored into not-departed saves | Task 2 Step 4 (`addOwnedShards` guard removed) |
| FR-006 console unlock goes through the session set | Task 2 Step 4 (status line), Task 5 (grant path) |
| FR-007 valid location and Ready → report the check | Task 3 Steps 1, 5 |
| FR-008 deferred while not Ready, drained per frame | Task 4 Steps 1, 3-5 |
| FR-009 not in the list → default award, nothing reported | Task 3 Steps 1, 5 |
| FR-010 default awards are party-wide | Task 1 Step 1 (`grantShard` is one session bit) |
| FR-011 orders with no shard are ignored | Task 3 Step 1 (`grantShard(11)`, `notifyShardEarned(0/11)`) |
| FR-012 server-granted shards count regardless of the list | Task 1 Step 1 (`addItem` unchanged, no list check) |
| FR-013 empty set before seed data arrives | Task 1 Step 1 (`ProgressionState::reset` keeps the set empty) |
| FR-014 one shard set per session, cleared by `clearItems` | Task 1 Step 1 (clear test), Task 4 Step 5 (deferred set cleared too) |
| FR-015 default shards do not survive a new session | Task 1 Step 1 (`clearItems` clears the set) |
| FR-016-020 ceremony unchanged, coverage documented | Task 2 Step 4 (`relicsSeen` / `addOwnedShards` keep the ledger), Task 8 Step 8 manual check |
| FR-021 save flag in JSON, no version bump | Task 6 Steps 1, 3, 4 |
| FR-022 slot listing carries the flag | Task 6 Steps 3, 6 |
| FR-023 cross-mode load refused and surfaced | Task 6 Steps 1, 6, 7 |
| FR-024 vanilla save rules unchanged | Task 6 Step 1 (legacy JSON reads as local), Task 8 Step 3 (full suite) |
| FR-025-027 ids, names and generators unchanged | no code change; Task 7 documents the supersession |
| AC-01-AC-22 | AC-01/02/03 Task 2, AC-04/05/06/07/08 Task 3, AC-09 Task 8 Step 3, AC-10/10b/10c Task 6, AC-11/12 Task 1, AC-13/14/18 Task 4, AC-15/16/17 Task 3, AC-19/20/21 Tasks 1-2, AC-22 Task 5 |

No placeholder, TODO or "similar to Task N" text remains in this plan. Names used consistently: `ProgressionAccess::active`, `ProgressionState::grantShard`, `ArchipelagoClient::grantShard`, `ArchipelagoClient::notifyShardEarned`, `ArchipelagoClient::reportDeferredShards`, `m_deferredShards`, `drainDeferredShardsForTest`, `CharacterSave::archipelago`, `SaveSlotInfo::archipelago`, `SaveSlots::usable`.
