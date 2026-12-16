# Verification Reference (Windows, PowerShell)

Commands that work in this repo, and the mistakes that cost round trips. Read this before building, testing or formatting. Update it when a command fails and you find the fix.

Last verified: 2026-11-02, Windows 11, Visual Studio 18 Community, preset `windows-ninja-debug`. Run every command from the repository root.

## Quick commands

| Goal | Command |
|-|-|
| Build the unit tests | `python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests` |
| Run tests by tag | `build\windows-ninja-debug\bin\tests.exe "[archipelago]"` |
| Run tests by two tags (AND) | `build\windows-ninja-debug\bin\tests.exe "[runestone][levelworld]"` |
| Run tests by name | `build\windows-ninja-debug\bin\tests.exe "part of the test name*"` |
| List test names | `build\windows-ninja-debug\bin\tests.exe --list-tests "[archipelago]"` |
| Format only changed lines | see "Formatting" below |
| Lint | `python scripts/lint.py --changed origin/main --quick --profile fast` (needs clang-tidy, see below) |

## Issues and fixes

### 1. `cmake`, `ninja`, `cl` and `clang-format` are not on the plain PowerShell PATH
- Symptom: `Get-Command` finds `cmake`/`ctest` (in `C:\Program Files\CMake\bin`) but not `ninja`, `cl` or `clang-format`. `VCPKG_ROOT` is empty.
- Fix: run build tools through `python scripts/devenv.py -- <command>`. It loads the Visual Studio developer environment, puts Visual Studio's CMake and Ninja first, and fills in `VCPKG_ROOT`. `python scripts/build.py` does the same and also builds the whole default preset.
- Do not run `cmake --preset ...` or `cmake --build ...` straight from the agent shell.

### 2. The test executable is not at `build/windows-ninja-debug/tests`
- Symptom: older docs and plans say `build/windows-ninja-debug/tests "[tag]"`. That path does not exist.
- Fix: the binary is `build\windows-ninja-debug\bin\tests.exe`.

### 3. Build output is huge and hides errors
- Symptom: a build prints hundreds of `C4099: 'gdl::game::CharacterSave': type name first seen using 'class' now seen using 'struct'` warnings. They are pre-existing noise.
- Fix: capture the output and filter it.
  ```powershell
  $o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
  $o | Select-String -Pattern "error|FAILED" | Select-Object -First 30
  $o | Select-Object -Last 2
  "exit=$LASTEXITCODE"
  ```
  A successful build ends with `[N/N] Linking CXX executable bin\tests.exe` and `exit=0`.
- Timing: changing a widely included header such as `WorldLayout.h` rebuilds about 950 files (several minutes). Changing a `.cpp` and tests rebuilds a few hundred. Avoid touching shared headers more than once; batch header edits before building.

### 4. Windows timeouts
- The shell tool allows at most 1,800,000 ms (30 minutes). A command that runs longer is cut off and reports exit code -1 with no output.
- Pass `timeout` explicitly for builds and test runs. Anything that may exceed 30 minutes must run as a background process (the process-control tool), writing to a log file that you poll.

### 5. `ctest --preset windows-ninja-debug` is far too slow for a full run
- Symptom: the full run did not finish in 30 minutes. There are 4,134 discovered tests, each launching `tests.exe` separately, and individual tests take up to 90 seconds because they load real assets.
- Fix: do not use ctest for a quick check. Run the relevant tags directly with `tests.exe "[tag]"`. Use ctest only as a background job (`-j 8`) when a full run is truly needed, and stop leftover `ctest` and `tests` processes afterward: `Get-Process ctest, tests | Stop-Process -Force`.

### 6. Broad tags are slow
- `"[assets][world]"` matched 100 cases and took about 120 seconds because level tests load real levels. Use the narrowest tag that covers the change (`[runestone]`, `[archipelago]`, `[levelworld]`).
- Tags combine as AND when written back to back: `"[a][b]"`. Use a comma for OR: `"[a],[b]"`.

### 7. PowerShell exit codes with redirected native output
- Symptom: `& tests.exe ... 2>&1 | Select-Object -Last 6` can show `Exit Code: 1` even when the output says `All tests passed`. Merging stderr turns native stderr lines into error records, and the pipeline's last statement decides the code.
- Fix: capture first, then read the code: `$o = & tests.exe "[tag]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-Object -Last 4`. Trust `All tests passed (...)` plus `exit=0`.

### 8. Real-asset tests
- Tests that call `realRoot()` (for example in `ArchipelagoLevelWorldTests.cpp`) use `test::assetOrSkip`. They find the game data on their own even when `assets\unpacked\LEVELS\LEVELG1\WORLDS.PS2` does not exist at that path. A passing run with `Level: placed ... objects` in the log means they ran. Catch2 reports skipped tests; check the summary says `All tests passed` and not `skipped`.

### 9. Test log noise
- Catch2 prints `[ time] info ...` lines from the engine logger. Filter when reading: `$o | Select-String "FAILED|passed|failed"`. Use `-r compact` for one line per assertion result.

### 10. The shell wrapper's own "Exit Code" is not the command's exit code
- Symptom: the `execute_pwsh` wrapper prints its own `Exit Code: 0` for the shell invocation even when the command inside failed. During this feature's TDD, a deliberately failing pre-implementation build (compiler error `C2039`) still showed the wrapper's `Exit Code: 0`, while the command's real status was `$LASTEXITCODE = 2`.
- Fix: never trust the wrapper's "Exit Code" line for build/test success. Always print and read `"exit=$LASTEXITCODE"` as the last statement of the command, exactly as §3 and §7 show, and judge success on that plus the Catch2 `All tests passed` / `Linking CXX executable bin\tests.exe` lines. A failing TDD build showing `exit=2` with a `C2039`/`C2039`-style "is not a member" error is the expected red state, not a tooling failure. A failing test shows a nonzero Catch2 exit (e.g. `exit=42`) with `N failed` in the summary — again the real status, not the wrapper's.

### 11. Running two `tests.exe` tags in one command can hide the second summary
- Symptom: putting two `tests.exe "[tag]"` runs back-to-back in a single command (each capturing to `$o` then printing its summary) sometimes shows only the first tag's `All tests passed` line within the captured output window; the second looks like it produced nothing.
- Fix: run each tag in its own `execute_pwsh` call (its own capture block), or at minimum assign each to a distinct variable and print each summary separately. Both of these were confirmed green this way during this feature: `[levelworld]` (16 cases) and `[archipelago]` (226 cases).

### 12. A subagent's shell may not have the VS build/format tools on PATH at all
- Symptom: a reviewer/subagent running `ninja`/`clang-format`/`cmake` directly gets "not found", even though `python scripts/devenv.py -- ...` would work. Observed when a code-quality review tried to recompile.
- Fix: for a review, static inspection is sufficient when the change is an exact structural clone of already-compiling code; leave the authoritative build/test to the implementer (who runs through `scripts/devenv.py`). If a subagent must build, it MUST go through `python scripts/devenv.py -- <command>` like everyone else (see §1) — a bare `ninja`/`cmake` will fail.

## Formatting

- `clang-format` is not on PATH. Use the Visual Studio copy: `C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\Llvm\x64\bin\clang-format.exe` (version 22.1.3). There is also an `ARM64` folder; use `x64`.
- Existing files already contain formatting differences (for example `clang-format --dry-run` reports violations at line 1 and in untouched code of `ArchipelagoClient.cpp`). Formatting a whole file would add unrelated changes to the diff. Format only the lines you changed:
  ```powershell
  $cf = "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\Llvm\x64\bin\clang-format.exe"
  foreach ($f in (git diff --name-only -- src tests)) {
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
  This works for tracked files that already differ from `HEAD`. A new untracked file has no diff; format it whole with `& $cf -i <file>`.
- `python scripts/devenv.py -- where clang-format` prints "Could not find files" because the developer environment does not add the LLVM folder either.

## Lint

- `clang-tidy` is at `C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\Llvm\x64\bin\clang-tidy.exe`. `scripts/lint.py` looks only for `CLANG_TIDY`, PATH, and `C:\Program Files\LLVM\bin\clang-tidy.exe`, so set the variable first: `$env:CLANG_TIDY = "<path above>"`.
- `scripts/lint.py` needs `compile_commands.json` at the repository root. See the notes section for what was observed.

## Git and repository notes

- The working branch for this feature work is `feat/archipelago`. The user directs commits there; there is no Jira ticket requirement for this work unless the user says otherwise.
- Untracked folders that are not part of a change: `.datapkg-cache/`, `.kiro/`, `build_output.txt`, `AGENTS.md`. Stage files by name; do not use `git add .`.
- A `pre-push` hook runs the lint script. `GDL_SKIP_LINT=1` skips it; only use that if the user asks.

## Known pre-existing test failure (not yours)

- `PlaySceneLocalRewindTests.cpp:109`, test case "whole native scenes rewind wrong one to eight tick branches and replay their journal", section `level := "G2"`, fails with `SIGSEGV - Stack overflow` (process exit `-1073741571` = 0xC00000FD).
- Verified 2026-11-02 that it fails on a clean checkout too (stash your changes, rebuild, run the one test; it still crashes). So a single failure in exactly this case is not caused by your change. Confirm it is the only failure, then proceed.
- How to isolate a suspected failure: `git stash push -- src tests`, rebuild the tests target, run the one case, then `git stash pop` and rebuild. If it fails identically without your changes, it is pre-existing.

## Gotcha: wrapping tests.exe in `cmd /c "... & echo exit=%errorlevel%"`

- The `echo` command succeeds, so the appended `exit=` line is `echo`'s status (0), NOT the test run's. A background run wrapped this way logged `exit=0` while one test actually failed.
- Read the Catch2 summary line instead: `Get-Content <log> | Select-String "test cases:|failed|All tests passed"`. A clean run says `All tests passed` or `... | N passed | 0 failed`.

### 13. A TDD red can be a *link* error, not a compile error — and `exit=-1` is still a real red
- Symptom: §10 describes the expected pre-implementation red as a compiler `C2039` ("is not a member") with `$LASTEXITCODE = 2`. When the new method is *declared* in the header but not yet *defined* in the `.cpp`, the test file compiles fine and the red surfaces at link time instead: `error LNK2019: unresolved external symbol ... applyArchipelagoItem ...` followed by `fatal error LNK1120: 1 unresolved externals`, and the build reports `exit=-1` (not 2). The wrapper still printed its own `Exit Code: 0`.
- Fix: treat an `LNK2019`/`LNK1120` unresolved-symbol link failure naming your not-yet-implemented function, with the captured `exit=-1`, as the expected TDD red — same as a `C2039` compile red. Judge on the `FAILED`/`LNK` lines plus the captured `exit=`, never the wrapper's "Exit Code". After adding the definition, the rebuild went green with `exit=0` and `[5/5] Linking CXX executable bin\tests.exe`.
- Timing/fan-out (Task 5, Breakables): editing `Breakables.h` + `Breakables.cpp` + adding one test file and rebuilding `tests` was fast — the failed red build only had to relink, and the green build rebuilt just 5 steps (recompile `Breakables.cpp` + the new test obj, relink `game.lib` and `tests.exe`), each under a minute. `Breakables.h` is a game-layer header with a small include fan-out, nothing like the ~950-file `WorldLayout.h` rebuild in §3.

### 14. The "format changed lines" loop will run clang-format over a changed `CMakeLists.txt` and wreck it
- Symptom: the Formatting-section loop iterates `git diff --name-only -- src tests`. When you edit a `tests/CMakeLists.txt` (e.g. to register a new test file), that path is included, and `& $cf -i --lines=... tests/CMakeLists.txt` runs the C++ formatter over CMake syntax. It does not just touch your changed lines — it reflowed the entire file into deeply-indented garbage (a 166k-char diff, with `set_tests_properties(... PROPERTIES LABELS gpu)` indented off the right edge).
- Fix: never clang-format a `CMakeLists.txt`. Exclude it from the loop (filter the file list to `*.cpp`/`*.h`/`*.cc`/`*.hpp`), or format only real C/C++ sources and leave CMake edits as hand-written. If it already happened: `git checkout -- tests/CMakeLists.txt` to restore, then re-apply your one-line source registration by hand. Verify with `git --no-pager diff -- tests/CMakeLists.txt` that the change is a single `+` line before committing.

### 15. The chest-randomization gate breaks far more existing tests than the plan's single Task 1 edit

- Symptom: after implementing the `chest_randomization` flag exactly per `Doc/11-3-2026_chest-randomization-slot-flag/...-plan.md` Tasks 1–3 (including Step 8's chest early-out in `forEachLevelLocation` and Step 7's gate in `scoutableLocationIds`), the tests target builds clean (`exit=0`, `Linking CXX executable bin\tests.exe`) but `tests.exe "[archipelago]"` reports `241 | 219 passed | 22 failed` with `exit=42`. The plan's Task 1 only anticipated ONE breaking test (the gargoyle-key scouting case in `ArchipelagoProgressionTests.cpp`).
- Root cause: gating chests off-by-default in `forEachLevelLocation` (used by `applyChestOverrides`, `applyOverrides`, `assignedRecordNames`) AND in `scoutableLocationIds` makes every pre-existing test that exercises chest conversion/scouting/record-names *without first enabling `chest_randomization`* fail. These span three files the plan never lists as touched:
  - `tests/engine/archipelago/ArchipelagoClientTests.cpp` (apply-overrides, assignedRecordNames, scouting cases — ~19 assertions near lines 443,469,470,483,517,577,585,594,602,636,708,712,720,730,734,742,780,860,933)
  - `tests/game/screens/ArchipelagoLevelFixturesTests.cpp` (lines 76,78,83,84,85,133 — chest-conversion fixtures)
  - `tests/game/level/ArchipelagoLevelWorldTests.cpp` (lines 156,232,339,340)
- Verification that it is MY change, not pre-existing: `git stash push -- src tests`, rebuild `tests`, run `tests.exe "[archipelago]"` → `All tests passed (45621 assertions in 241 test cases)`, `exit=0`, zero FAILED. `git stash pop`, rebuild → the 22 failures return. So the failures are caused by the feature's default-off gate, not the known `PlaySceneLocalRewind` stack-overflow.
- Fix/workaround: this is a scope/authorization issue, not a tooling issue. The breaking-change authorization and the task instruction ("touch ONLY that one test case; flag nothing else") cover only the single `ArchipelagoProgressionTests.cpp` case. Updating the other 22 tests to enable `chest_randomization` is a wider breaking-test change that needs its own explicit authorization (per `AGENTS.md` "Existing tests are the API contract"). Do NOT silently edit them and do NOT commit a red `[archipelago]` state. Stop and get authorization (or a revised plan) for the full set of contract tests before committing.
- Note on capturing the failure list: on this large tagged run, `$t = tests.exe "[archipelago]" 2>&1` then `$t | Select-String ...` intermittently returned empty output on reruns (the first run's captured FAILED lines + summary were reliable). If a capture comes back empty, trust the first full run's output rather than re-running repeatedly.

### 16. Tags and files added for the generic Archipelago item model
- Tags: `[obj-reader]` (OBJ decoder), `[obj-models]` (`ModelSet` OBJ fallback), `[no-effect]` (pickup kind and ungranted report), `[generic-item]` (record, client pass, level, chest and pickup tests), `[asset-roots]` (includes the Archipelago art root). Run each in its own command (§11).
- `[generic-item][assets]` loads the real G1/G3; check the log shows `replaced RUNEC2 with Archipelago Item [ARCHIPELAGO]` and the summary is not `skipped` (§8).
- The generic art is read from `GDL_TEST_ARCHIPELAGO_ART_DIR` (compile definition, default `assets/archipelago/Items`).
- Python checks: `python -m unittest discover -s tests/scripts -p "test_package.py"` and `-p "test_gen_archipelago_items.py"`. PowerShell reports `Exit Code: 1` for these even on `OK` because unittest writes to stderr; trust the `OK` line.
- `tools/archipelago/gen_archipelago_items.py` writes `src/game/level/ArchipelagoItemTable.cpp`; regenerating must leave `git status` clean for that file.

### 17. Editing any CMakeLists.txt makes the next build fail once at regeneration (resolved 2026-12-15)
- Resolved: the failure came from the APCpp submodule's bundled IXWebSocket. APCpp was replaced by the in-house library in `src/engine/archipelago/Ap*` (IXWebSocket now comes from vcpkg), so this should no longer occur. The history below is kept for reference.
- Symptom: the first build after a `CMakeLists.txt` edit prints `CMake Error at external/APCpp/IXWebSocket/CMakeLists.txt:240 (target_link_libraries)`, `CMake Generate step failed`, `ninja: error: rebuilding 'build.ninja': subcommand failed`, `exit=1`.
- Fix: run the same build command again; occasionally it takes two retries. The retry regenerates cleanly and builds (`exit=0`). Seen on every `CMakeLists.txt` edit (and after a `git stash`/`stash pop` that touches one) on 2026-11-10. Always check `tests.exe`'s `LastWriteTime` moved before trusting a run. In scripts: `if (($o | Select-String 'CMake Error').Count) { <rebuild> }`.
- Do not issue file edits and a build in the same parallel batch: the build can run before the edit lands. Edit first, then build.

### 18. `[assets]` and `[unpacked]` as whole tags exceed 30 minutes
- Running `tests.exe "[assets]"` in the foreground hit the 30-minute tool limit with no output. Run a broad tag or the full suite as a background process writing to a log (`& tests.exe "~[gpu]" -r compact *> build\full-run.log`) and poll it, then stop leftover `tests` processes.

### 19. A full in-process run aborts at a pre-existing crash
- `tests.exe "~[gpu]"` stops with exit `-2147483645` (0x80000003, a debug break) in "shared console rejects invalid values and absent seats without mutation" (`PlaySceneLocalRewindTests.cpp:379`, tag `[native-console-validation]`). Verified 2026-11-10 that a clean checkout crashes there too. Every test after it is skipped by the abort.
- To find which case crashed, stream an XML report: `tests.exe "~[gpu]" -r xml -o build\run.xml`; the last `<TestCase name=...>` without a closing tag is the crash.
- To cover the rest of the suite, exclude that tag: `tests.exe "~[gpu]~[native-console-validation]"` (about 75 minutes; run it in the background).
- Also failing on a clean checkout as of 2026-11-10 (not caused by Archipelago work): "backing out of the options burns the scroll and blanks the controls", "mouse follows Start to Local or Netplay and back preserves title navigation" (TitleSceneTests), "Garm's entrance rides to the boss camera without a floor detour or handoff cut" (PlaySceneTests), "native online endings ignore unanimous skips and retain their last frame at the barrier" (OnlineCompletionTests), "native watchdog profiling retains the exact unprofiled state digest" (NativeAgreementSceneTests).
- Verified 2026-11-28 on a clean checkout of `16d46c66` (not caused by Archipelago work), so the list above is stale rather than complete: "pause dismissal never uploads texture pixels after the background is drawn" and "resuming waits for the native acid scroll and blocks all menu input during it" (`PauseMenuTests.cpp:102`, `:167` — `device.textureUpdates` is one short), "courtyard grunts approach the entrance player" (`LevelOpponentsTests.cpp:362` — 6 grunts where 2 are expected), "G4 exit scenario walks both prerequisite switches and climbs the final stairs" (`PlaySceneG4Tests.cpp:100`), and `ArchipelagoLevelWorldTests.cpp:384` (`"RUNEC2" == "APPLE"`).
- The three cases the 2026-11-10 list already named were re-verified against `16d46c66` on 2026-11-28 and fail there with identical expansions: `PlaySceneTests.cpp:3557` (`REQUIRE( scene.bosses().view().awake )` is false at both 30 and 60 Hz), `NativeAgreementSceneTests.cpp:309` (`profile.samples.size()` is 24 where 23 is expected) and `OnlineCompletionTests.cpp:163` (`elapsed` 1540 against a 1539 tick budget).
- The ~75 minute estimate above is for the machine VR was written on. A full `"~[gpu]~[native-console-validation]"` run took about 2.5 hours on a 2026-11-28 Windows workspace, and `CombatantTests.cpp:1235` (`remove_all: The directory is not empty.: ...\gdl-tests\combatant-families`) fails when another `tests.exe` runs concurrently — never overlap test runs that share the `gdl-tests` scratch directory.
