# Mirror Shard Randomizer Locations Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use subagent-driven-development (recommended) to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Add ten Archipelago locations, one per vanilla mirror shard (tower order 1 to 10), to the generated location table and the exported location list, with a new table-only location type and no change to any existing ID or behavior.

**Architecture:** The existing generator `tools/archipelago/gen_archipelago_locations.py` already adds two non-instance location kinds (beat level, crystal type). It gains a third: one row per shard realm, named `<Realm> - Mirror Shard`, tied to the realm's boss level (the realm's one level whose `bossType` is not -1), ids 25508 to 25517 directly after the crystal block (25501 to 25507). The generator rewrites `ArchipelagoLocations.inc` and `archipelago_locations.json`. C++ gets one new type constant (`kLocationTypeMirrorShard = 8`) and tests. Nothing detects, sends or applies these locations; that is a later story.

**Tech Stack:** Python 3 (`unittest`) for the generator; C++20 with Catch2 for the client tests; CMake + Ninja through `python scripts/devenv.py`.

Source documents (same folder): `intent.md`, `Spec.md`. Verification reference: `Doc/verification-reference.md` (read it first; the numbered pitfalls are cited below as "VR §N").

---

## Ground rules for the implementer

**Process (confirmed by the developer):** no Jira ticket and no pull request. Commit on the current branch `feat/archipelago`. Every commit body ends with `Jira: none (confirmed by developer)`. Stage files by name; never `git add .` or `git add -A` (untracked folders such as `.kiro/`, `.datapkg-cache/`, `AGENTS.md` and `build_output.txt` must stay out of commits).

**Authorized breaking change (exactly one test line):** the developer replied "I UNDERSTAND — this is a breaking change." for the assertion `CHECK(ArchipelagoClient::findLocationById(25508) == nullptr);` in `tests/engine/archipelago/ArchipelagoProgressionTests.cpp` (test case "location lookup by id finds the new kinds and no test levels"). After this work 25508 is the Town shard location. Change only that line (Task 2). If any other existing test fails, **stop and ask the developer**; do not edit it (AGENTS.md "Existing tests are the API contract", and VR §15 describes exactly this trap).

**Verification rules (from `Doc/verification-reference.md`):**

- Run every command from the repository root `c:\Users\levon\Documents\Repos\Gauntlet-Dark-Legacy-PC-Port`.
- Build only through `python scripts/devenv.py -- ...` (VR §1). Never run bare `cmake`, `ninja` or `cl`.
- The test binary is `build\windows-ninja-debug\bin\tests.exe` (VR §2). Do not use `ctest` (VR §5).
- Build output is noisy with `C4099` warnings. Always capture and filter as shown in each step (VR §3).
- The shell wrapper prints its own `Exit Code: 0` even when the inner command failed. Judge success only by the `exit=$LASTEXITCODE` line you print yourself plus the Catch2 or linker lines (VR §10, §7).
- Run one `tests.exe` tag per command call (VR §11). Use the narrowest tag (VR §6). Tags written back to back are AND.
- Pass `timeout` of `1800000` ms to build and test commands (VR §4).
- A red TDD build is either a compiler error (`C2039` "is not a member" or `C2065` "undeclared identifier", exit 2) or a link error (`LNK2019`, exit -1). Both are valid red (VR §10, §13).
- Format only changed C++ lines with the VS `clang-format.exe`, and never over `CMakeLists.txt` (VR "Formatting", VR §14). This plan edits no CMake file.
- The only known pre-existing failure is `PlaySceneLocalRewindTests.cpp:109` ("whole native scenes rewind ..."). It is not in any tag run here.
- Never change a widely included header more than once per build cycle (VR §3). Task 3 edits both headers together for that reason.

**Files:**

| File | Responsibility | Task |
|-|-|-|
| `tools/archipelago/gen_archipelago_locations.py` | Generator: new type, boss-level lookup, shard rows | 1 |
| `tests/scripts/test_gen_archipelago_locations.py` | Generator and export tests | 1, 2 |
| `src/engine/archipelago/ArchipelagoLocations.inc` | Generated table (do not edit by hand) | 2 |
| `assets/archipelago/archipelago_locations.json` | Generated export for the world (do not edit by hand) | 2 |
| `tests/engine/archipelago/ArchipelagoProgressionTests.cpp` | Approved one-line change (Task 2), new C++ tests (Task 3) | 2, 3 |
| `src/engine/archipelago/ProgressionItems.h` | New `kLocationTypeMirrorShard` constant | 3 |
| `src/engine/archipelago/ArchipelagoClient.h` | Comment listing the location types | 3 |
| `Doc/10-31-2026_archipelago-progression-items-locations/2026-10-31-archipelago-progression-items-locations-plan.md` | Follow-up note | 4 |

**The ten rows (single source of truth for every task):**

| Order | Name | ID | Realm file | Level code | Boss title |
|-|-|-|-|-|-|
| 1 | Town - Mirror Shard | 25508 | TOWN | LEVELG5 | Lich |
| 2 | Mountain - Mirror Shard | 25509 | MOUNT | LEVELB6 | Dragon |
| 3 | Castle - Mirror Shard | 25510 | CASTLE | LEVELA5 | Chimera |
| 4 | Sky - Mirror Shard | 25511 | SKY | LEVELK5 | Fiend |
| 5 | Forest - Mirror Shard | 25512 | FOREST | LEVELD5 | Spider |
| 6 | Desert - Mirror Shard | 25513 | DESERT | LEVELC5 | Genie |
| 7 | Ice - Mirror Shard | 25514 | ICE | LEVELI5 | Yeti |
| 8 | Dream - Mirror Shard | 25515 | DREAM | LEVELJ5 | Wraith |
| 9 | Temple - Mirror Shard | 25516 | TEMPLE | LEVELE2 | Altar |
| 10 | Underworld - Mirror Shard | 25517 | HELL | LEVELF2 | Throne |

Each row has instance `-1`, minimum players `0`, type `8`.

---

## Task 0: Baseline (no commit)

Record the state before any change so later failures can be attributed correctly.

- [x] **Step 1: Confirm branch and a clean tracked tree.**

  ```powershell
  git branch --show-current
  git status --short --untracked-files=no
  ```

  Expected: `feat/archipelago`, and no lines from the second command.

- [x] **Step 2: Baseline the generator tests.**

  ```powershell
  $o = python -m unittest tests/scripts/test_gen_archipelago_locations.py 2>&1
  "exit=$LASTEXITCODE"
  $o | Select-Object -Last 4
  ```

  Expected: `Ran 17 tests`, `OK`, `exit=0`.

- [x] **Step 3: Build the tests target.**

  ```powershell
  $o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
  $o | Select-String -Pattern "error|FAILED" | Select-Object -First 30
  $o | Select-Object -Last 2
  "exit=$LASTEXITCODE"
  ```

  Use `timeout` 1800000. Expected: ends with `Linking CXX executable bin\tests.exe` (or `ninja: no work to do`) and `exit=0`.

- [x] **Step 4: Baseline the archipelago tag.**

  ```powershell
  $o = & build\windows-ninja-debug\bin\tests.exe "[archipelago]" 2>&1
  "exit=$LASTEXITCODE"
  $o | Select-String "FAILED|passed|failed" | Select-Object -Last 6
  ```

  Expected: `All tests passed (N assertions in M test cases)` and `exit=0`. Write down N and M.

- [x] **Step 5: Baseline the shard-consumer tag** (own call, VR §11).

  ```powershell
  $o = & build\windows-ninja-debug\bin\tests.exe "[progression-view]" 2>&1
  "exit=$LASTEXITCODE"
  $o | Select-String "FAILED|passed|failed" | Select-Object -Last 6
  ```

  Expected: `All tests passed` and `exit=0`. Write down the counts. These tests cover the vanilla boss shard award with the option on and off (Spec FR-012, AC-9).

If any baseline step is red, stop and report. Do not start Task 1 on a red baseline.

---

## Task 1: Generator support for mirror shard locations

**Files:**

- Modify: `tools/archipelago/gen_archipelago_locations.py`
- Test: `tests/scripts/test_gen_archipelago_locations.py`

The generator is only edited here. Do not run it until Task 2.

- [x] **Step 1: Write the failing tests.**

  In `tests/scripts/test_gen_archipelago_locations.py`, add after the line `GATE_OPENS = {...}` block (after `8: "Dream"}`), the shard constants:

  ```python
  LOCATIONS_INC = SRC / "ArchipelagoLocations.inc"
  SHARD = 8
  # (id, name, export realm, boss level title, level code, realm file) in tower order.
  SHARD_ROWS = [
      (25508, "Town - Mirror Shard", "Town", "Lich", "LEVELG5", "TOWN"),
      (25509, "Mountain - Mirror Shard", "Mountain", "Dragon", "LEVELB6", "MOUNT"),
      (25510, "Castle - Mirror Shard", "Castle", "Chimera", "LEVELA5", "CASTLE"),
      (25511, "Sky - Mirror Shard", "Sky", "Fiend", "LEVELK5", "SKY"),
      (25512, "Forest - Mirror Shard", "Forest", "Spider", "LEVELD5", "FOREST"),
      (25513, "Desert - Mirror Shard", "Desert", "Genie", "LEVELC5", "DESERT"),
      (25514, "Ice - Mirror Shard", "Ice", "Yeti", "LEVELI5", "ICE"),
      (25515, "Dream - Mirror Shard", "Dream", "Wraith", "LEVELJ5", "DREAM"),
      (25516, "Temple - Mirror Shard", "Temple", "Altar", "LEVELE2", "TEMPLE"),
      (25517, "Underworld - Mirror Shard", "Underworld", "Throne", "LEVELF2", "HELL"),
  ]
  ```

  Then, inside `class GeneratorTests`, after `test_crystal_gate_table_size`, add:

  ```python
      def test_boss_level_is_the_realms_only_level_with_a_boss(self):
          wdata = {"levels": [{"name": "G1", "title": "Fields", "bossType": -1},
                              {"name": "G5", "title": "Lich", "bossType": 41}]}
          self.assertEqual(gen.boss_level("TOWN", wdata), ("G5", "Lich"))

      def test_boss_level_refuses_none_or_several(self):
          none = {"levels": [{"name": "G1", "title": "Fields", "bossType": -1}]}
          two = {"levels": [{"name": "G1", "title": "A", "bossType": 3},
                            {"name": "G2", "title": "B", "bossType": 4}]}
          for wdata in (none, two):
              with self.assertRaises(SystemExit):
                  gen.boss_level("TOWN", wdata)

      def test_shard_realm_files_match_the_shard_items(self):
          names = [gen.REALM_NAMES[realm] for realm in gen.SHARD_REALM_FILES]
          self.assertEqual(names, list(gen.SHARD_REALMS))
          self.assertEqual(gen.TYPE_SHARD, 8)

      def test_real_realm_data_gives_the_ten_boss_levels(self):
          found = []
          for realm in gen.SHARD_REALM_FILES:
              path = gen.UNPACKED / "wdata" / f"{realm}.json"
              level, title = gen.boss_level(realm, json.loads(path.read_text(encoding="utf-8")))
              found.append((realm, level, title))
          expected = [(row[5], row[4][len("LEVEL"):], row[3]) for row in SHARD_ROWS]
          self.assertEqual(found, expected)
  ```

- [x] **Step 2: Run the tests to verify they fail.**

  ```powershell
  $o = python -m unittest tests/scripts/test_gen_archipelago_locations.py 2>&1
  "exit=$LASTEXITCODE"
  $o | Select-String "ERROR|FAIL|AttributeError|Ran " | Select-Object -First 12
  ```

  Expected: `exit=1`, four errors, each an `AttributeError` such as `module 'gen_archipelago_locations' has no attribute 'boss_level'` or `... 'SHARD_REALM_FILES'`.

- [x] **Step 3: Implement the generator changes.** Make these six edits to `tools/archipelago/gen_archipelago_locations.py`.

  **3a. Docstring, kinds list.** Replace

  ```
                    Gate 1 (the Town's 15 crystals, found only in the tower) has no location.
  ```

  with

  ```
                    Gate 1 (the Town's 15 crystals, found only in the tower) has no location.
    mirror shard    one per tower order 1 to 10 (the vanilla boss shards), named "<Realm> - Mirror
                    Shard" after the boss's realm and tied to that realm's boss level (the one
                    level whose record names a boss). Ids follow the crystal-type block.
  ```

  **3b. Docstring, type list.** Replace

  ```
                      7 gargoyle key (the JSON copy also names its statue in "gargoyle").
  ```

  with

  ```
                      7 gargoyle key (the JSON copy also names its statue in "gargoyle"),
                      8 mirror shard.
  ```

  (Keep the exact leading spaces of the original line; only the text changes.)

  **3c. Constants.** Replace `TYPE_GARGOYLE = 7` with

  ```python
  TYPE_GARGOYLE = 7
  TYPE_SHARD = 8
  ```

  Replace the line `                "Underworld")  # the tower's order, bit 1 to 10` with

  ```python
                  "Underworld")  # the tower's order, bit 1 to 10
  # The realm data file of each shard realm, in the same order as SHARD_REALMS.
  SHARD_REALM_FILES = ("TOWN", "MOUNT", "CASTLE", "SKY", "FOREST", "DESERT", "ICE", "DREAM",
                       "TEMPLE", "HELL")
  NO_BOSS = -1  # a level record's bossType when the level has no boss
  ```

  **3d. `boss_level`.** Replace the line `def add_location(rows: list[str], entries: list[dict], names: set[str], *, name: str,` with

  ```python
  def boss_level(realm: str, wdata: dict) -> tuple[str, str]:
      """(level name such as "G5", on-screen title) of the realm's one level whose record names a boss."""
      bosses = [(lv["name"], lv["title"]) for lv in wdata["levels"]
                if int(lv["bossType"]) != NO_BOSS]
      if len(bosses) != 1:
          sys.exit(f"realm {realm} has {len(bosses)} boss levels; expected exactly one")
      return bosses[0]


  def add_location(rows: list[str], entries: list[dict], names: set[str], *, name: str,
  ```

  **3e. `add_shard_locations`.** Replace the line `def progression_items(level_rows: list[dict]) -> list[dict]:` with

  ```python
  def add_shard_locations(rows: list[str], entries: list[dict], names: set[str],
                          first_id: int) -> None:
      """One mirror shard location per tower order 1 to 10, ids from `first_id` in tower order."""
      for order, realm in enumerate(SHARD_REALM_FILES, start=1):
          path = UNPACKED / "wdata" / f"{realm}.json"
          level, title = boss_level(realm, json.loads(path.read_text(encoding="utf-8")))
          add_location(rows, entries, names, name=f"{REALM_NAMES[realm]} - Mirror Shard",
                       location_id=first_id + order - 1, instance=-1,
                       level_code=f"LEVEL{level}", min_players=0, realm=realm, title=title,
                       kind=TYPE_SHARD)


  def progression_items(level_rows: list[dict]) -> list[dict]:
  ```

  **3f. Call it in `main` and update the written header.** Replace

  ```python
                       kind=TYPE_CRYSTALS)
      OUTPUT.write_text(
  ```

  with

  ```python
                       kind=TYPE_CRYSTALS)
      add_shard_locations(rows, entries, names, crystal_base + len(CRYSTAL_GATES))
      OUTPUT.write_text(
  ```

  and replace `"6 = crystal type, 7 = gargoyle key.\n"` with `"6 = crystal type, 7 = gargoyle key, 8 = mirror shard.\n"`.

- [x] **Step 4: Run the tests to verify they pass.**

  ```powershell
  $o = python -m unittest tests/scripts/test_gen_archipelago_locations.py 2>&1
  "exit=$LASTEXITCODE"
  $o | Select-Object -Last 4
  ```

  Expected: `Ran 21 tests`, `OK`, `exit=0`. The test `test_real_realm_data_gives_the_ten_boss_levels` reads `assets/unpacked/wdata`; if it errors on a missing file, the unpacked assets are absent and the developer must be told (the existing `test_randomizable_level_count` has the same dependency).

- [x] **Step 5: Confirm the generator output is untouched so far.**

  ```powershell
  git status --short --untracked-files=no
  ```

  Expected: only `tools/archipelago/gen_archipelago_locations.py` and `tests/scripts/test_gen_archipelago_locations.py`.

- [x] **Step 6: Commit.**

  ```powershell
  git add tools/archipelago/gen_archipelago_locations.py tests/scripts/test_gen_archipelago_locations.py
  git commit -m "feat: teach the location generator mirror shard locations" -m "Adds the mirror shard location type, the boss-level lookup and the shard row writer. The generated files are regenerated in the next commit." -m "Jira: none (confirmed by developer)"
  ```

---

## Task 2: Regenerate the table and export, with the authorized test change

**Files:**

- Modify (generated, never by hand): `src/engine/archipelago/ArchipelagoLocations.inc`, `assets/archipelago/archipelago_locations.json`
- Modify: `tests/engine/archipelago/ArchipelagoProgressionTests.cpp` (one assertion)
- Test: `tests/scripts/test_gen_archipelago_locations.py`

- [x] **Step 1: Write the failing export tests.** Inside `class LocationListTests`, after `test_crystal_locations_start_500_above_the_last_levels_first_id`, add:

  ```python
      def test_mirror_shard_locations_follow_the_crystal_block(self):
          shards = sorted(of_type(SHARD), key=lambda entry: entry["id"])
          self.assertEqual([(e["id"], e["name"], e["realm"], e["level"]) for e in shards],
                           [(row[0], row[1], row[2], row[3]) for row in SHARD_ROWS])
          self.assertEqual({entry["minPlayers"] for entry in shards}, {0})
          last_crystal = max(entry["id"] for entry in of_type(CRYSTALS))
          self.assertEqual(shards[0]["id"], last_crystal + 1)
          # The Battlefield's boss has no mirror shard item, so it has no location.
          self.assertFalse([e for e in LOCATIONS if e["name"].startswith("Battlefield - Mirror")])

      def test_mirror_shard_location_names_differ_from_the_item_names(self):
          item_names = {item["name"] for item in ITEMS}
          for entry in of_type(SHARD):
              self.assertNotIn(entry["name"], item_names)

      def test_the_table_rows_match_the_export(self):
          text = LOCATIONS_INC.read_text(encoding="utf-8")
          for loc_id, name, _realm, _title, level_code, realm_file in SHARD_ROWS:
              row = (f'{{"{name}", {{"{name}", {loc_id}, -1, "{level_code}", 0, '
                     f'"{realm_file}", 8}}}},')
              self.assertIn(row, text)
          self.assertIn("8 = mirror shard", text.splitlines()[1])
  ```

- [x] **Step 2: Run the tests to verify they fail.**

  ```powershell
  $o = python -m unittest tests/scripts/test_gen_archipelago_locations.py 2>&1
  "exit=$LASTEXITCODE"
  $o | Select-String "^FAIL|^ERROR|Ran |FAILED" | Select-Object -First 10
  ```

  Expected: `exit=1` with `FAIL` for `test_mirror_shard_locations_follow_the_crystal_block` and `test_the_table_rows_match_the_export`. `test_mirror_shard_location_names_differ_from_the_item_names` passes vacuously now (no shard entries yet). That is fine; it becomes meaningful after regeneration.

- [x] **Step 3: Snapshot the current export** (used by the "nothing existing moved" check).

  ```powershell
  Copy-Item assets\archipelago\archipelago_locations.json $env:TEMP\old_locations.json -Force
  Get-FileHash src\engine\archipelago\ArchipelagoLevels.inc, assets\archipelago\archipelago_items.json | Select-Object Path, Hash
  ```

  Write down the two hashes.

- [x] **Step 4: Run the generator.**

  ```powershell
  python tools/archipelago/gen_archipelago_locations.py
  "exit=$LASTEXITCODE"
  ```

  Expected: `wrote 3027 locations and 51 levels to src\engine\archipelago\ArchipelagoLocations.inc` and `exit=0`. (3017 today plus 10.) A different number means something other than the ten rows changed; stop and investigate.

- [x] **Step 5: Verify only the two generated files changed, and nothing existing moved.**

  ```powershell
  git status --short --untracked-files=no
  git diff --stat -- src/engine/archipelago assets/archipelago
  Get-FileHash src\engine\archipelago\ArchipelagoLevels.inc, assets\archipelago\archipelago_items.json | Select-Object Path, Hash
  ```

  Expected: modified files are `ArchipelagoLocations.inc` and `archipelago_locations.json` (plus the Task 3 files are still untouched). The `.inc` diff is about 11 insertions and 1 deletion (ten rows plus the changed header comment line). The two hashes match Step 3, so `ArchipelagoLevels.inc` and `archipelago_items.json` are byte-identical.

  Then run the comparison:

  ```powershell
  @'
  import json, os
  old = json.load(open(os.path.join(os.environ["TEMP"], "old_locations.json"), encoding="utf-8"))["locations"]
  new = json.load(open("assets/archipelago/archipelago_locations.json", encoding="utf-8"))["locations"]
  by_name = {e["name"]: e for e in new}
  old_names = {e["name"] for e in old}
  changed = [e["name"] for e in old if by_name.get(e["name"]) != e]
  added = [e["name"] for e in new if e["name"] not in old_names]
  print("old", len(old), "new", len(new), "changed", len(changed), "added", len(added))
  print(added)
  '@ | python -
  ```

  Expected: `old 3017 new 3027 changed 0 added 10`, then the ten names from the table above in tower order.

- [x] **Step 6: Verify the generator is idempotent.**

  ```powershell
  $before = Get-FileHash src\engine\archipelago\ArchipelagoLocations.inc, assets\archipelago\archipelago_locations.json, src\engine\archipelago\ArchipelagoLevels.inc, assets\archipelago\archipelago_items.json | Select-Object -ExpandProperty Hash
  python tools/archipelago/gen_archipelago_locations.py
  $after = Get-FileHash src\engine\archipelago\ArchipelagoLocations.inc, assets\archipelago\archipelago_locations.json, src\engine\archipelago\ArchipelagoLevels.inc, assets\archipelago\archipelago_items.json | Select-Object -ExpandProperty Hash
  Compare-Object $before $after
  "differences=$((Compare-Object $before $after | Measure-Object).Count)"
  ```

  Expected: `differences=0` and no `Compare-Object` rows.

- [x] **Step 7: Run the Python tests to verify they pass.**

  ```powershell
  $o = python -m unittest tests/scripts/test_gen_archipelago_locations.py 2>&1
  "exit=$LASTEXITCODE"
  $o | Select-Object -Last 4
  ```

  Expected: `Ran 24 tests`, `OK`, `exit=0`.

- [x] **Step 8: Build and show the one expected C++ failure.** The new table now contains 25508, so the old assertion must fail, and nothing else may.

  ```powershell
  $o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
  $o | Select-String -Pattern "error|FAILED" | Select-Object -First 30
  $o | Select-Object -Last 2
  "exit=$LASTEXITCODE"
  ```

  Expected: `exit=0` (it recompiles `ArchipelagoClient.cpp` and relinks). Then:

  ```powershell
  $o = & build\windows-ninja-debug\bin\tests.exe "[archipelago]" 2>&1
  "exit=$LASTEXITCODE"
  $o | Select-String "FAILED|passed|failed|findLocationById\(25508\)" | Select-Object -Last 12
  ```

  Expected: nonzero exit, `1 failed`, and the failure is `ArchipelagoClient::findLocationById(25508) == nullptr` in "location lookup by id finds the new kinds and no test levels". **If any other test fails, stop and ask the developer** (VR §15). Do not edit it.

- [x] **Step 9: Apply the authorized one-line change.** In `tests/engine/archipelago/ArchipelagoProgressionTests.cpp` replace

  ```cpp
      CHECK(ArchipelagoClient::findLocationById(25508) == nullptr);
  ```

  with

  ```cpp
      CHECK(ArchipelagoClient::findLocationById(25518) == nullptr); // past the mirror shard block
  ```

  Touch nothing else in that file in this task.

- [x] **Step 10: Rebuild and run the tags green.** Rebuild with the exact command from Step 8 (expect `exit=0`; only the test file and relink). Then, one call each:

  ```powershell
  $o = & build\windows-ninja-debug\bin\tests.exe "[archipelago]" 2>&1
  "exit=$LASTEXITCODE"
  $o | Select-String "FAILED|passed|failed" | Select-Object -Last 6
  ```

  Expected: `All tests passed`, `exit=0`, the same test-case count M as the baseline.

  ```powershell
  $o = & build\windows-ninja-debug\bin\tests.exe "[progression-view]" 2>&1
  "exit=$LASTEXITCODE"
  $o | Select-String "FAILED|passed|failed" | Select-Object -Last 6
  ```

  Expected: `All tests passed`, `exit=0`, the baseline count.

- [x] **Step 11: Format the changed C++ line.** Use the changed-lines loop from `Doc/verification-reference.md` ("Formatting"), restricted to C++ files:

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
  git diff --stat -- tests/engine/archipelago/ArchipelagoProgressionTests.cpp
  ```

  Expected: the test file diff stays at `1 insertion(+), 1 deletion(-)`. The generated `.inc` and `.json` are not C++ sources here and are skipped by the filter (the `.inc` is also wrapped in `// clang-format off`).

- [x] **Step 12: Commit.**

  ```powershell
  git add src/engine/archipelago/ArchipelagoLocations.inc assets/archipelago/archipelago_locations.json tests/scripts/test_gen_archipelago_locations.py tests/engine/archipelago/ArchipelagoProgressionTests.cpp
  git commit -m "feat: add mirror shard randomizer locations" -m "Ten locations, one per vanilla mirror shard, ids 25508 to 25517 after the crystal block, tied to each realm's boss level. Breaking test change authorized by the developer (I UNDERSTAND): the findLocationById(25508) == nullptr assertion now checks 25518." -m "Jira: none (confirmed by developer)"
  ```

---

## Task 3: Location type constant and C++ tests

**Files:**

- Modify: `src/engine/archipelago/ProgressionItems.h`
- Modify: `src/engine/archipelago/ArchipelagoClient.h` (comment only)
- Test: `tests/engine/archipelago/ArchipelagoProgressionTests.cpp`

- [x] **Step 1: Write the failing tests.** Append to the end of `tests/engine/archipelago/ArchipelagoProgressionTests.cpp`:

  ```cpp

  TEST_CASE("mirror shard locations follow the crystal block in tower order",
            "[archipelago][progression][shard]") {
      namespace ap = gdl::archipelago;
      struct Expected {
          int64_t id;
          const char* name;
          const char* level;
          const char* realm;
      };
      constexpr Expected kShards[] = {
          {25508, "Town - Mirror Shard", "LEVELG5", "TOWN"},
          {25509, "Mountain - Mirror Shard", "LEVELB6", "MOUNT"},
          {25510, "Castle - Mirror Shard", "LEVELA5", "CASTLE"},
          {25511, "Sky - Mirror Shard", "LEVELK5", "SKY"},
          {25512, "Forest - Mirror Shard", "LEVELD5", "FOREST"},
          {25513, "Desert - Mirror Shard", "LEVELC5", "DESERT"},
          {25514, "Ice - Mirror Shard", "LEVELI5", "ICE"},
          {25515, "Dream - Mirror Shard", "LEVELJ5", "DREAM"},
          {25516, "Temple - Mirror Shard", "LEVELE2", "TEMPLE"},
          {25517, "Underworld - Mirror Shard", "LEVELF2", "HELL"},
      };
      for (const Expected& want : kShards) {
          INFO("location " << want.id);
          const auto* found = ArchipelagoClient::findLocationById(want.id);
          REQUIRE(found != nullptr);
          CHECK(found->name == want.name);
          CHECK(found->archipelagoId == want.id);
          CHECK(found->level == want.level);
          CHECK(found->realm == want.realm);
          CHECK(found->localGameInstanceId == -1);
          CHECK(found->minPlayers == 0);
          CHECK(found->type == ap::kLocationTypeMirrorShard);
      }
      CHECK(ap::kLocationTypeMirrorShard == 8);
      for (const int32_t other :
           {ap::kLocationTypeChest, ap::kLocationTypeBarrel, ap::kLocationTypeRunestone,
            ap::kLocationTypeLegend, ap::kLocationTypeBeatLevel, ap::kLocationTypeCrystalType,
            ap::kLocationTypeGargoyleKey}) {
          CHECK(ap::kLocationTypeMirrorShard != other);
      }
      // Ten and only ten: the crystal block ends at 25507 and nothing follows the shards.
      CHECK(ArchipelagoClient::findLocationById(25507)->type == ap::kLocationTypeCrystalType);
      CHECK(ArchipelagoClient::findLocationById(25518) == nullptr);
  }

  TEST_CASE("mirror shard locations are never scouted or item-swapped",
            "[archipelago][progression][shard]") {
      ModeClient mode;
      mode.client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
      for (const std::string_view key :
           {ArchipelagoClient::kChestRandomizationKey,
            ArchipelagoClient::kGargoyleKeyRandomizationKey,
            ArchipelagoClient::kLegendRandomizationKey,
            ArchipelagoClient::kBarrelRandomizationKey,
            ArchipelagoClient::kShardRandomizationKey}) {
          option(key, "true");
      }
      ArchipelagoClient::ingestValidLocationsForTest(
          "[1,25508,25509,25510,25511,25512,25513,25514,25515,25516,25517]");
      // Chest 1 is the control: every other valid id is a mirror shard.
      CHECK(mode.client.scoutableLocationIds() == std::set<int64_t>{1});

      for (int64_t id = 25508; id <= 25517; ++id) {
          mode.client.cacheAssignmentForTest(id, "Apple");
      }
      int applied = 0;
      const auto count = [&applied](int64_t, const gdl::archipelago::ItemMapping&) {
          ++applied;
          return true;
      };
      for (const char* level : {"LEVELG5", "LEVELB6", "LEVELA5", "LEVELK5", "LEVELD5", "LEVELC5",
                                "LEVELI5", "LEVELJ5", "LEVELE2", "LEVELF2"}) {
          mode.client.applyChestOverrides(level, count);
          mode.client.applyRunestoneOverrides(level, count);
          mode.client.applyGargoyleKeyOverrides(level, count);
          mode.client.applyLegendOverrides(level, count);
          mode.client.applyBarrelOverrides(level, count);
      }
      CHECK(applied == 0);
  }

  TEST_CASE("the seed alone decides which mirror shard locations it uses",
            "[archipelago][progression][shard]") {
      ModeClient mode;
      REQUIRE_FALSE(ArchipelagoClient::progression().shards); // the option starts off
      ArchipelagoClient::ingestValidLocationsForTest("[25508, 25517]");
      CHECK(mode.client.isValidLocation(25508));
      CHECK(mode.client.isValidLocation(25517));
      CHECK_FALSE(mode.client.isValidLocation(25509)); // omitted by the seed

      option(ArchipelagoClient::kShardRandomizationKey, "true");
      CHECK(mode.client.isValidLocation(25508)); // the option does not change what the seed lists
      CHECK_FALSE(mode.client.isValidLocation(25509));
  }

  TEST_CASE("boss levels keep their existing lookups after the mirror shard rows",
            "[archipelago][progression][shard]") {
      const auto* beat = ArchipelagoClient::findLocationById(2001);
      REQUIRE(beat != nullptr);
      CHECK(beat->name == "Town - Lich - Beat Level");
      CHECK(beat->type == gdl::archipelago::kLocationTypeBeatLevel);
      CHECK(beat->level == "LEVELG5");
      // The boss level places no chest, barrel, runestone, legend item or key, so no real
      // world.json instance maps to a location there.
      CHECK(ArchipelagoClient::findLocation("LEVELG5", 0) == nullptr);
      CHECK(ArchipelagoClient::findLocation("LEVELG5", 30) == nullptr);
  }
  ```

- [x] **Step 2: Build to verify the red state.**

  ```powershell
  $o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
  $o | Select-String -Pattern "error|FAILED" | Select-Object -First 30
  $o | Select-Object -Last 2
  "exit=$LASTEXITCODE"
  ```

  Expected (valid red, VR §10): a compiler error naming `kLocationTypeMirrorShard` as not a member of `gdl::archipelago` (`C2039` or `C2065`), and a nonzero `exit=`. Ignore the wrapper's own `Exit Code: 0`.

- [x] **Step 3: Add the constant and update the comments** (both headers together, one rebuild, VR §3).

  In `src/engine/archipelago/ProgressionItems.h`, replace

  ```cpp
  /** LocationInfo::type values of the two kinds that are not world.json instances. */
  inline constexpr int32_t kLocationTypeBeatLevel = 5;
  inline constexpr int32_t kLocationTypeCrystalType = 6;
  ```

  with

  ```cpp
  /** LocationInfo::type values of the kinds that are not world.json instances. The mirror shard
   * locations (tower order 1 to 10, ids 25508 to 25517) follow the crystal-type ones, belong to
   * their realm's boss level, and are table-only: nothing scouts, swaps or detects them yet. */
  inline constexpr int32_t kLocationTypeBeatLevel = 5;
  inline constexpr int32_t kLocationTypeCrystalType = 6;
  inline constexpr int32_t kLocationTypeMirrorShard = 8;
  ```

  In `src/engine/archipelago/ArchipelagoClient.h`, replace

  ```cpp
   * Types 5 (beat level) and 6 (crystal type) are in ProgressionItems.h. */
  ```

  with

  ```cpp
   * Types 5 (beat level), 6 (crystal type) and 8 (mirror shard) are in ProgressionItems.h. */
  ```

- [x] **Step 4: Build and verify green.** Use the build command from Step 2. Expected: `exit=0` and the last lines end with `Linking CXX executable bin\tests.exe`. This rebuilds the files that include the two headers (several minutes; use `timeout` 1800000).

- [x] **Step 5: Run the new tests, then the whole tag** (one call each, VR §11).

  ```powershell
  $o = & build\windows-ninja-debug\bin\tests.exe "[shard]" 2>&1
  "exit=$LASTEXITCODE"
  $o | Select-String "FAILED|passed|failed" | Select-Object -Last 6
  ```

  Expected: `All tests passed (...  in 4 test cases)` and `exit=0`.

  ```powershell
  $o = & build\windows-ninja-debug\bin\tests.exe "[archipelago]" 2>&1
  "exit=$LASTEXITCODE"
  $o | Select-String "FAILED|passed|failed" | Select-Object -Last 6
  ```

  Expected: `All tests passed`, `exit=0`, test-case count M + 4 (M from Task 0 Step 4).

  If a test case in the `[shard]` run does not appear, check the tag spelling and run `--list-tests "[shard]"` (VR "Quick commands").

- [x] **Step 6: Confirm the vanilla shard award and the other consumers are unaffected** (Spec FR-012, AC-9). One call each:

  ```powershell
  $o = & build\windows-ninja-debug\bin\tests.exe "[progression-view]" 2>&1
  "exit=$LASTEXITCODE"
  $o | Select-String "FAILED|passed|failed" | Select-Object -Last 6
  ```

  ```powershell
  $o = & build\windows-ninja-debug\bin\tests.exe "[boss-sequence]" 2>&1
  "exit=$LASTEXITCODE"
  $o | Select-String "FAILED|passed|failed" | Select-Object -Last 6
  ```

  ```powershell
  $o = & build\windows-ninja-debug\bin\tests.exe "[levelworld]" 2>&1
  "exit=$LASTEXITCODE"
  $o | Select-String "FAILED|passed|failed" | Select-Object -Last 6
  ```

  Expected: `All tests passed` and `exit=0` each. `[progression-view]` must match the Task 0 count. If `[boss-sequence]` or `[levelworld]` reports `skipped`, say so in your report (VR §8); a skip is not a pass.

- [x] **Step 7: Check no caller looks a location up by instance -1** (Spec FR-011 implementation check).

  ```powershell
  Select-String -Path src\game\screens\LevelFixtures.cpp, src\game\world\LevelWorld.cpp -Pattern "findLocation\("
  ```

  Expected: four call sites (`LevelFixtures.cpp` once, `LevelWorld.cpp` three times). Open each and confirm the instance argument is an index of a placed world.json object (`>= 0`), as in the chest, runestone and barrel binders. If any can pass -1, stop and tell the developer.

- [x] **Step 8: Format the changed C++ lines** with the exact loop from Task 2 Step 11, then check the diff is only the intended hunks:

  ```powershell
  git diff --stat -- src tests
  ```

  Expected: `ProgressionItems.h`, `ArchipelagoClient.h`, `ArchipelagoProgressionTests.cpp` only. If formatting changed anything, rebuild with the Step 2 command and re-run `[shard]` and `[archipelago]`.

- [x] **Step 9: Commit.**

  ```powershell
  git add src/engine/archipelago/ProgressionItems.h src/engine/archipelago/ArchipelagoClient.h tests/engine/archipelago/ArchipelagoProgressionTests.cpp
  git commit -m "feat: add the mirror shard location type" -m "kLocationTypeMirrorShard (8) is table-only. Tests cover the ten rows, that scouting and the apply passes ignore them, that the seed alone decides use, and that boss-level lookups are unchanged." -m "Jira: none (confirmed by developer)"
  ```

---

## Task 4: Documentation and final verification

**Files:**

- Modify: `Doc/10-31-2026_archipelago-progression-items-locations/2026-10-31-archipelago-progression-items-locations-plan.md` (append a follow-up note)
- Add: `Doc/11-3-2026_mirror-shard-randomizer-locations/intent.md`, `Spec.md`, this plan

- [x] **Step 1: Find documents that state the location count or list the kinds.**

  ```powershell
  Select-String -Path Doc\*\*.md, assets\README.md -Pattern '3017|25507|crystal type|location list now' | Select-Object -First 20
  ```

  Expected: the 3017-entry follow-up note in the 10-31 plan, plus unrelated crystal mentions. Update only statements that are now wrong about the list size or the kinds.

- [x] **Step 2: Append the follow-up note** to the 10-31 plan:

  ```powershell
  Add-Content -Path "Doc\10-31-2026_archipelago-progression-items-locations\2026-10-31-archipelago-progression-items-locations-plan.md" -Value "`n> **Follow-up 2026-11-03:** mirror shard locations were added as location type 8 (10 rows, ids 25508 to 25517, one per tower order, named `<Realm> - Mirror Shard` and tied to the realm's boss level). The location list now has 3027 entries. See `Doc/11-3-2026_mirror-shard-randomizer-locations/`."
  git diff --stat -- Doc/10-31-2026_archipelago-progression-items-locations
  ```

  Expected: one file, a few inserted lines.

- [x] **Step 3: Run the whole generator test file and the CI-style discover.**

  ```powershell
  $o = python -m unittest tests/scripts/test_gen_archipelago_locations.py 2>&1
  "exit=$LASTEXITCODE"
  $o | Select-Object -Last 3
  ```

  Expected: `Ran 24 tests`, `OK`, `exit=0`.

  ```powershell
  $o = python -m unittest discover -s tests/scripts 2>&1
  "exit=$LASTEXITCODE"
  $o | Select-Object -Last 6
  ```

  Use `timeout` 900000. Expected: `OK` (CI runs this command). If an unrelated script test fails, confirm it also fails on a clean checkout (`git stash push -- src tests tools assets`, rerun that one test, `git stash pop`) before reporting it as pre-existing.

- [x] **Step 4: Lint the changed files.**

  ```powershell
  $env:CLANG_TIDY = "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\Llvm\x64\bin\clang-tidy.exe"
  $o = python scripts/lint.py --changed origin/main --quick --profile fast 2>&1
  "exit=$LASTEXITCODE"
  $o | Select-Object -Last 15
  ```

  Expected: `exit=0`. If it stops because `compile_commands.json` is missing (see "Lint" in the verification reference), report that to the developer rather than skipping silently. Do not add a `NOLINT` without a one-line reason.

- [x] **Step 5: Tick the boxes in this plan, then commit the documents.**

  Mark the completed steps above as `- [x]` in this file, then:

  ```powershell
  git add Doc/11-3-2026_mirror-shard-randomizer-locations/intent.md Doc/11-3-2026_mirror-shard-randomizer-locations/Spec.md Doc/11-3-2026_mirror-shard-randomizer-locations/2026-11-03-mirror-shard-randomizer-locations-plan.md Doc/10-31-2026_archipelago-progression-items-locations/2026-10-31-archipelago-progression-items-locations-plan.md
  git commit -m "docs: record the mirror shard randomizer locations intent, spec and plan" -m "Jira: none (confirmed by developer)"
  git status --short --untracked-files=no
  git log --oneline -5
  ```

  Expected: a clean tracked tree and four new commits on `feat/archipelago` (generator, regeneration, type constant, docs).

- [x] **Step 6: Report to the developer.** State: the counts from Task 0 versus the final `[archipelago]` and `[progression-view]` runs, that exactly one existing assertion changed (as authorized), the lint outcome, and anything you could not verify. Offer the `qa-review` skill; AGENTS.md requires it before a PR, and none is opened here.

---

## Self-review against the spec

| Spec item | Where it is implemented or checked |
|-|-|
| FR-001 ten rows, FR-002 names, FR-003 boss level, FR-004 ids | Task 1 (generator), Task 2 Steps 1, 4, 7 (export and table tests), Task 3 Step 1 (C++ row test) |
| FR-005 new, distinct, table-only type | Task 1 (`TYPE_SHARD`), Task 3 (constant, "never scouted or item-swapped" test, distinct-type loop) |
| FR-006 documented kinds | Task 1 Step 3a/3b/3f (generator docs and `.inc` header), Task 3 Step 3 (header comments) |
| FR-007 exported list, FR-008 stay in step | Task 2 Steps 1, 4, 6, 7 (export test, table-vs-export test, idempotency) |
| FR-009 no Battlefield location | Task 2 Step 1 test, Task 3 Step 1 (25518 absent) |
| FR-010 seed decides, no extra gating | Task 3 Step 1 test "the seed alone decides" |
| FR-011 lookups unchanged | Task 3 Step 1 test "boss levels keep their existing lookups", Task 3 Step 7 caller check |
| FR-012 vanilla award unchanged | Task 3 Step 6 (`[progression-view]`, `[boss-sequence]`) |
| AC-6 existing rows unchanged, identical regeneration | Task 2 Steps 5 and 6 |
| Authorized breaking change | Ground rules, Task 2 Steps 8 and 9 |
| Generator fails loudly on 0 or 2+ boss levels | Task 1 Step 1 test `test_boss_level_refuses_none_or_several` |
