# Archipelago Progression Items and Level/Crystal Locations Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use subagent-driven-development (recommended) or executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** In Archipelago mode, let the seed turn the game's shard, level-portal and realm-door gates into owned Archipelago items (three independent slot-data toggles), and add "beat level" and "crystal type complete" locations, with Test and Secret levels removed from the location table.

**Architecture:** `ArchipelagoClient` (engine) gains a thread-safe `ProgressionState` that holds the three slot options and the set of owned unlock items. Game code asks one cheap static query, `ArchipelagoClient::progression()`, which returns an immutable `ProgressionAccess` snapshot (all off unless Archipelago mode is selected). `TowerAccess`, `LevelTriggers::crystalsMet` and a small `ProgressionView` helper apply the snapshot at the existing gate seams. Two `notify...` calls detect the new locations at the moment of the event. A per-frame poll in `PlayScene` re-evaluates the tower when the snapshot's revision changes. Location and level tables are generated from the unpacked game data by the existing generator script.

**Tech Stack:** C++20, CMake + Ninja (presets in `CMakePresets.json`), Catch2 (`tests` target), Python 3 `unittest` for generator output checks, nlohmann::json, APCpp (`external/APCpp/Archipelago.h`).

**Spec:** `Doc/10-31-2026_archipelago-progression-items-locations/Spec.md` (requirement IDs such as FR-012 and AC-07 below refer to it). Intent: `intent.md` in the same folder.

---

## Reference: facts you need before starting

You likely have no context on this codebase. Read this first.

### Commands (PowerShell, from the repo root)

- Configure once: `cmake --preset windows-ninja-debug` (from a VS developer shell; `python scripts/configure.py` sets one up).
- Build tests: `cmake --build build/windows-ninja-debug --target tests`
- Run one tag: `build/windows-ninja-debug/tests "[archipelago]"`. Run everything: `ctest --preset windows-ninja-debug`.
- Python tests: `python -m unittest discover -s tests/scripts -v`
- Regenerate location tables (needs `assets/unpacked`): `python scripts/gen_archipelago_locations.py`
- Lint (clang-tidy): `python scripts/lint.py --changed origin/main`. Format check: `clang-format --dry-run --Werror <files>` (config in `.clang-format`).
- New test files do nothing until listed in the `add_executable(tests ...)` source list in `tests/CMakeLists.txt`.

### Where things live

- **Client:** `src/engine/archipelago/ArchipelagoClient.{h,cpp}`, namespace `gdl::archipelago`, listed in `src/engine/CMakeLists.txt` (`add_library(engine STATIC` at the top). Wraps APCpp. `g_instance` (an `std::atomic<ArchipelagoClient*>` in the anonymous namespace) is the active client; `ArchipelagoClient::current()` returns it. `session()` is the process-wide client. Tests construct a local `ArchipelagoClient client; client.markActive();` (the destructor deactivates it) and use `...ForTest` static seams.
- **Existing tables in the client .cpp:** `LOCATION_ROWS` is `#include "engine/archipelago/ArchipelagoLocations.inc"` (generated), copied into `LOCATION_NAME_TO_ID`. `ITEM_NAME_TO_MAPPING` holds item IDs 1000 to 1083. `ItemMapping{name, archipelagoId, gameItemType, gameItemSubId, recordName, priority}`.
- **Slot data:** only `valid_locations` is parsed today, via `AP_RegisterSlotDataRawCallback(key, handler)` in `init()` (the callback gets the raw JSON text of the value). `onItemClear` runs first on every (re)connection, then slot data, then `onItemReceived` for each owned item. `onItemReceived` is a stub with a TODO.
- **Tower gating:** `src/game/world/TowerAccess.{h,cpp}`. Public queries: `worldOpen(world)`, `portalOpen(world, gate)`, `startMarker`. `world` is the realm id (Town 7, Mountain 2, Castle 1, Sky 11, Forest 4, Desert 3, Ice 9, Dream 10, Temple 5, Underworld 6, Battlefield 8). `gate` is the level's 0-based position in the realm's `wdata` order, which equals `LevelRef::index` and the exit tag digit minus one. `visitNativeState` destructures **every data member** of `TowerAccess`, so **never add a data member to it**; this plan adds none.
- **Crystal gates:** `TowerAccess::gateMet(gate)` and the static `LevelTriggers::crystalsMet(visitor, realm)` (the tower's physical doors, evaluated every frame by `LevelTriggers::update` through `qualifies`).
- **Shards:** `Relics::shards` (bit per tower order: 1 Town, 2 Mountain, 3 Castle, 4 Sky, 5 Forest, 6 Desert, 7 Ice, 8 Dream, 9 Temple, 10 Underworld) and `Relics::pendingShards` (earned but window ceremony not yet shown; always a subset of `shards`, netplay validates this). `Relics::addShard(order)` sets both.
- **Level beaten:** `recordLevelBeaten` in `src/game/players/Party.cpp` is the single choke point (called from `Gauntlet.cpp` twice and `NativeOnlinePlay.cpp`). Its `realm` is the realm id and `level` is the `LevelRef::index`.
- **Crystal pickup:** `PartyPickups::collect` in `src/game/screens/PartyPickups.cpp`. `enough && !alreadyEnough` marks the moment a crystal type's gate count is first reached.
- **Tower scene:** `PlayScene` (`src/game/screens/PlayScene.cpp`) builds `m_sim.towerAccess`, binds `m_portals` (`ExitPortals`), and `beginTowerRelics()` (in `PlaySceneRelics.cpp`) starts the shard ceremony once per scene.
- **Code style:** `.clang-format`/`.clang-tidy` apply. Members use `m_`. Types: `s32/u16/u32/usize/f32/int64_t`. Keep functions small.

### Existing tests are the API contract (important)

`AGENTS.md` forbids changing, deleting, skipping or weakening an existing test without the developer replying exactly **"I UNDERSTAND — this is a breaking change."** Two existing tests in `tests/engine/archipelago/ArchipelagoClientTests.cpp` would break if the 69 new items were added to `ITEM_NAME_TO_MAPPING`: "item table has the expected number of entries" (84) and "item record names are unique" (all 69 new items share the `APPLE` record). **This plan therefore keeps the new items in a separate table** (`getProgressionItemMappings()`), found by `getItemMapping(name)` as a fallback, and never touches `getAllItemMappings()`. Do not "fix" those tests. If any existing test fails during this work, stop and ask the developer; do not edit it.

### Process notes

- The repository's current branch is `feat/archipelago-chest-item-swap` with uncommitted chest-swap work. This feature builds on that code. At the time of writing, `scripts/gen_archipelago_locations.py`, `src/engine/archipelago/ArchipelagoLocations.inc` and the whole `Doc/` folder are **untracked** in git, so commit them with the chest-swap work first; otherwise `git diff` shows nothing for them. Before Task 1, confirm with the developer which branch/worktree to use (recommended: commit or merge the chest-swap work first, then create `feat/archipelago-progression-items` in a worktree from it).
- The developer confirmed there is **no Jira story** for this work. Use the commit trailer `Jira: none (confirmed by developer)`.
- Only commit when the developer asks; the "Commit" steps below show the exact commands for when they do. Never `git add .`.
- Before opening a PR run the `qa-review` skill (Task 10).

---

## File Structure

**Create**

- `src/engine/archipelago/ProgressionItems.h` / `.cpp`: ID constants, level table access, shard/realm names, progression item list.
- `src/engine/archipelago/ArchipelagoLevels.inc`: generated, 51 level rows.
- `src/engine/archipelago/ProgressionState.h` / `.cpp`: `ProgressionAccess` snapshot and thread-safe `ProgressionState`.
- `src/game/players/ProgressionView.h` / `.cpp`: shard view and grant helpers for game code.
- `tests/scripts/test_gen_archipelago_locations.py`: checks the generated JSON.
- `tests/engine/archipelago/ProgressionStateTests.cpp`: tables and state.
- `tests/engine/archipelago/ArchipelagoProgressionTests.cpp`: client options, items, detection.
- `tests/game/world/TowerAccessProgressionTests.cpp`, `tests/game/world/LevelTriggersProgressionTests.cpp`, `tests/game/world/ExitPortalsReopenTests.cpp`, `tests/game/players/ProgressionViewTests.cpp`.

**Modify**

- `scripts/gen_archipelago_locations.py`: skip Test/Secret/Tower, add beat-level and crystal locations, write the level table and progression items JSON.
- `src/engine/archipelago/ArchipelagoLocations.inc` and the two JSON files under `Doc/10-29-2026_archipelago-chest-item-swap/`: regenerated.
- `src/engine/archipelago/ArchipelagoClient.{h,cpp}`: options, owned items, `progression()`, `notify...`, item lookup fallback, test seams.
- `src/engine/CMakeLists.txt`, `src/game/CMakeLists.txt`, `tests/CMakeLists.txt`: register files.
- `src/game/world/TowerAccess.{h,cpp}`, `src/game/world/LevelTriggers.cpp`: gating overrides.
- `src/game/players/Party.cpp`: beat-level detection.
- `src/game/screens/PartyPickups.cpp`: crystal detection and announcement suppression.
- `src/game/screens/InventoryPanel.cpp`, `PartyHud.cpp`, `RuneMeter.cpp`, `src/game/world/SumnerHints.cpp`, `PlaySceneRelics.cpp`, `BossSequence.cpp`: shard readers.
- `src/game/world/ExitPortals.{h,cpp}`, `src/game/world/LevelWorld.{h,cpp}`, `src/game/screens/PlayScene.{h,cpp}`: live refresh.

**Task order:** 1 Generator and tables, 2 Progression data and state, 3 Client options/items/detection, 4 TowerAccess, 5 Crystal doors, 6 Shard readers, 7 Detection hooks and announcement suppression, 8 Live refresh in the tower, 9 Documentation and cleanup, 10 Verification and QA.

---

### Task 1: Generator, location tables, and exported lists

> **Status: done 2026-10-31.** After code-quality review the generator and its test were tightened (the repository files are the source of truth; the listings below are the original text). Changes: `LEVEL_UNLOCK_BASE_ID` constant, `is_kind` raises on an unknown kind, a guard against characters that cannot go in a C string literal, `world.json` parsed once per level (`instances_of(world, kind)` and `crystal_counts(world)` now take the parsed dict), the row comment says "runestone(s)/legend(s)", and `tests/scripts/test_gen_archipelago_locations.py` gained exact beat-level id checks, key checks and six generator-level tests (13 tests in all). Generated data is byte-identical to the original listing's output apart from `//` comment lines in `ArchipelagoLocations.inc`.

Skips Test, Secret and Tower levels, adds one beat-level location per randomizable level (ID right after that level's last existing ID), adds seven crystal-type locations starting 500 above the last randomizable level's first ID, writes the 51-row level table, and appends the 69 progression items to the exported items list. Existing IDs must not change.

**Files:**

- Modify: `scripts/gen_archipelago_locations.py`
- Regenerate: `src/engine/archipelago/ArchipelagoLocations.inc`, `Doc/10-29-2026_archipelago-chest-item-swap/archipelago_locations.json`, `Doc/10-29-2026_archipelago-chest-item-swap/archipelago_items.json`
- Create: `src/engine/archipelago/ArchipelagoLevels.inc` (generated), `tests/scripts/test_gen_archipelago_locations.py`

Facts the checks rely on (verified from the committed data on 2026-10-31): before this task the exported locations JSON has 3006 entries, 70 of them in the Test realm; the other 2936 have IDs summing to 36069899 with a maximum of 24588. The last randomizable level is Battlefield "Citadel" (H4, slot 50, first ID 25001), so the crystal block starts at 25501.

- [ ] **Step 1: Write the failing Python test.** Create `tests/scripts/test_gen_archipelago_locations.py`:

  ```python
  """The committed Archipelago location and item lists keep their old ids and gain the new ones."""
  import json
  import pathlib
  import unittest

  DOC = pathlib.Path(__file__).resolve().parents[2] / "Doc" / "10-29-2026_archipelago-chest-item-swap"
  LOCATIONS = json.loads((DOC / "archipelago_locations.json").read_text(encoding="utf-8"))["locations"]
  ITEMS = json.loads((DOC / "archipelago_items.json").read_text(encoding="utf-8"))["items"]

  LEGACY_TYPES = (1, 2, 3, 4)  # chest, barrel, runestone, legend
  BEAT = 5
  CRYSTALS = 6
  CRYSTAL_REALMS = {2: "Town", 3: "Mountain", 4: "Castle", 5: "Sky", 6: "Forest", 7: "Desert",
                    8: "Ice"}


  def of_type(kind):
      return [entry for entry in LOCATIONS if entry["type"] == kind]


  class LocationListTests(unittest.TestCase):
      def test_existing_ids_never_change(self):
          legacy = [entry for entry in LOCATIONS if entry["type"] in LEGACY_TYPES]
          self.assertEqual(len(legacy), 2936)
          self.assertEqual(sum(entry["id"] for entry in legacy), 36069899)
          self.assertEqual(max(entry["id"] for entry in legacy), 24588)
          fields = next(e for e in legacy if e["name"] == "Town - Fields - Chest 1")
          self.assertEqual(fields["id"], 1)

      def test_test_secret_and_tower_levels_are_not_locations(self):
          for entry in LOCATIONS:
              self.assertNotIn(entry["realm"], ("Test", "Secret", "Tower"), entry["name"])

      def test_every_randomizable_level_has_one_beat_location_after_its_last_id(self):
          beats = of_type(BEAT)
          self.assertEqual(len(beats), 51)
          by_name = {entry["name"]: entry["id"] for entry in beats}
          self.assertEqual(by_name["Town - Fields - Beat Level"], 63)
          self.assertEqual(by_name["Town - Lich - Beat Level"], 2001)  # boss level, no other entries
          self.assertEqual(by_name["Castle - Dungeon - Beat Level"], 6047)
          self.assertEqual(by_name["Battlefield - Fortress - Beat Level"], 24589)
          self.assertEqual(by_name["Battlefield - Citadel - Beat Level"], 25001)
          for entry in beats:
              block = (entry["id"] - 1) // 500
              others = [e["id"] for e in LOCATIONS
                        if e["type"] in LEGACY_TYPES and (e["id"] - 1) // 500 == block]
              self.assertTrue(not others or entry["id"] == max(others) + 1, entry["name"])

      def test_crystal_locations_start_500_above_the_last_levels_first_id(self):
          crystals = sorted(of_type(CRYSTALS), key=lambda entry: entry["id"])
          self.assertEqual([entry["id"] for entry in crystals], list(range(25501, 25508)))
          for gate, entry in zip(range(2, 9), crystals):
              self.assertEqual(entry["name"],
                               f"{CRYSTAL_REALMS[gate]} - Crystal Type {gate} Complete")
              self.assertEqual(entry["realm"], CRYSTAL_REALMS[gate])
          self.assertFalse([e for e in LOCATIONS if "Crystal Type 1 " in e["name"]])

      def test_location_ids_are_unique(self):
          ids = [entry["id"] for entry in LOCATIONS]
          self.assertEqual(len(ids), len(set(ids)))


  class ItemListTests(unittest.TestCase):
      def test_progression_items_are_appended_after_1083(self):
          new = [item for item in ITEMS if item["id"] >= 1084]
          self.assertEqual([item["id"] for item in new], list(range(1084, 1153)))
          self.assertEqual({item["recordName"] for item in new}, {"APPLE"})
          self.assertEqual({item["priority"] for item in new}, {2})
          self.assertEqual(new[0]["name"], "Mirror Shard - Town")
          self.assertEqual(new[9]["name"], "Mirror Shard - Underworld")
          self.assertEqual(new[10]["name"], "Town Realm Unlock")
          self.assertEqual(new[17]["name"], "Dream Realm Unlock")
          self.assertEqual(new[18]["name"], "Town - Fields Unlock")
          self.assertEqual(new[-1]["name"], "Battlefield - Citadel Unlock")

      def test_the_original_items_are_untouched(self):
          old = [item for item in ITEMS if item["id"] < 1084]
          self.assertEqual([item["id"] for item in old], list(range(1000, 1084)))


  if __name__ == "__main__":
      unittest.main()
  ```

- [ ] **Step 2: Run the test to verify it fails.** `python -m unittest tests.scripts.test_gen_archipelago_locations -v` from the repo root (or `python -m unittest discover -s tests/scripts -p "test_gen_archipelago*.py" -v`). Expected: failures for the legacy-count test (the file still has 70 Test entries), the Test-realm, beat-level, crystal and progression-item tests. `test_the_original_items_are_untouched` should already pass; if it fails, stop: the baseline moved and the pins in this plan need re-deriving.

- [ ] **Step 3: Replace the generator.** Overwrite `scripts/gen_archipelago_locations.py` with this complete file (the unchanged helpers are kept verbatim):

  ```python
  #!/usr/bin/env python3
  """Bake the Archipelago location table, level table and progression item list.

  Outputs:
    src/engine/archipelago/ArchipelagoLocations.inc   every location, as ArchipelagoClient.cpp reads it
    src/engine/archipelago/ArchipelagoLevels.inc      the randomizable levels in id-slot order
    Doc/10-29-2026_archipelago-chest-item-swap/archipelago_locations.json   game-agnostic copy
    Doc/10-29-2026_archipelago-chest-item-swap/archipelago_items.json       progression items appended

  Every chest, barrel, runestone and legend item of every level is one location. A chest is an
  itemInstances record of assets/unpacked/LEVELS/LEVEL<name>/world.json whose itemInfos record has
  type 2 (container) and subtype != 43 (barrel), exactly the rule Chests::bind uses; a barrel is the
  same record type with subtype 43. A runestone is a type-1 (powerup) record with subtype 10 and a
  legend item a type-1 record with subtype 13 (its value is the boss realm). Level titles and order
  come from assets/unpacked/wdata/<REALM>.json (the unpacked game data), not from any derived
  inventory file.

  Two more kinds are not world.json instances:
    beat level      one per randomizable level, id = the level's last existing id + 1 (or the
                    first id of its block when it has none).
    crystal type    one per crystal gate 2 to 8, placed in the realm that holds the most crystals
                    of that type across its levels (the tower and Test levels do not count), ids
                    starting LEVEL_STRIDE above the first id of the last randomizable level.
                    Gate 1 (the Town's 15 crystals, found only in the tower) has no location.

  The Test, Secret and Tower realms are never randomized: they produce no rows, but their level
  slots still count so no other id moves.

  Row layout (matches ArchipelagoClient.h LocationInfo):
      name            "<realm name> - <level title> - <Chest n|Barrel n|Runestone|Legend|Beat
                      Level>" or "<realm name> - Crystal Type <n> Complete".
      archipelagoId   level k (0-based, in REALM_ORDER) starts at k * 500 + 1. Within a level the ids
                      run in order: chests, barrels, the runestone, the legend, the beat level.
      instanceId      the location's index in the level's itemInstances; -1 for the two new kinds.
      level           the level's folder name, e.g. "LEVELG1"; empty for crystal locations.
      realm           the wdata file the level is listed in, without extension, e.g. "TOWN".
      minPlayers      the instance's minPlayers; 0 for the two new kinds.
      type            1 chest, 2 barrel, 3 runestone, 4 legend item, 5 beat level, 6 crystal type.

  Usage: python scripts/gen_archipelago_locations.py
  """

  from __future__ import annotations

  import json
  import sys
  from pathlib import Path

  ROOT = Path(__file__).resolve().parent.parent
  UNPACKED = ROOT / "assets" / "unpacked"
  OUTPUT = ROOT / "src" / "engine" / "archipelago" / "ArchipelagoLocations.inc"
  LEVELS_OUTPUT = ROOT / "src" / "engine" / "archipelago" / "ArchipelagoLevels.inc"
  DOC_DIR = ROOT / "Doc" / "10-29-2026_archipelago-chest-item-swap"
  # Game-agnostic copies for the Archipelago world: no instance ids and no level codes.
  JSON_OUTPUT = DOC_DIR / "archipelago_locations.json"
  ITEMS_JSON_OUTPUT = DOC_DIR / "archipelago_items.json"

  # Realm order is part of the id scheme: never reorder, only append.
  REALM_ORDER = ("TOWN", "MOUNT", "CASTLE", "SKY", "FOREST", "DESERT", "ICE", "DREAM", "TEMPLE",
                 "HELL", "BATTLE", "SECRET", "TOWER", "TEST")
  # Human-readable realm names (the game's own: HELL is the Underworld, BATTLE the Battlefield).
  REALM_NAMES = {"TOWN": "Town", "MOUNT": "Mountain", "CASTLE": "Castle", "SKY": "Sky",
                 "FOREST": "Forest", "DESERT": "Desert", "ICE": "Ice", "DREAM": "Dream",
                 "TEMPLE": "Temple", "HELL": "Underworld", "BATTLE": "Battlefield",
                 "SECRET": "Secret", "TOWER": "Tower", "TEST": "Test"}
  EXCLUDED_REALMS = ("SECRET", "TOWER", "TEST")
  LEVEL_STRIDE = 500
  CONTAINER_TYPE = 2
  BARREL_SUBTYPE = 43
  POWERUP_TYPE = 1
  RUNESTONE_SUBTYPE = 10
  LEGEND_SUBTYPE = 13
  CRYSTAL_SUBTYPE = 15
  TYPE_CHEST = 1
  TYPE_BARREL = 2
  TYPE_RUNESTONE = 3
  TYPE_LEGEND = 4
  TYPE_BEAT = 5
  TYPE_CRYSTALS = 6
  # Id order within a level, and the wording of each kind.
  KIND_ORDER = (TYPE_CHEST, TYPE_BARREL, TYPE_RUNESTONE, TYPE_LEGEND)
  KIND_WORDS = {TYPE_CHEST: "Chest", TYPE_BARREL: "Barrel", TYPE_RUNESTONE: "Runestone",
                TYPE_LEGEND: "Legend"}
  KIND_PLURALS = {TYPE_CHEST: "chests", TYPE_BARREL: "barrels", TYPE_RUNESTONE: "runestones",
                  TYPE_LEGEND: "legends"}
  NUMBERED_KINDS = (TYPE_CHEST, TYPE_BARREL)
  # PlacedItems::kCrystalRealms: a crystal record's value -> the crystal gate it counts toward.
  CRYSTAL_GATE_BY_VALUE = (4, 2, 6, 5, 1, 7, 8, 3, 10, 5, 2, 5, 10, 15)
  CRYSTAL_GATES = tuple(range(2, 9))
  # Progression items (ids append after the chest items, which end at 1083).
  FIRST_PROGRESSION_ITEM_ID = 1084
  PROGRESSION_RECORD = "APPLE"
  PROGRESSION_PRIORITY = 2  # progression
  SHARD_REALMS = ("Town", "Mountain", "Castle", "Sky", "Forest", "Desert", "Ice", "Dream", "Temple",
                  "Underworld")  # the tower's order, bit 1 to 10
  GATE_REALMS = ("Town", "Mountain", "Castle", "Sky", "Forest", "Desert", "Ice", "Dream")  # gate 1 to 8
  EXPECTED_LEVELS = 51


  def levels_in_order() -> list[tuple[str, int, int, str, str]]:
      """(realm file, realm id, place in realm, level name such as "G1", on-screen title) in id order."""
      result: list[tuple[str, int, int, str, str]] = []
      for realm in REALM_ORDER:
          data = json.loads((UNPACKED / "wdata" / f"{realm}.json").read_text(encoding="utf-8"))
          for index, lv in enumerate(data["levels"]):
              result.append((realm, int(data["realm"]), index, lv["name"], lv["title"]))
      return result


  def is_kind(item_type: int, subtype: int, kind: int) -> bool:
      """Whether an itemInfos record (type, subtype) is a location of `kind` (TYPE_*)."""
      if kind == TYPE_CHEST:
          return item_type == CONTAINER_TYPE and subtype != BARREL_SUBTYPE
      if kind == TYPE_BARREL:
          return item_type == CONTAINER_TYPE and subtype == BARREL_SUBTYPE
      if kind == TYPE_RUNESTONE:
          return item_type == POWERUP_TYPE and subtype == RUNESTONE_SUBTYPE
      return item_type == POWERUP_TYPE and subtype == LEGEND_SUBTYPE


  def load_world(level: str) -> dict:
      return json.loads((UNPACKED / "LEVELS" / f"LEVEL{level}" / "world.json")
                        .read_text(encoding="utf-8"))


  def instances_of(level: str, kind: int) -> list[tuple[int, int]]:
      """(instance index, minPlayers) of every location of `kind` (TYPE_*) in LEVEL<level>."""
      world = load_world(level)
      infos = world["itemInfos"]
      found = []
      for index, instance in enumerate(world["itemInstances"]):
          info = instance.get("info", -1)
          if not 0 <= info < len(infos):
              continue
          if is_kind(infos[info]["type"], infos[info]["subtype"], kind):
              found.append((index, int(instance.get("minPlayers", 0))))
      return found


  def crystal_counts(level: str) -> dict[int, int]:
      """How many crystals of each gate LEVEL<level> places (PlacedItems::Item::realm's rule)."""
      world = load_world(level)
      infos = world["itemInfos"]
      counts: dict[int, int] = {}
      for instance in world["itemInstances"]:
          info = instance.get("info", -1)
          if not 0 <= info < len(infos):
              continue
          record = infos[info]
          value = int(record.get("value", -1))
          if (record["type"] == POWERUP_TYPE and record["subtype"] == CRYSTAL_SUBTYPE
                  and 0 <= value < len(CRYSTAL_GATE_BY_VALUE)):
              gate = CRYSTAL_GATE_BY_VALUE[value]
              counts[gate] = counts.get(gate, 0) + 1
      return counts


  def crystal_realm(gate: int, totals: dict[str, int]) -> str:
      """The realm holding the most crystals of `gate`; it must be unique."""
      if not totals:
          sys.exit(f"no realm holds crystals of gate {gate}")
      best = max(totals.values())
      winners = [realm for realm, count in totals.items() if count == best]
      if len(winners) != 1:
          sys.exit(f"gate {gate}: realms {winners} tie with {best} crystals")
      return winners[0]


  def add_location(rows: list[str], entries: list[dict], names: set[str], *, name: str,
                   location_id: int, instance: int, level_code: str, min_players: int, realm: str,
                   title: str, kind: int, number_key: str | None = None,
                   number: int = 0) -> None:
      """Appends one location to the .inc rows and the JSON entries, refusing duplicate names."""
      if name in names:
          sys.exit(f"duplicate location name {name}")
      names.add(name)
      entry = {"name": name, "id": location_id, "realm": REALM_NAMES[realm], "level": title}
      if number_key is not None:
          entry[number_key] = number
      entry.update({"minPlayers": min_players, "type": kind})
      entries.append(entry)
      rows.append(f'    {{"{name}", {{"{name}", {location_id}, {instance}, "{level_code}", '
                  f'{min_players}, "{realm}", {kind}}}}},')


  def progression_items(level_rows: list[dict]) -> list[dict]:
      """The 69 progression items: 10 shards, 8 realm unlocks, 51 level unlocks, in id order."""
      names = [(f"Mirror Shard - {realm}", "Mirror Shard") for realm in SHARD_REALMS]
      names += [(f"{realm} Realm Unlock", "Realm Unlock") for realm in GATE_REALMS]
      names += [(row["unlockName"], "Level Unlock") for row in level_rows]
      return [{"name": name, "id": FIRST_PROGRESSION_ITEM_ID + offset,
               "priority": PROGRESSION_PRIORITY, "category": category,
               "recordName": PROGRESSION_RECORD}
              for offset, (name, category) in enumerate(names)]


  def write_items_json(level_rows: list[dict]) -> None:
      """Keeps the chest items and replaces everything from id 1084 with the progression items."""
      data = json.loads(ITEMS_JSON_OUTPUT.read_text(encoding="utf-8"))
      kept = [item for item in data["items"] if item["id"] < FIRST_PROGRESSION_ITEM_ID]
      data["items"] = kept + progression_items(level_rows)
      ITEMS_JSON_OUTPUT.write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8",
                                   newline="\n")


  def main() -> None:
      rows: list[str] = []
      entries: list[dict] = []
      level_rows: list[dict] = []
      names: set[str] = set()
      totals: dict[int, dict[str, int]] = {gate: {} for gate in CRYSTAL_GATES}
      last_start = 0
      for slot, (realm, realm_id, index, level, title) in enumerate(levels_in_order()):
          if realm in EXCLUDED_REALMS:
              continue  # the slot still counts, so the ids of the levels after it never move
          groups = [(kind, instances_of(level, kind)) for kind in KIND_ORDER]
          total = sum(len(found) for _, found in groups)
          if total >= LEVEL_STRIDE:
              sys.exit(f"{level} has {total} locations; the id stride is {LEVEL_STRIDE}")
          start = slot * LEVEL_STRIDE + 1
          last_start = start
          counts = ", ".join(f"{len(found)} {KIND_PLURALS[kind]}" for kind, found in groups)
          rows.append(f"    // {level} {title}: {counts}, beat level {start + total}, "
                      f"ids from {start}")
          offset = 0  # each group continues right after the previous one
          for kind, found in groups:
              word = KIND_WORDS[kind]
              for number, (instance, min_players) in enumerate(found, start=1):
                  suffix = f" {number}" if kind in NUMBERED_KINDS else ""
                  if not suffix and number > 1:
                      sys.exit(f"{level} has more than one {word.lower()}")
                  add_location(rows, entries, names,
                               name=f"{REALM_NAMES[realm]} - {title} - {word}{suffix}",
                               location_id=start + offset + number - 1, instance=instance,
                               level_code=f"LEVEL{level}", min_players=min_players, realm=realm,
                               title=title, kind=kind,
                               number_key=word.lower() if suffix else None, number=number)
              offset += len(found)
          beat_id = start + total
          add_location(rows, entries, names,
                       name=f"{REALM_NAMES[realm]} - {title} - Beat Level",
                       location_id=beat_id, instance=-1, level_code=f"LEVEL{level}",
                       min_players=0, realm=realm, title=title, kind=TYPE_BEAT)
          level_rows.append({"realmId": realm_id, "index": index, "level": f"LEVEL{level}",
                             "unlockName": f"{REALM_NAMES[realm]} - {title} Unlock",
                             "beatId": beat_id,
                             "unlockId": FIRST_PROGRESSION_ITEM_ID + 18 + len(level_rows)})
          for gate, count in crystal_counts(level).items():
              if gate in totals:
                  totals[gate][realm] = totals[gate].get(realm, 0) + count
      if len(level_rows) != EXPECTED_LEVELS:
          sys.exit(f"expected {EXPECTED_LEVELS} randomizable levels, found {len(level_rows)}")
      crystal_base = last_start + LEVEL_STRIDE
      for gate in CRYSTAL_GATES:
          realm = crystal_realm(gate, totals[gate])
          add_location(rows, entries, names,
                       name=f"{REALM_NAMES[realm]} - Crystal Type {gate} Complete",
                       location_id=crystal_base + gate - CRYSTAL_GATES[0], instance=-1,
                       level_code="", min_players=0, realm=realm, title="",
                       kind=TYPE_CRYSTALS)
      OUTPUT.write_text(
          "// Generated by scripts/gen_archipelago_locations.py from assets/unpacked - do not edit "
          "by hand.\n// Row: {name, {name, archipelagoId, localGameInstanceId, level, minPlayers, "
          "realm, type}}; type 1 = chest, 2 = barrel, 3 = runestone, 4 = legend, 5 = beat level, "
          "6 = crystal type.\n"
          "// clang-format off\n" + "\n".join(rows) + "\n// clang-format on\n",
          encoding="utf-8", newline="\n")
      level_lines = [f'    {{{r["realmId"]}, {r["index"]}, "{r["level"]}", "{r["unlockName"]}", '
                     f'{r["beatId"]}, {r["unlockId"]}}},' for r in level_rows]
      LEVELS_OUTPUT.write_text(
          "// Generated by scripts/gen_archipelago_locations.py from assets/unpacked - do not edit "
          "by hand.\n// Row: {realmId, index in realm, level, unlock item name, beat-level "
          "location id, unlock item id}, in id-slot order.\n"
          "// clang-format off\n" + "\n".join(level_lines) + "\n// clang-format on\n",
          encoding="utf-8", newline="\n")
      JSON_OUTPUT.write_text(
          json.dumps({"game": "Gauntlet Dark Legacy",
                      "source": "scripts/gen_archipelago_locations.py",
                      "locations": entries}, indent=2) + "\n",
          encoding="utf-8", newline="\n")
      write_items_json(level_rows)
      print(f"wrote {len(names)} locations and {len(level_rows)} levels to "
            f"{OUTPUT.relative_to(ROOT)}")


  if __name__ == "__main__":
      main()
  ```

  Note on `unlockId`: the 10 shard items and 8 realm items come first, so the first level-unlock ID is `1084 + 18 = 1102`. The generator computes it that way; `kLevelItemBase` in Task 2 is the same 1102.

- [ ] **Step 4: Run the generator.** First keep a copy of the current list (the generator, the `.inc` and the `Doc` folders may still be untracked in git, so `git diff` cannot be relied on): `Copy-Item Doc\10-29-2026_archipelago-chest-item-swap\archipelago_locations.json $env:TEMP\old_locations.json`. Then run `python scripts/gen_archipelago_locations.py`. Expected output: `wrote 2994 locations and 51 levels to src/engine/archipelago/ArchipelagoLocations.inc` (2936 existing + 51 beat-level + 7 crystal-type locations). If the number differs, stop and compare against these figures before continuing.

- [ ] **Step 5: Check that no existing ID moved.** Compare the saved list with the new one:

  ```powershell
  python -c "import json,os; old=json.load(open(os.path.expandvars(r'$env:TEMP\old_locations.json')))['locations']; new=json.load(open(r'Doc/10-29-2026_archipelago-chest-item-swap/archipelago_locations.json'))['locations']; keep={e['name']:e for e in old if e['realm']!='Test'}; byname={e['name']:e for e in new}; bad=[n for n,e in keep.items() if byname.get(n)!=e]; print('existing non-test entries', len(keep), 'changed or missing', len(bad))"
  ```

  Expected: `existing non-test entries 2936 changed or missing 0`. Anything else means an existing ID moved: stop and find out why before going on.

- [ ] **Step 6: Run the Python tests.** `python -m unittest discover -s tests/scripts -p "test_gen_archipelago*.py" -v`. Expected: all pass. Then run the whole script suite once: `python -m unittest discover -s tests/scripts -v` and confirm nothing else regressed.

- [ ] **Step 7: Commit (when the developer asks).**

  ```powershell
  git add scripts/gen_archipelago_locations.py src/engine/archipelago/ArchipelagoLocations.inc src/engine/archipelago/ArchipelagoLevels.inc Doc/10-29-2026_archipelago-chest-item-swap/archipelago_locations.json Doc/10-29-2026_archipelago-chest-item-swap/archipelago_items.json tests/scripts/test_gen_archipelago_locations.py
  git commit -m "feat: add beat-level and crystal locations, drop test levels" -m "Jira: none (confirmed by developer)"
  ```

---

### Task 2: Progression data and thread-safe state (engine, no APCpp)

Adds the ID constants, the level table, the 69 progression items, and `ProgressionState` (options plus owned items) with an immutable `ProgressionAccess` snapshot. Nothing here touches APCpp, so it is fully unit-testable.

**Files:**

- Create: `src/engine/archipelago/ProgressionItems.h`, `ProgressionItems.cpp`, `ProgressionState.h`, `ProgressionState.cpp`
- Modify: `src/engine/CMakeLists.txt`
- Create: `tests/engine/archipelago/ProgressionStateTests.cpp`
- Modify: `tests/CMakeLists.txt`

- [ ] **Step 1: Write the failing tests.** Create `tests/engine/archipelago/ProgressionStateTests.cpp`:

  ```cpp
  #include <set>
  #include <string>

  #include <catch2/catch_test_macros.hpp>

  #include "engine/archipelago/ProgressionItems.h"
  #include "engine/archipelago/ProgressionState.h"

  using namespace gdl::archipelago;

  TEST_CASE("progression item ids sit in three consecutive blocks after 1083",
            "[archipelago][progression]") {
      CHECK(shardItemId(1) == 1084);
      CHECK(shardItemId(10) == 1093);
      CHECK(shardItemId(0) == 0);
      CHECK(shardItemId(11) == 0);
      CHECK(realmItemId(1) == 1094);
      CHECK(realmItemId(8) == 1101);
      CHECK(realmItemId(0) == 0);
      CHECK(realmItemId(9) == 0);
      CHECK(kLevelItemBase == 1102);
      CHECK(kLevelItemBase + kLevelItemCount - 1 == 1152);
      CHECK(progressionItems().size() == 69);
  }

  TEST_CASE("progression items are named and numbered in order", "[archipelago][progression]") {
      const auto& items = progressionItems();
      REQUIRE(items.size() == 69);
      for (std::size_t i = 0; i < items.size(); ++i) {
          CHECK(items[i].id == 1084 + static_cast<int64_t>(i));
      }
      CHECK(items[0].name == "Mirror Shard - Town");
      CHECK(items[9].name == "Mirror Shard - Underworld");
      CHECK(items[10].name == "Town Realm Unlock");
      CHECK(items[17].name == "Dream Realm Unlock");
      CHECK(items[18].name == "Town - Fields Unlock");
      CHECK(items.back().name == "Battlefield - Citadel Unlock");
      std::set<std::string> names;
      for (const auto& item : items) {
          CHECK(names.insert(item.name).second);
      }
  }

  TEST_CASE("the level table has 51 rows in id-slot order", "[archipelago][progression]") {
      const auto rows = levelRows();
      REQUIRE(rows.size() == 51);
      std::set<int64_t> beats;
      for (std::size_t i = 0; i < rows.size(); ++i) {
          CHECK(rows[i].unlockItemId == kLevelItemBase + static_cast<int64_t>(i));
          CHECK(beats.insert(rows[i].beatLocationId).second);
      }
      const LevelUnlockRow* fields = findLevelRow(7, 0);
      REQUIRE(fields != nullptr);
      CHECK(fields->level == "LEVELG1");
      CHECK(fields->beatLocationId == 63);
      CHECK(fields->unlockItemId == 1102);
      CHECK(fields->unlockName == "Town - Fields Unlock");
      // Castle's wdata order is A1, A6, A2...: the second level is A6 ("Dungeon"), exit tag a2.
      const LevelUnlockRow* dungeon = findLevelRow(1, 1);
      REQUIRE(dungeon != nullptr);
      CHECK(dungeon->level == "LEVELA6");
      CHECK(dungeon->beatLocationId == 6047);
      CHECK(dungeon->unlockItemId == 1114);
      CHECK(levelSlot(1, 1) == 12);
      const LevelUnlockRow* citadel = findLevelRow(8, 3);
      REQUIRE(citadel != nullptr);
      CHECK(citadel->beatLocationId == 25001);
      CHECK(citadel->unlockItemId == 1152);
  }

  TEST_CASE("levels outside the 51 have no row", "[archipelago][progression]") {
      CHECK(findLevelRow(12, 0) == nullptr);  // secret
      CHECK(findLevelRow(13, 0) == nullptr);  // tower
      CHECK(findLevelRow(0, 0) == nullptr);   // test
      CHECK(findLevelRow(7, 5) == nullptr);   // the town has five levels
      CHECK(findLevelRow(-1, 0) == nullptr);
      CHECK(findLevelRow(7, -1) == nullptr);
      CHECK_FALSE(levelSlot(12, 0).has_value());
  }

  TEST_CASE("crystal type locations start 500 above the last level's first id",
            "[archipelago][progression]") {
      CHECK(crystalLocationId(2) == 25501);
      CHECK(crystalLocationId(8) == 25507);
      CHECK(crystalLocationId(1) == 0);
      CHECK(crystalLocationId(9) == 0);
  }

  TEST_CASE("a fresh state is off and empty", "[archipelago][progression]") {
      ProgressionState state;
      CHECK(state.access() == ProgressionAccess{});
  }

  TEST_CASE("options change the snapshot and bump the revision only when they change",
            "[archipelago][progression]") {
      ProgressionState state;
      const auto start = state.access().revision;
      state.setOption(ProgressionState::Option::LevelUnlocks, true);
      CHECK(state.access().levelUnlocks);
      CHECK(state.access().revision == start + 1);
      state.setOption(ProgressionState::Option::LevelUnlocks, true);
      CHECK(state.access().revision == start + 1);
      state.setOption(ProgressionState::Option::RealmUnlocks, true);
      state.setOption(ProgressionState::Option::Shards, true);
      CHECK(state.access().realmUnlocks);
      CHECK(state.access().shards);
      state.setOption(ProgressionState::Option::Shards, false);
      CHECK_FALSE(state.access().shards);
  }

  TEST_CASE("owned items land in the right masks", "[archipelago][progression]") {
      ProgressionState state;
      CHECK(state.addItem(1084));        // Mirror Shard - Town: order 1
      CHECK_FALSE(state.addItem(1084));  // already owned
      CHECK(state.addItem(1093));        // Mirror Shard - Underworld: order 10
      CHECK(state.addItem(1094));        // Town Realm Unlock: gate 1
      CHECK(state.addItem(1102));        // Town - Fields Unlock
      CHECK(state.addItem(1152));        // Battlefield - Citadel Unlock
      const ProgressionAccess access = state.access();
      CHECK(access.shardMask == ((1U << 1) | (1U << 10)));
      CHECK(access.realmOwned(1));
      CHECK_FALSE(access.realmOwned(2));
      CHECK_FALSE(access.realmOwned(0));
      CHECK_FALSE(access.realmOwned(9));
      CHECK(access.levelOwned(7, 0));
      CHECK_FALSE(access.levelOwned(7, 1));
      CHECK(access.levelOwned(8, 3));
      CHECK_FALSE(access.levelOwned(12, 0));
  }

  TEST_CASE("ids outside the progression blocks are ignored", "[archipelago][progression]") {
      ProgressionState state;
      const auto start = state.access().revision;
      CHECK_FALSE(state.addItem(0));
      CHECK_FALSE(state.addItem(1000));
      CHECK_FALSE(state.addItem(1083));
      CHECK_FALSE(state.addItem(1153));
      CHECK(state.access() == ProgressionAccess{});
      CHECK(state.access().revision == start);
  }

  TEST_CASE("clearItems keeps the options and reset clears both", "[archipelago][progression]") {
      ProgressionState state;
      state.setOption(ProgressionState::Option::RealmUnlocks, true);
      state.addItem(1094);
      state.clearItems();
      CHECK(state.access().realmUnlocks);
      CHECK_FALSE(state.access().realmOwned(1));
      state.addItem(1094);
      state.reset();
      CHECK_FALSE(state.access().realmUnlocks);
      CHECK_FALSE(state.access().realmOwned(1));
      const auto settled = state.access().revision;
      state.reset();  // nothing changed
      state.clearItems();
      CHECK(state.access().revision == settled);
  }
  ```

- [ ] **Step 2: Register the test.** In `tests/CMakeLists.txt`, directly under the `engine/archipelago/ArchipelagoClientTests.cpp` line inside `add_executable(tests`, add:

  ```cmake
      engine/archipelago/ProgressionStateTests.cpp
  ```

- [ ] **Step 3: Run to verify it fails.** `cmake --build build/windows-ninja-debug --target tests`. Expected: compile errors, `engine/archipelago/ProgressionItems.h: No such file`.

- [ ] **Step 4: Create `src/engine/archipelago/ProgressionItems.h`.**

  ```cpp
  #pragma once

  #include <cstdint>
  #include <optional>
  #include <span>
  #include <string>
  #include <string_view>
  #include <vector>

  namespace gdl::archipelago {

  /** Progression item ids, appended after the chest items (which end at 1083): 10 shards in the
   * tower's order, 8 realm doors by crystal gate, then one unlock per randomizable level. */
  inline constexpr int64_t kShardItemBase = 1084;
  inline constexpr int32_t kShardItemCount = 10;
  inline constexpr int64_t kRealmItemBase = 1094;
  inline constexpr int32_t kRealmItemCount = 8;
  inline constexpr int64_t kLevelItemBase = 1102;
  inline constexpr int32_t kLevelItemCount = 51;

  /** LocationInfo::type values of the two kinds that are not world.json instances. */
  inline constexpr int32_t kLocationTypeBeatLevel = 5;
  inline constexpr int32_t kLocationTypeCrystalType = 6;

  /** The crystal-type locations: gates 2 to 8, 500 above the first id of the last level. */
  inline constexpr int64_t kCrystalLocationBase = 25501;
  inline constexpr int32_t kFirstCrystalGate = 2;
  inline constexpr int32_t kLastCrystalGate = 8;

  /** One randomizable level: where the game keeps it, and its two Archipelago identities. */
  struct LevelUnlockRow {
      int32_t realmId;         ///< the original's world id (Town 7, Mountain 2, Castle 1, ...)
      int32_t index;           ///< place in the realm's wdata order, from nought (= LevelRef::index)
      std::string_view level;  ///< folder name such as "LEVELG1"
      std::string_view unlockName;
      int64_t beatLocationId;
      int64_t unlockItemId;
  };

  /** A progression item for the exported list and the item lookup. */
  struct ProgressionItem {
      std::string name;
      int64_t id;
      std::string_view category; ///< "Mirror Shard", "Realm Unlock" or "Level Unlock"
  };

  /** The 51 randomizable levels in id-slot order (the order of their unlock item ids). */
  std::span<const LevelUnlockRow> levelRows();
  /** The row of a level by realm id and place in the realm, or nullptr (Secret, Tower, Test and
   * out-of-range levels have none). */
  const LevelUnlockRow* findLevelRow(int32_t realmId, int32_t index);
  /** The row's position in levelRows(), or nullopt. */
  std::optional<int32_t> levelSlot(int32_t realmId, int32_t index);
  /** The shard item for a tower order (1 to 10), or 0. */
  int64_t shardItemId(int32_t order);
  /** The realm-unlock item for a crystal gate (1 to 8), or 0. */
  int64_t realmItemId(int32_t gate);
  /** The crystal-type location for a gate (2 to 8), or 0. */
  int64_t crystalLocationId(int32_t gate);
  /** All 69 progression items in id order. */
  const std::vector<ProgressionItem>& progressionItems();

  } // namespace gdl::archipelago
  ```

- [ ] **Step 5: Create `src/engine/archipelago/ProgressionItems.cpp`.**

  ```cpp
  #include "engine/archipelago/ProgressionItems.h"

  #include <array>
  #include <iterator>

  namespace gdl::archipelago {

  namespace {

  // Generated by scripts/gen_archipelago_locations.py: {realmId, index, level, unlock name,
  // beat-level location id, unlock item id}.
  constexpr LevelUnlockRow LEVEL_ROWS[] = {
  #include "engine/archipelago/ArchipelagoLevels.inc"
  };
  static_assert(std::size(LEVEL_ROWS) == kLevelItemCount);

  // By tower order 1 to 10: the eight provinces, then the temple and underworld bosses.
  constexpr std::array<std::string_view, kShardItemCount> kShardRealms{
      "Town", "Mountain", "Castle", "Sky", "Forest", "Desert", "Ice", "Dream", "Temple",
      "Underworld"};
  // By crystal gate 1 to 8: the realm each gate's door opens.
  constexpr std::array<std::string_view, kRealmItemCount> kGateRealms{
      "Town", "Mountain", "Castle", "Sky", "Forest", "Desert", "Ice", "Dream"};

  std::vector<ProgressionItem> buildItems() {
      std::vector<ProgressionItem> items;
      items.reserve(kShardItemCount + kRealmItemCount + kLevelItemCount);
      for (std::size_t i = 0; i < kShardRealms.size(); ++i) {
          items.push_back({"Mirror Shard - " + std::string(kShardRealms[i]),
                           kShardItemBase + static_cast<int64_t>(i), "Mirror Shard"});
      }
      for (std::size_t i = 0; i < kGateRealms.size(); ++i) {
          items.push_back({std::string(kGateRealms[i]) + " Realm Unlock",
                           kRealmItemBase + static_cast<int64_t>(i), "Realm Unlock"});
      }
      for (const LevelUnlockRow& row : LEVEL_ROWS) {
          items.push_back({std::string(row.unlockName), row.unlockItemId, "Level Unlock"});
      }
      return items;
  }

  } // namespace

  std::span<const LevelUnlockRow> levelRows() {
      return LEVEL_ROWS;
  }

  std::optional<int32_t> levelSlot(int32_t realmId, int32_t index) {
      for (std::size_t slot = 0; slot < std::size(LEVEL_ROWS); ++slot) {
          if (LEVEL_ROWS[slot].realmId == realmId && LEVEL_ROWS[slot].index == index) {
              return static_cast<int32_t>(slot);
          }
      }
      return std::nullopt;
  }

  const LevelUnlockRow* findLevelRow(int32_t realmId, int32_t index) {
      const auto slot = levelSlot(realmId, index);
      return slot ? &LEVEL_ROWS[static_cast<std::size_t>(*slot)] : nullptr;
  }

  int64_t shardItemId(int32_t order) {
      return order >= 1 && order <= kShardItemCount ? kShardItemBase + order - 1 : 0;
  }

  int64_t realmItemId(int32_t gate) {
      return gate >= 1 && gate <= kRealmItemCount ? kRealmItemBase + gate - 1 : 0;
  }

  int64_t crystalLocationId(int32_t gate) {
      return gate >= kFirstCrystalGate && gate <= kLastCrystalGate
                 ? kCrystalLocationBase + gate - kFirstCrystalGate
                 : 0;
  }

  const std::vector<ProgressionItem>& progressionItems() {
      static const std::vector<ProgressionItem> items = buildItems();
      return items;
  }

  } // namespace gdl::archipelago
  ```

- [ ] **Step 6: Create `src/engine/archipelago/ProgressionState.h`.**

  ```cpp
  #pragma once

  #include <cstdint>
  #include <mutex>

  namespace gdl::archipelago {

  /**
   * A copy of what the seed turned on and what the player owns, safe to read on any thread and
   * cheap to pass around. Everything is off and empty unless the client is in Archipelago mode
   * (ArchipelagoClient::progression() returns a default one otherwise).
   */
  struct ProgressionAccess {
      bool levelUnlocks = false; ///< slot option: level portals need their unlock items
      bool realmUnlocks = false; ///< slot option: realm doors need their unlock items
      bool shards = false;       ///< slot option: shard readers use the owned shard items
      uint16_t realmMask = 0;    ///< bit g (1 to 8): the realm door of crystal gate g is owned
      uint16_t shardMask = 0;    ///< bit o (1 to 10): the shard of tower order o is owned
      uint64_t levelMask = 0;    ///< bit k: the unlock of level slot k (levelRows order) is owned
      uint32_t revision = 0;     ///< changes whenever any of the above does

      /** Whether the unlock item of the level at (realm id, place in realm) is owned. */
      bool levelOwned(int32_t realmId, int32_t index) const;
      /** Whether the realm-door item of crystal gate `gate` (1 to 8) is owned. */
      bool realmOwned(int32_t gate) const;
      bool operator==(const ProgressionAccess&) const = default;
  };

  /** The mutable, mutex-guarded source of ProgressionAccess snapshots. */
  class ProgressionState {
  public:
      enum class Option { LevelUnlocks, RealmUnlocks, Shards };

      void setOption(Option option, bool enabled);
      /** Records an owned item. False for ids outside the progression blocks and for repeats. */
      bool addItem(int64_t itemId);
      /** Forgets the owned items; the options stay. */
      void clearItems();
      /** Forgets the owned items and turns every option off. */
      void reset();
      ProgressionAccess access() const;

  private:
      mutable std::mutex m_mutex;
      ProgressionAccess m_access;
  };

  } // namespace gdl::archipelago
  ```

- [ ] **Step 7: Create `src/engine/archipelago/ProgressionState.cpp`.**

  ```cpp
  #include "engine/archipelago/ProgressionState.h"

  #include "engine/archipelago/ProgressionItems.h"

  namespace gdl::archipelago {

  namespace {

  // Sets `bit` in `mask`; true when it was not set.
  template <class Mask> bool setBit(Mask& mask, Mask bit) {
      if ((mask & bit) != 0) {
          return false;
      }
      mask = static_cast<Mask>(mask | bit);
      return true;
  }

  bool inBlock(int64_t id, int64_t base, int32_t count) {
      return id >= base && id < base + count;
  }

  } // namespace

  bool ProgressionAccess::levelOwned(int32_t realmId, int32_t index) const {
      const auto slot = levelSlot(realmId, index);
      return slot.has_value() && (levelMask & (uint64_t{1} << static_cast<uint32_t>(*slot))) != 0;
  }

  bool ProgressionAccess::realmOwned(int32_t gate) const {
      return gate >= 1 && gate <= kRealmItemCount &&
             (realmMask & (1U << static_cast<uint32_t>(gate))) != 0;
  }

  void ProgressionState::setOption(Option option, bool enabled) {
      const std::scoped_lock lock(m_mutex);
      bool& flag = option == Option::LevelUnlocks   ? m_access.levelUnlocks
                   : option == Option::RealmUnlocks ? m_access.realmUnlocks
                                                    : m_access.shards;
      if (flag != enabled) {
          flag = enabled;
          ++m_access.revision;
      }
  }

  bool ProgressionState::addItem(int64_t itemId) {
      const std::scoped_lock lock(m_mutex);
      bool added = false;
      if (inBlock(itemId, kShardItemBase, kShardItemCount)) {
          added = setBit(m_access.shardMask,
                         static_cast<uint16_t>(1U << (itemId - kShardItemBase + 1)));
      } else if (inBlock(itemId, kRealmItemBase, kRealmItemCount)) {
          added = setBit(m_access.realmMask,
                         static_cast<uint16_t>(1U << (itemId - kRealmItemBase + 1)));
      } else if (inBlock(itemId, kLevelItemBase, kLevelItemCount)) {
          added = setBit(m_access.levelMask, uint64_t{1} << (itemId - kLevelItemBase));
      }
      if (added) {
          ++m_access.revision;
      }
      return added;
  }

  void ProgressionState::clearItems() {
      const std::scoped_lock lock(m_mutex);
      if (m_access.realmMask != 0 || m_access.shardMask != 0 || m_access.levelMask != 0) {
          m_access.realmMask = 0;
          m_access.shardMask = 0;
          m_access.levelMask = 0;
          ++m_access.revision;
      }
  }

  void ProgressionState::reset() {
      const std::scoped_lock lock(m_mutex);
      const ProgressionAccess before = m_access;
      m_access = ProgressionAccess{};
      m_access.revision = before.revision;
      if (!(m_access == before)) {
          ++m_access.revision;
      }
  }

  ProgressionAccess ProgressionState::access() const {
      const std::scoped_lock lock(m_mutex);
      return m_access;
  }

  } // namespace gdl::archipelago
  ```

- [ ] **Step 8: Register the engine sources.** In `src/engine/CMakeLists.txt`, in `add_library(engine STATIC`, directly after `archipelago/ArchipelagoClient.cpp`, add:

  ```cmake
      archipelago/ProgressionItems.h
      archipelago/ProgressionItems.cpp
      archipelago/ProgressionState.h
      archipelago/ProgressionState.cpp
  ```

- [ ] **Step 9: Build and run.** `cmake --build build/windows-ninja-debug --target tests` then `build/windows-ninja-debug/tests "[progression]"`. Expected: all `[archipelago][progression]` test cases pass. If a compile error mentions `kLevelItemCount` in the `static_assert`, the regenerated `ArchipelagoLevels.inc` from Task 1 is missing or has a different row count; re-run the generator.

- [ ] **Step 10: Commit (when the developer asks).**

  ```powershell
  git add src/engine/archipelago/ProgressionItems.h src/engine/archipelago/ProgressionItems.cpp src/engine/archipelago/ProgressionState.h src/engine/archipelago/ProgressionState.cpp src/engine/CMakeLists.txt tests/engine/archipelago/ProgressionStateTests.cpp tests/CMakeLists.txt
  git commit -m "feat: add Archipelago progression item tables and state" -m "Jira: none (confirmed by developer)"
  ```

---

### Task 3: Client options, owned items, item lookup, and location detection

Wires the three slot toggles and received items into `ProgressionState`, exposes `ArchipelagoClient::progression()`, finds progression items through `getItemMapping`, and adds the two `notify...` detectors. No game code changes yet.

**Files:**

- Modify: `src/engine/archipelago/ArchipelagoClient.h`, `src/engine/archipelago/ArchipelagoClient.cpp`
- Create: `tests/engine/archipelago/ArchipelagoProgressionTests.cpp`
- Modify: `tests/CMakeLists.txt`

- [ ] **Step 1: Write the failing tests.** Create `tests/engine/archipelago/ArchipelagoProgressionTests.cpp`:

  ```cpp
  #include <cstdint>
  #include <set>
  #include <string>

  #include <catch2/catch_test_macros.hpp>

  #include "engine/archipelago/ArchipelagoClient.h"

  using gdl::archipelago::ArchipelagoClient;
  using gdl::archipelago::ProgressionAccess;

  namespace {

  /** An active client, in Archipelago mode unless told otherwise. */
  struct ModeClient {
      ArchipelagoClient client;
      explicit ModeClient(bool selected = true) {
          client.markActive();
          client.setArchipelagoModeSelected(selected);
      }
  };

  bool allOff(const ProgressionAccess& access) {
      return !access.levelUnlocks && !access.realmUnlocks && !access.shards &&
             access.realmMask == 0 && access.shardMask == 0 && access.levelMask == 0;
  }

  void option(std::string_view key, const std::string& json) {
      ArchipelagoClient::ingestSlotOptionForTest(key, json);
  }

  } // namespace

  TEST_CASE("progression toggles read booleans and 0/1 integers", "[archipelago][progression]") {
      ModeClient mode;
      CHECK(allOff(ArchipelagoClient::progression()));
      option(ArchipelagoClient::kLevelUnlockItemsKey, "true");
      CHECK(ArchipelagoClient::progression().levelUnlocks);
      option(ArchipelagoClient::kRealmUnlockItemsKey, "1");
      CHECK(ArchipelagoClient::progression().realmUnlocks);
      option(ArchipelagoClient::kShardRandomizationKey, "2");  // any non-zero integer is on
      CHECK(ArchipelagoClient::progression().shards);
      option(ArchipelagoClient::kShardRandomizationKey, "0");
      CHECK_FALSE(ArchipelagoClient::progression().shards);
      option(ArchipelagoClient::kLevelUnlockItemsKey, "false");
      CHECK_FALSE(ArchipelagoClient::progression().levelUnlocks);
  }

  TEST_CASE("malformed toggle values are treated as off", "[archipelago][progression]") {
      ModeClient mode;
      for (const char* bad : {"\"yes\"", "not json", "1.5", "[]", "null", ""}) {
          option(ArchipelagoClient::kLevelUnlockItemsKey, "true");
          option(ArchipelagoClient::kLevelUnlockItemsKey, bad);
          INFO("value " << bad);
          CHECK_FALSE(ArchipelagoClient::progression().levelUnlocks);
      }
  }

  TEST_CASE("everything is off unless Archipelago mode is selected", "[archipelago][progression]") {
      ModeClient mode(false);
      option(ArchipelagoClient::kLevelUnlockItemsKey, "true");
      option(ArchipelagoClient::kRealmUnlockItemsKey, "true");
      option(ArchipelagoClient::kShardRandomizationKey, "true");
      ArchipelagoClient::ingestItemReceivedForTest(1102);
      CHECK(allOff(ArchipelagoClient::progression()));
      mode.client.setArchipelagoModeSelected(true);
      CHECK(ArchipelagoClient::progression().levelUnlocks);  // it was recorded, just hidden
  }

  TEST_CASE("with no active client everything is off", "[archipelago][progression]") {
      ArchipelagoClient::resetSessionForTest();
      REQUIRE(ArchipelagoClient::current() == nullptr);
      CHECK(ArchipelagoClient::progression() == ProgressionAccess{});
      CHECK_FALSE(ArchipelagoClient::notifyLevelBeaten(7, 0).has_value());
      CHECK_FALSE(ArchipelagoClient::notifyCrystalTypeComplete(2).has_value());
  }

  TEST_CASE("received unlock items are owned until the next connection clears them",
            "[archipelago][progression]") {
      ModeClient mode;
      const auto before = ArchipelagoClient::progression().revision;
      ArchipelagoClient::ingestItemReceivedForTest(1102);  // Town - Fields Unlock
      ArchipelagoClient::ingestItemReceivedForTest(1094);  // Town Realm Unlock
      ArchipelagoClient::ingestItemReceivedForTest(1085);  // Mirror Shard - Mountain
      ArchipelagoClient::ingestItemReceivedForTest(999999);  // not ours
      ProgressionAccess access = ArchipelagoClient::progression();
      CHECK(access.levelOwned(7, 0));
      CHECK_FALSE(access.levelOwned(7, 1));
      CHECK(access.realmOwned(1));
      CHECK(access.shardMask == (1U << 2));
      CHECK(access.revision > before);

      option(ArchipelagoClient::kLevelUnlockItemsKey, "true");
      ArchipelagoClient::ingestItemClearForTest();  // the start of the next connection
      access = ArchipelagoClient::progression();
      CHECK(allOff(access));
  }

  TEST_CASE("shutdown forgets options and items", "[archipelago][progression]") {
      ModeClient mode;
      option(ArchipelagoClient::kRealmUnlockItemsKey, "true");
      ArchipelagoClient::ingestItemReceivedForTest(1096);
      mode.client.shutdown();
      CHECK(allOff(ArchipelagoClient::progression()));
  }

  TEST_CASE("progression items resolve by name but stay out of the chest item table",
            "[archipelago][progression]") {
      const auto* shard = ArchipelagoClient::getItemMapping("Mirror Shard - Town");
      REQUIRE(shard != nullptr);
      CHECK(shard->archipelagoId == 1084);
      CHECK(shard->recordName == "APPLE");
      CHECK(shard->gameItemType == 1);  // a power-up
      CHECK(shard->gameItemSubId == 3); // food, like the Apple it stands in for
      CHECK(shard->priority == gdl::archipelago::ItemPriority::Progression);
      CHECK(ArchipelagoClient::getItemMapping("Battlefield - Citadel Unlock")->archipelagoId ==
            1152);
      CHECK(ArchipelagoClient::getAllItemMappings().count("Mirror Shard - Town") == 0);
      CHECK(ArchipelagoClient::getItemMapping("Apple")->archipelagoId == 1010);

      const auto& progression = ArchipelagoClient::getProgressionItemMappings();
      CHECK(progression.size() == 69);
      std::set<int64_t> ids;
      for (const auto& [name, mapping] : progression) {
          CHECK(name == mapping.name);
          ids.insert(mapping.archipelagoId);
      }
      CHECK(*ids.begin() == 1084);
      CHECK(*ids.rbegin() == 1152);
      CHECK(ids.size() == 69);
  }

  TEST_CASE("location lookup by id finds the new kinds and no test levels",
            "[archipelago][progression]") {
      const auto* beat = ArchipelagoClient::findLocationById(63);
      REQUIRE(beat != nullptr);
      CHECK(beat->name == "Town - Fields - Beat Level");
      CHECK(beat->type == gdl::archipelago::kLocationTypeBeatLevel);
      CHECK(beat->level == "LEVELG1");
      CHECK(beat->localGameInstanceId == -1);
      const auto* crystals = ArchipelagoClient::findLocationById(25507);
      REQUIRE(crystals != nullptr);
      CHECK(crystals->name == "Ice - Crystal Type 8 Complete");
      CHECK(crystals->realm == "ICE");
      CHECK(crystals->type == gdl::archipelago::kLocationTypeCrystalType);
      CHECK(ArchipelagoClient::findLocationById(1)->name == "Town - Fields - Chest 1");
      CHECK(ArchipelagoClient::findLocationById(31001) == nullptr);  // the test levels
      CHECK(ArchipelagoClient::findLocationById(31501) == nullptr);
      CHECK(ArchipelagoClient::findLocationById(25508) == nullptr);
  }

  TEST_CASE("finishing a level is detected when the seed has its location",
            "[archipelago][progression]") {
      ModeClient mode;
      ArchipelagoClient::ingestValidLocationsForTest("[63]");
      CHECK(ArchipelagoClient::notifyLevelBeaten(7, 0) == 63);
      CHECK(ArchipelagoClient::notifyLevelBeaten(7, 0) == 63);  // repeats are harmless
      CHECK_FALSE(ArchipelagoClient::notifyLevelBeaten(7, 1).has_value());   // not in the seed
      CHECK_FALSE(ArchipelagoClient::notifyLevelBeaten(12, 0).has_value());  // secret
      CHECK_FALSE(ArchipelagoClient::notifyLevelBeaten(13, 0).has_value());  // tower
      CHECK_FALSE(ArchipelagoClient::notifyLevelBeaten(7, 9).has_value());
  }

  TEST_CASE("detection works with every item option off", "[archipelago][progression]") {
      ModeClient mode;
      REQUIRE(allOff(ArchipelagoClient::progression()));
      ArchipelagoClient::ingestValidLocationsForTest("[2001, 25501]");
      CHECK(ArchipelagoClient::notifyLevelBeaten(7, 4) == 2001);  // the boss level has no chests
      CHECK(ArchipelagoClient::notifyCrystalTypeComplete(2) == 25501);
  }

  TEST_CASE("nothing is detected outside Archipelago mode", "[archipelago][progression]") {
      ModeClient mode(false);
      ArchipelagoClient::ingestValidLocationsForTest("[63, 25501]");
      CHECK_FALSE(ArchipelagoClient::notifyLevelBeaten(7, 0).has_value());
      CHECK_FALSE(ArchipelagoClient::notifyCrystalTypeComplete(2).has_value());
  }

  TEST_CASE("a crystal type completes its own location, and the first type has none",
            "[archipelago][progression]") {
      ModeClient mode;
      ArchipelagoClient::ingestValidLocationsForTest("[25501, 25507]");
      CHECK(ArchipelagoClient::notifyCrystalTypeComplete(2) == 25501);
      CHECK(ArchipelagoClient::notifyCrystalTypeComplete(8) == 25507);
      CHECK_FALSE(ArchipelagoClient::notifyCrystalTypeComplete(3).has_value());  // not in the seed
      CHECK_FALSE(ArchipelagoClient::notifyCrystalTypeComplete(1).has_value());  // no location
      CHECK_FALSE(ArchipelagoClient::notifyCrystalTypeComplete(0).has_value());
      CHECK_FALSE(ArchipelagoClient::notifyCrystalTypeComplete(9).has_value());
  }
  ```

- [ ] **Step 2: Register the test.** In `tests/CMakeLists.txt`, under the `engine/archipelago/ProgressionStateTests.cpp` line, add:

  ```cmake
      engine/archipelago/ArchipelagoProgressionTests.cpp
  ```

- [ ] **Step 3: Run to verify it fails.** `cmake --build build/windows-ninja-debug --target tests`. Expected: compile errors for `kLevelUnlockItemsKey`, `ingestSlotOptionForTest`, `progression`, `notifyLevelBeaten` and the others.

- [ ] **Step 4: Edit `src/engine/archipelago/ArchipelagoClient.h`.**

  4a. Add to the include block (after the existing `<...>` includes):

  ```cpp
  #include "engine/archipelago/ProgressionItems.h"
  #include "engine/archipelago/ProgressionState.h"
  ```

  4b. Directly after the declaration of `static const LocationInfo* findLocation(std::string_view levelName, int64_t instanceId);` add:

  ```cpp
      /** The location with Archipelago id locationId (any kind), or nullptr. Valid for the life of the program. */
      static const LocationInfo* findLocationById(int64_t locationId);

      /** Slot data keys of the three progression toggles. Each value is a JSON boolean or an
       * integer where non-zero means on. Anything else, or no value, means off. */
      static constexpr std::string_view kLevelUnlockItemsKey = "level_unlock_items";
      static constexpr std::string_view kRealmUnlockItemsKey = "realm_unlock_items";
      static constexpr std::string_view kShardRandomizationKey = "shard_item_randomization";

      /**
       * The 69 progression items (shards, realm unlocks, level unlocks) keyed by name. They are not
       * part of getAllItemMappings() (the chest-content items); getItemMapping() finds both.
       */
      static const std::map<std::string, ItemMapping>& getProgressionItemMappings();

      /**
       * What the seed turned on and what the player owns, as a copy. All off and empty when there
       * is no active client or Archipelago mode was not selected. Cheap enough to call every
       * frame. Game thread only (it reads the mode flag).
       */
      static ProgressionAccess progression();

      /**
       * A level was just beaten (realm id and place in the realm, as recordLevelBeaten gets
       * them). Logs and returns the "beat level" location id when Archipelago mode is selected and
       * the seed has that location; otherwise nullopt. Stores and sends nothing.
       */
      static std::optional<int64_t> notifyLevelBeaten(int32_t realmId, int32_t levelIndex);

      /**
       * A character's count of crystal gate `gate` just reached its threshold. Logs and returns
       * the "crystal type complete" location id for gates 2 to 8 under the same conditions as
       * notifyLevelBeaten; nullopt for gate 1 and anything else. Stores and sends nothing.
       */
      static std::optional<int64_t> notifyCrystalTypeComplete(int32_t gate);
  ```

  4c. After `static void ingestItemClearForTest();` add:

  ```cpp
      /** TEST ONLY: feeds one progression toggle (raw JSON text) through its slot data handler. */
      static void ingestSlotOptionForTest(std::string_view key, const std::string& json);

      /** TEST ONLY: runs the handler APCpp calls for every item the player owns. */
      static void ingestItemReceivedForTest(int64_t itemId);
  ```

  4d. In the `private:` section, after `std::unordered_map<int64_t, LocationAssignment> m_locationAssignments;` add:

  ```cpp
      ProgressionState m_progression; // options and owned items; written on the network thread
  ```

  and after `static void onValidLocations(const std::string& json);` add:

  ```cpp
      static void onLevelUnlockOption(const std::string& json);
      static void onRealmUnlockOption(const std::string& json);
      static void onShardOption(const std::string& json);
      static void applyOption(ProgressionState::Option option, std::string_view key,
                              const std::string& json);
      // Logs and returns locationId when it is a known location the seed has; else nullopt.
      std::optional<int64_t> detectLocation(int64_t locationId) const;
  ```

- [ ] **Step 5: Edit `src/engine/archipelago/ArchipelagoClient.cpp`.**

  5a. Directly after `const std::map<std::string, LocationInfo> LOCATION_NAME_TO_ID = buildLocationMap();` add:

  ```cpp
  // A slot data toggle: a JSON boolean, or an integer where non-zero is on (Archipelago serializes
  // Toggle options as 0 or 1). nullopt when the text is neither.
  std::optional<bool> parseToggle(const std::string& json) {
      const nlohmann::json root = nlohmann::json::parse(json, nullptr, false);
      if (root.is_boolean()) {
          return root.get<bool>();
      }
      if (root.is_number_integer()) {
          return root.get<int64_t>() != 0;
      }
      return std::nullopt;
  }
  ```

  5b. Directly after the closing `};` of `ITEM_NAME_TO_MAPPING` (just before the `} // namespace` that ends the anonymous namespace) add:

  ```cpp
  // The progression items, standing in as Apples until they get their own art. Kept apart from
  // ITEM_NAME_TO_MAPPING (the chest-content items) so that table and its tests stay as they are.
  std::map<std::string, ItemMapping> buildProgressionMappings() {
      std::map<std::string, ItemMapping> mappings;
      for (const ProgressionItem& item : progressionItems()) {
          mappings.emplace(item.name, ItemMapping{item.name, item.id, kTypePowerup, kSubFood,
                                                  "APPLE", kProgression});
      }
      return mappings;
  }

  const std::map<std::string, ItemMapping> PROGRESSION_ITEM_MAPPINGS = buildProgressionMappings();
  ```

  5c. In `init()`, directly after the `AP_RegisterSlotDataRawCallback(std::string(kValidLocationsKey), ArchipelagoClient::onValidLocations);` statement add:

  ```cpp
          AP_RegisterSlotDataRawCallback(std::string(kLevelUnlockItemsKey),
                                         ArchipelagoClient::onLevelUnlockOption);
          AP_RegisterSlotDataRawCallback(std::string(kRealmUnlockItemsKey),
                                         ArchipelagoClient::onRealmUnlockOption);
          AP_RegisterSlotDataRawCallback(std::string(kShardRandomizationKey),
                                         ArchipelagoClient::onShardOption);
  ```

  5d. In `shutdown()`, directly after the final `clearAssignments();` add:

  ```cpp
      m_progression.reset();
  ```

  5e. In `onItemClear()`, directly after `self->m_scoutsRequested.store(false);` replace the `// TODO: Implement game-specific item clear logic` line with:

  ```cpp
      // Every connection starts from a clean slate: options come back with the slot data and
      // the owned items are replayed one by one.
      self->m_progression.reset();
  ```

  5f. Replace the body of `onItemReceived` with:

  ```cpp
  void ArchipelagoClient::onItemReceived(int64_t itemId, bool notifyPlayer) {
      ArchipelagoClient* const self = g_instance.load();
      if (self == nullptr) {
          return;
      }
      log::info("Archipelago: Item received - ItemID: {}, Notify: {}", itemId, notifyPlayer);
      if (self->m_progression.addItem(itemId)) {
          log::info("Archipelago: Progression item {} is now owned", itemId);
      }
  }
  ```

  5g. Directly after the definition of `onValidLocations` add:

  ```cpp
  void ArchipelagoClient::applyOption(ProgressionState::Option option, std::string_view key,
                                      const std::string& json) {
      ArchipelagoClient* const self = g_instance.load();
      if (self == nullptr) {
          return;
      }
      const std::optional<bool> enabled = parseToggle(json);
      if (!enabled) {
          log::warn("Archipelago: Slot data '{}' is not a boolean or 0/1; treated as off", key);
      }
      self->m_progression.setOption(option, enabled.value_or(false));
      log::info("Archipelago: Slot option '{}' is {}", key, enabled.value_or(false) ? "on" : "off");
  }

  void ArchipelagoClient::onLevelUnlockOption(const std::string& json) {
      applyOption(ProgressionState::Option::LevelUnlocks, kLevelUnlockItemsKey, json);
  }

  void ArchipelagoClient::onRealmUnlockOption(const std::string& json) {
      applyOption(ProgressionState::Option::RealmUnlocks, kRealmUnlockItemsKey, json);
  }

  void ArchipelagoClient::onShardOption(const std::string& json) {
      applyOption(ProgressionState::Option::Shards, kShardRandomizationKey, json);
  }

  void ArchipelagoClient::ingestSlotOptionForTest(std::string_view key, const std::string& json) {
      if (key == kLevelUnlockItemsKey) {
          onLevelUnlockOption(json);
      } else if (key == kRealmUnlockItemsKey) {
          onRealmUnlockOption(json);
      } else if (key == kShardRandomizationKey) {
          onShardOption(json);
      }
  }

  void ArchipelagoClient::ingestItemReceivedForTest(int64_t itemId) {
      onItemReceived(itemId, false);
  }
  ```

  5h. Replace `ArchipelagoClient::getItemMapping` with the version that falls back to the progression items, and add the new static functions after `getAllItemMappings`:

  ```cpp
  const ItemMapping* ArchipelagoClient::getItemMapping(const std::string& itemName) {
      const auto it = ITEM_NAME_TO_MAPPING.find(itemName);
      if (it != ITEM_NAME_TO_MAPPING.end()) {
          return &it->second;
      }
      const auto progression = PROGRESSION_ITEM_MAPPINGS.find(itemName);
      return progression == PROGRESSION_ITEM_MAPPINGS.end() ? nullptr : &progression->second;
  }

  const std::map<std::string, ItemMapping>& ArchipelagoClient::getProgressionItemMappings() {
      return PROGRESSION_ITEM_MAPPINGS;
  }

  const LocationInfo* ArchipelagoClient::findLocationById(int64_t locationId) {
      const auto found = std::ranges::find_if(LOCATION_NAME_TO_ID, [&](const auto& entry) {
          return entry.second.archipelagoId == locationId;
      });
      return found == LOCATION_NAME_TO_ID.end() ? nullptr : &found->second;
  }

  ProgressionAccess ArchipelagoClient::progression() {
      const ArchipelagoClient* const client = g_instance.load();
      if (client == nullptr || !client->m_archipelagoModeSelected) {
          return {};
      }
      return client->m_progression.access();
  }

  std::optional<int64_t> ArchipelagoClient::detectLocation(int64_t locationId) const {
      const LocationInfo* const location = findLocationById(locationId);
      if (location == nullptr) {
          return std::nullopt;
      }
      if (!isValidLocation(locationId)) {
          log::trace("Archipelago: {} is not in this seed; not detected", location->name);
          return std::nullopt;
      }
      log::info("Archipelago: Location detected - {} (ID {})", location->name, locationId);
      return locationId;
  }

  std::optional<int64_t> ArchipelagoClient::notifyLevelBeaten(int32_t realmId,
                                                              int32_t levelIndex) {
      const ArchipelagoClient* const client = g_instance.load();
      const LevelUnlockRow* const row = findLevelRow(realmId, levelIndex);
      if (client == nullptr || !client->m_archipelagoModeSelected || row == nullptr) {
          return std::nullopt;
      }
      return client->detectLocation(row->beatLocationId);
  }

  std::optional<int64_t> ArchipelagoClient::notifyCrystalTypeComplete(int32_t gate) {
      const ArchipelagoClient* const client = g_instance.load();
      const int64_t locationId = crystalLocationId(gate);
      if (client == nullptr || !client->m_archipelagoModeSelected || locationId == 0) {
          return std::nullopt;
      }
      return client->detectLocation(locationId);
  }
  ```

  Remove the old `getItemMapping` definition so there is only one.

- [ ] **Step 6: Build and run.** `cmake --build build/windows-ninja-debug --target tests`, then `build/windows-ninja-debug/tests "[archipelago]"`. Expected: every `[archipelago]` test passes, the old ones included and unchanged ("item table has the expected number of entries" still sees 84). If an old test fails, stop and report; do not edit it.

- [ ] **Step 7: Commit (when the developer asks).**

  ```powershell
  git add src/engine/archipelago/ArchipelagoClient.h src/engine/archipelago/ArchipelagoClient.cpp tests/engine/archipelago/ArchipelagoProgressionTests.cpp tests/CMakeLists.txt
  git commit -m "feat: track Archipelago progression options, owned items and location detection" -m "Jira: none (confirmed by developer)"
  ```

---

### Task 4: TowerAccess honours realm, level and shard items

> **Status: done 2026-10-31.** After review, `portalOpen` was split to stay under the complexity limit: new private `realmRequirementMet` (shared per-realm rule), `chainedPortalOpen` (the vanilla rule, with the shift guarded for gates above 8) and `unlockedPortalOpen` is now one line. Behaviour is unchanged. Seven more tests were added (Underworld item, level and shard options together, Underworld runes with shard items, vanilla fallback for worlds without an unlock item, start markers, a two-character party, realm and shard options together). The repository files are the source of truth; the listings below are the original text.

`TowerAccess` answers `worldOpen`, `portalOpen` and `startMarker`. With the options on, the owned items decide; with them off (or no client) nothing changes. `TowerAccess` gets **no new data member** (`visitNativeState` destructures every member); each public query fetches the snapshot itself.

**Files:**

- Modify: `src/game/world/TowerAccess.h`, `src/game/world/TowerAccess.cpp`
- Create: `tests/game/world/TowerAccessProgressionTests.cpp`
- Modify: `tests/CMakeLists.txt`

- [ ] **Step 1: Write the failing tests.** Create `tests/game/world/TowerAccessProgressionTests.cpp`:

  ```cpp
  #include <span>
  #include <string_view>
  #include <vector>

  #include <catch2/catch_test_macros.hpp>

  #include "engine/archipelago/ArchipelagoClient.h"
  #include "engine/core/Types.h"

  #include "game/players/CharacterSave.h"
  #include "game/players/ClassData.h"
  #include "game/players/Party.h"
  #include "game/players/Progression.h"
  #include "game/world/TowerAccess.h"

  namespace {

  using namespace gdl;
  using namespace gdl::game;
  using gdl::archipelago::ArchipelagoClient;

  constexpr s32 kTown = 7;
  constexpr s32 kMountain = 2;
  constexpr s32 kTempleWorld = TowerAccess::kTempleWorld;
  constexpr s32 kUnderworld = TowerAccess::kUnderworldWorld;
  constexpr s32 kBattlefield = TowerAccess::kBattlefieldWorld;
  constexpr s32 kTownGate = 1;                 ///< wants 15 crystals
  constexpr int64_t kTownRealmItem = 1094;     ///< Town Realm Unlock
  constexpr int64_t kMountainRealmItem = 1095; ///< Mountain Realm Unlock
  constexpr int64_t kFieldsItem = 1102;        ///< Town - Fields Unlock (level 0 of the town)
  constexpr int64_t kCemeteryItem = 1104;      ///< Town - Cemetary Unlock (level 2)
  constexpr int64_t kTempleFirstItem = 1145;   ///< Temple - Temple Unlock (level 0)
  constexpr int64_t kTrenchesItem = 1149;      ///< Battlefield - Trenches Unlock (level 0)
  constexpr int64_t kCitadelItem = 1152;       ///< Battlefield - Citadel Unlock (level 3)
  constexpr int64_t kFirstShardItem = 1084;    ///< Mirror Shard - Town, order 1

  /** An active client in Archipelago mode; the helpers feed it slot data and items. */
  struct Seed {
      ArchipelagoClient client;
      Seed() {
          client.markActive();
          client.setArchipelagoModeSelected(true);
      }
      static void on(std::string_view key) { ArchipelagoClient::ingestSlotOptionForTest(key, "true"); }
      static void own(int64_t id) { ArchipelagoClient::ingestItemReceivedForTest(id); }
      /** Owns the shard items for tower orders 1 to `last`. */
      static void ownShards(s32 last) {
          for (s32 order = 1; order <= last; ++order) {
              own(kFirstShardItem + order - 1);
          }
      }
  };

  TEST_CASE("realm unlock items replace the crystal gate", "[game][world][tower-access][archipelago]") {
      Seed seed;
      Seed::on(ArchipelagoClient::kRealmUnlockItemsKey);
      std::vector<ClassProgress> party(1);
      party[0].crystals[kTownGate] = 15;
      REQUIRE_FALSE(TowerAccess{party}.worldOpen(kTown));  // the crystals no longer count
      Seed::own(kTownRealmItem);
      REQUIRE(TowerAccess{party}.worldOpen(kTown));
      party[0].crystals[kTownGate] = 0;                     // and the item is enough on its own
      REQUIRE(TowerAccess{party}.worldOpen(kTown));
      REQUIRE_FALSE(TowerAccess{party}.worldOpen(kMountain));  // another realm's door
      Seed::own(kMountainRealmItem);
      REQUIRE(TowerAccess{party}.worldOpen(kMountain));
  }

  TEST_CASE("a Sumner and a finished count do not bypass realm unlock items",
            "[game][world][tower-access][archipelago]") {
      Seed seed;
      Seed::on(ArchipelagoClient::kRealmUnlockItemsKey);
      std::vector<CharacterSave> party(1);
      party[0].character = kSumnerClass;
      party[0].progress().crystals[kTownGate] = -1;
      REQUIRE_FALSE(TowerAccess{std::span<const CharacterSave>{party}}.worldOpen(kTown));
      Seed::own(kTownRealmItem);
      REQUIRE(TowerAccess{std::span<const CharacterSave>{party}}.worldOpen(kTown));
  }

  TEST_CASE("with the realm option off the crystal gate is unchanged",
            "[game][world][tower-access][archipelago]") {
      Seed seed;
      Seed::own(kTownRealmItem);  // owned, but the seed did not turn the option on
      std::vector<ClassProgress> party(1);
      party[0].crystals[kTownGate] = 14;
      REQUIRE_FALSE(TowerAccess{party}.worldOpen(kTown));
      party[0].crystals[kTownGate] = 15;
      REQUIRE(TowerAccess{party}.worldOpen(kTown));
  }

  TEST_CASE("start markers follow the realm unlock items", "[game][world][tower-access][archipelago]") {
      Seed seed;
      Seed::on(ArchipelagoClient::kRealmUnlockItemsKey);
      const std::vector<ClassProgress> party(1);
      REQUIRE(TowerAccess{party}.startMarker(1) == 0);  // marker 1 stands among the town's portals
      Seed::own(kTownRealmItem);
      REQUIRE(TowerAccess{party}.startMarker(1) == 1);
  }

  TEST_CASE("level unlock items replace the beaten chain, even for the first portal",
            "[game][world][tower-access][archipelago]") {
      Seed seed;
      Seed::on(ArchipelagoClient::kLevelUnlockItemsKey);
      std::vector<ClassProgress> party(1);
      const auto access = [&] { return TowerAccess{party}; };
      REQUIRE_FALSE(access().portalOpen(kTown, 0));
      Seed::own(kFieldsItem);
      REQUIRE(access().portalOpen(kTown, 0));
      REQUIRE_FALSE(access().portalOpen(kTown, 1));
      Seed::own(kCemeteryItem);  // level 2 opens though level 1 was never beaten
      REQUIRE(access().portalOpen(kTown, 2));
      party[0].levels.recordBeaten(kTown, 0);  // beating a level opens nothing now
      REQUIRE_FALSE(access().portalOpen(kTown, 1));
  }

  TEST_CASE("with the level option off the beaten chain is unchanged",
            "[game][world][tower-access][archipelago]") {
      Seed seed;
      Seed::own(kCemeteryItem);
      std::vector<ClassProgress> party(1);
      REQUIRE(TowerAccess{party}.portalOpen(kTown, 0));
      REQUIRE_FALSE(TowerAccess{party}.portalOpen(kTown, 2));
      party[0].levels.recordBeaten(kTown, 1);
      REQUIRE(TowerAccess{party}.portalOpen(kTown, 2));
  }

  TEST_CASE("temple, underworld and battlefield portals still want their realm open",
            "[game][world][tower-access][archipelago]") {
      Seed seed;
      Seed::on(ArchipelagoClient::kLevelUnlockItemsKey);
      std::vector<ClassProgress> party(1);
      Seed::own(kTempleFirstItem);
      Seed::own(kTrenchesItem);
      Seed::own(kCitadelItem);
      REQUIRE_FALSE(TowerAccess{party}.portalOpen(kTempleWorld, 0));  // the realm is shut
      party[0].relics.shards = TowerAccess::kTempleShards;            // earned (the shard option is off)
      REQUIRE(TowerAccess{party}.portalOpen(kTempleWorld, 0));

      REQUIRE_FALSE(TowerAccess{party}.portalOpen(kBattlefield, 0));
      party[0].relics.shards = TowerAccess::kBattlefieldShards;
      REQUIRE(TowerAccess{party}.portalOpen(kBattlefield, 0));        // no earlier level needed
      REQUIRE_FALSE(TowerAccess{party}.portalOpen(kBattlefield, TowerAccess::kGarmGate));
      party[0].relics.runes = TowerAccess::kGarmRunes;                // all thirteen runestones
      REQUIRE(TowerAccess{party}.portalOpen(kBattlefield, TowerAccess::kGarmGate));
  }

  TEST_CASE("shard items replace the shards the party earned",
            "[game][world][tower-access][archipelago]") {
      Seed seed;
      Seed::on(ArchipelagoClient::kShardRandomizationKey);
      std::vector<ClassProgress> party(1);
      party[0].relics.shards = TowerAccess::kTempleShards;  // earned by boss kills: ignored
      REQUIRE_FALSE(TowerAccess{party}.worldOpen(kTempleWorld));
      Seed::ownShards(8);
      REQUIRE(TowerAccess{party}.worldOpen(kTempleWorld));
      party[0].relics.shards = 0;  // the earned ones were never needed
      REQUIRE(TowerAccess{party}.worldOpen(kTempleWorld));

      REQUIRE_FALSE(TowerAccess{party}.worldOpen(kUnderworld));  // shards 1 to 9 and twelve runes
      party[0].relics.runes = TowerAccess::kUnderworldRunes;
      Seed::ownShards(9);
      REQUIRE(TowerAccess{party}.worldOpen(kUnderworld));
      REQUIRE_FALSE(TowerAccess{party}.worldOpen(kBattlefield));  // wants the tenth too
      Seed::ownShards(10);
      REQUIRE(TowerAccess{party}.worldOpen(kBattlefield));
  }

  TEST_CASE("with the shard option off earned shards still open the temple",
            "[game][world][tower-access][archipelago]") {
      Seed seed;
      Seed::ownShards(10);  // owned, but the option is off
      std::vector<ClassProgress> party(1);
      REQUIRE_FALSE(TowerAccess{party}.worldOpen(kTempleWorld));
      party[0].relics.shards = TowerAccess::kTempleShards;
      REQUIRE(TowerAccess{party}.worldOpen(kTempleWorld));
  }

  } // namespace
  ```

- [ ] **Step 2: Register the test.** In `tests/CMakeLists.txt`, under `game/world/TowerAccessTests.cpp` inside `add_executable(tests`, add `game/world/TowerAccessProgressionTests.cpp`.

- [ ] **Step 3: Run to verify it fails.** `cmake --build build/windows-ninja-debug --target tests` then `build/windows-ninja-debug/tests "[archipelago][tower-access]"`. Expected: it compiles (all APIs exist from Task 3) and the item-gated tests FAIL (the gates ignore items); the three "option off" tests pass.

- [ ] **Step 4: Edit `src/game/world/TowerAccess.h`.**

  4a. Add to the includes: `#include "engine/archipelago/ProgressionState.h"`.

  4b. In the `private:` section replace `bool gateMet(s32 gate) const;` with:

  ```cpp
      // The owned-item snapshot is passed down so one public query reads it once.
      bool gateMet(s32 gate, const archipelago::ProgressionAccess& items) const;
      bool worldOpen(s32 world, const archipelago::ProgressionAccess& items) const;
      bool unlockedPortalOpen(s32 world, s32 gate,
                              const archipelago::ProgressionAccess& items) const;
  ```

  4c. Extend the class comment's last sentence with: `In Archipelago mode the seed can replace the crystal gates, the shards and the level-before-beaten rule with owned items (see ArchipelagoClient::progression()); the runestone and shard requirements of the temple, underworld and battlefield, and the battlefield's thirteen-runestone gate, stay as they are.`

- [ ] **Step 5: Edit `src/game/world/TowerAccess.cpp`.**

  5a. Add `#include "engine/archipelago/ArchipelagoClient.h"` to the includes.

  5b. Replace `TowerAccess::gateMet`, `TowerAccess::worldOpen` and `TowerAccess::portalOpen` with:

  ```cpp
  /** Whether the party meets a crystal gate: a Sumner, a count marked complete, or the most
   * anyone holds reaching what the gate wants (towerLevelStatus, then the best). With the
   * seed's realm option on, only the gate's realm-unlock item opens it. */
  bool TowerAccess::gateMet(s32 gate, const archipelago::ProgressionAccess& items) const {
      if (gate < 0 || static_cast<usize>(gate) >= m_crystals.size()) {
          return false;
      }
      if (items.realmUnlocks && gate >= 1 && gate <= archipelago::kRealmItemCount) {
          return items.realmOwned(gate);
      }
      const auto index = static_cast<usize>(gate);
      if (m_anyone && (m_sumner || m_gatesDone[index])) {
          return true;
      }
      return m_crystals[index] >= LevelTriggers::crystalsNeeded(gate);
  }

  bool TowerAccess::worldOpen(s32 world) const {
      return worldOpen(world, archipelago::ArchipelagoClient::progression());
  }

  bool TowerAccess::worldOpen(s32 world, const archipelago::ProgressionAccess& items) const {
      // With shard randomization on, the owned shard items stand in for the earned shards.
      const u16 shards = items.shards ? items.shardMask : m_shards;
      switch (world) {
      case kTowerWorld: return true;
      case kTempleWorld: return holds(shards, kTempleShards);
      case kUnderworldWorld:
          return holds(shards, kUnderworldShards) && holds(m_runes, kUnderworldRunes);
      case kBattlefieldWorld: return holds(shards, kBattlefieldShards);
      default: break;
      }
      return worldInRange(world) && gateMet(kWorldGates[static_cast<usize>(world)], items);
  }

  /** The level-unlock rule: the item, and what the realm still wants (its shards and
  * runestones; the battlefield's fourth level also wants all thirteen runestones). */
  bool TowerAccess::unlockedPortalOpen(s32 world, s32 gate,
                                       const archipelago::ProgressionAccess& items) const {
      if (!items.levelOwned(world, gate)) {
          return false;
      }
      switch (world) {
      case kTempleWorld:
      case kUnderworldWorld: return worldOpen(world, items);
      case kBattlefieldWorld:
          return worldOpen(world, items) && (gate != kGarmGate || holds(m_runes, kGarmRunes));
      default: return true;
      }
  }

  bool TowerAccess::portalOpen(s32 world, s32 gate) const {
      if (!worldInRange(world) || gate < 0) {
          return false;
      }
      const archipelago::ProgressionAccess items = archipelago::ArchipelagoClient::progression();
      if (items.levelUnlocks && archipelago::findLevelRow(world, gate) != nullptr) {
          return unlockedPortalOpen(world, gate, items);
      }
      // A realm's first portal always stands; each after it wants the level before beaten.
      const auto previousBeaten = [&] {
          return gate == 0 ||
                 (m_beaten[static_cast<usize>(world)] & (1U << static_cast<u32>(gate - 1))) != 0;
      };
      switch (world) {
      case kTempleWorld:
      case kUnderworldWorld: return worldOpen(world, items);
      case kBattlefieldWorld:
          if (!worldOpen(world, items)) {
              return false;
          }
          return gate == kGarmGate ? holds(m_runes, kGarmRunes) : previousBeaten();
      default: return previousBeaten();
      }
  }
  ```

  The remaining members (`liftsOpen`, `startMarker`, `add`, ...) stay as they are; `startMarker` calls the public `worldOpen(world)`.

- [ ] **Step 6: Build and run.** `cmake --build build/windows-ninja-debug --target tests`, then `build/windows-ninja-debug/tests "[tower-access]"`. Expected: the new tests pass and every existing `[tower-access]` test still passes unmodified.

- [ ] **Step 7: Commit (when the developer asks).**

  ```powershell
  git add src/game/world/TowerAccess.h src/game/world/TowerAccess.cpp tests/game/world/TowerAccessProgressionTests.cpp tests/CMakeLists.txt
  git commit -m "feat: let Archipelago items open tower realms, portals and shard-gated worlds" -m "Jira: none (confirmed by developer)"
  ```

---

### Task 5: Physical crystal doors honour realm unlock items

> **Status: done 2026-10-31.** Implemented as listed; four extra tests were added (out-of-range gates keep the vanilla rule, the Town door, the level option alone, mode not selected). The new tests are tagged `[level-triggers]`; the existing level-trigger tests are tagged `[triggers]`, so run both tags.

The tower's crystal doors are evaluated every frame through the static `LevelTriggers::crystalsMet`. It needs the same realm-item rule as `TowerAccess::gateMet`.

**Files:**

- Modify: `src/game/world/LevelTriggers.cpp`
- Create: `tests/game/world/LevelTriggersProgressionTests.cpp`
- Modify: `tests/CMakeLists.txt`

- [ ] **Step 1: Write the failing tests.** Create `tests/game/world/LevelTriggersProgressionTests.cpp`:

  ```cpp
  #include <catch2/catch_test_macros.hpp>

  #include "engine/archipelago/ArchipelagoClient.h"

  #include "game/world/LevelTriggers.h"

  namespace {

  using namespace gdl;
  using namespace gdl::game;
  using gdl::archipelago::ArchipelagoClient;

  constexpr s32 kMountainGate = 2;               ///< wants 100 crystals
  constexpr int64_t kMountainRealmItem = 1095;   ///< Mountain Realm Unlock

  TEST_CASE("a crystal door opens on crystals when realm unlocks are off",
            "[game][world][level-triggers][archipelago]") {
      TriggerVisitor visitor;
      visitor.crystals[kMountainGate] = LevelTriggers::crystalsNeeded(kMountainGate) - 1;
      CHECK_FALSE(LevelTriggers::crystalsMet(visitor, kMountainGate));
      visitor.crystals[kMountainGate] = LevelTriggers::crystalsNeeded(kMountainGate);
      CHECK(LevelTriggers::crystalsMet(visitor, kMountainGate));
  }

  TEST_CASE("with realm unlocks on a crystal door opens only for its item",
            "[game][world][level-triggers][archipelago]") {
      ArchipelagoClient client;
      client.markActive();
      client.setArchipelagoModeSelected(true);
      ArchipelagoClient::ingestSlotOptionForTest(ArchipelagoClient::kRealmUnlockItemsKey, "true");

      TriggerVisitor rich;
      rich.crystals[kMountainGate] = LevelTriggers::crystalsNeeded(kMountainGate);
      rich.sumner = true;
      CHECK_FALSE(LevelTriggers::crystalsMet(rich, kMountainGate));  // neither crystals nor Sumner
      rich.crystals[kMountainGate] = -1;                              // nor a finished count
      CHECK_FALSE(LevelTriggers::crystalsMet(rich, kMountainGate));

      ArchipelagoClient::ingestItemReceivedForTest(kMountainRealmItem);
      const TriggerVisitor nobody{};  // no crystals at all
      CHECK(LevelTriggers::crystalsMet(nobody, kMountainGate));
      CHECK_FALSE(LevelTriggers::crystalsMet(nobody, 3));  // another realm's door
  }

  } // namespace
  ```

- [ ] **Step 2: Register the test.** In `tests/CMakeLists.txt`, under `game/world/LevelTriggersTests.cpp` (inside `add_executable(tests`), add `game/world/LevelTriggersProgressionTests.cpp`.

- [ ] **Step 3: Run to verify it fails.** Build and run `build/windows-ninja-debug/tests "[level-triggers][archipelago]"`. Expected: "with realm unlocks on..." fails at the first `CHECK_FALSE` (the Sumner and the crystals still open the door).

- [ ] **Step 4: Edit `src/game/world/LevelTriggers.cpp`.** Add `#include "engine/archipelago/ArchipelagoClient.h"` to the includes, and replace `LevelTriggers::crystalsMet` with:

  ```cpp
  bool LevelTriggers::crystalsMet(const TriggerVisitor& visitor, s32 realm) {
      if (realm < 0 || static_cast<usize>(realm) >= kRealmCount) {
          return false;
      }
      // With the seed's realm option on, only the gate's realm-unlock item opens it.
      const archipelago::ProgressionAccess items = archipelago::ArchipelagoClient::progression();
      if (items.realmUnlocks && realm >= 1 && realm <= archipelago::kRealmItemCount) {
          return items.realmOwned(realm);
      }
      const s32 crystals = visitor.crystals[static_cast<usize>(realm)];
      return visitor.sumner || crystals < 0 || crystals >= crystalsNeeded(realm);
  }
  ```

  Update the declaration comment in `LevelTriggers.h` to end with: `With the seed's realm option on, only the realm's unlock item opens the gate (no Sumner, crystals or finished count).`

- [ ] **Step 5: Build and run.** `build/windows-ninja-debug/tests "[level-triggers]"`. Expected: new tests pass; all existing level-trigger tests (which run without a client) pass unmodified.

- [ ] **Step 6: Commit (when the developer asks).**

  ```powershell
  git add src/game/world/LevelTriggers.h src/game/world/LevelTriggers.cpp tests/game/world/LevelTriggersProgressionTests.cpp tests/CMakeLists.txt
  git commit -m "feat: gate the tower's crystal doors on realm unlock items" -m "Jira: none (confirmed by developer)"
  ```

---

### Task 6: Every shard reader sees the owned shard items

> **Status: done 2026-10-31.** Implemented as listed, plus four extra `ProgressionView` tests (other fields untouched, nothing owned shows no shard, two characters get the same shards, mode not selected is ignored). The existing shard-related suites (`[tower-relics]`, `[tower-completion]`, `[pickups]`, `[party-hud]`, `[inventory-panel]`, `[rune-meter]`, `[hints]`, `[boss-sequence]`) pass unmodified. **Known pre-existing failure:** the existing test "G4 exit scenario walks both prerequisite switches and climbs the final stairs" (`tests/game/screens/PlaySceneG4Tests.cpp:100`) fails; it fails identically with every file this feature changed reverted to HEAD, so it is caused by other uncommitted work in the tree (likely the chest-swap changes in `LevelFixtures.cpp` / `Chests.*`), not by this plan. Do not change that test as part of this work.

With the shard option on, the HUD, inventory panel, Sumner's hints, the rune meter and the window ceremony must read the owned items (FR-013), boss kills must stop awarding shards, and a received shard must behave as newly earned (the ceremony queue is built from `shards`/`pendingShards`).

**Files:**

- Create: `src/game/players/ProgressionView.h`, `src/game/players/ProgressionView.cpp`, `tests/game/players/ProgressionViewTests.cpp`
- Modify: `src/game/CMakeLists.txt`, `tests/CMakeLists.txt`
- Modify: `src/game/screens/PartyHud.cpp`, `src/game/screens/InventoryPanel.cpp`, `src/game/world/SumnerHints.cpp`, `src/game/screens/RuneMeter.cpp`, `src/game/screens/PlaySceneRelics.cpp`, `src/game/screens/BossSequence.cpp`

- [ ] **Step 1: Write the failing tests.** Create `tests/game/players/ProgressionViewTests.cpp`:

  ```cpp
  #include <catch2/catch_test_macros.hpp>

  #include "engine/archipelago/ArchipelagoClient.h"
  #include "engine/core/Types.h"

  #include "game/players/ProgressionView.h"
  #include "game/players/Relics.h"

  namespace {

  using namespace gdl;
  using namespace gdl::game;
  using gdl::archipelago::ArchipelagoClient;

  constexpr u16 kProvinces = 0x1FE;  // orders 1 to 8
  constexpr int64_t kTownShard = 1084;
  constexpr int64_t kMountainShard = 1085;
  constexpr int64_t kTempleShard = 1092;
  constexpr int64_t kUnderworldShard = 1093;

  struct Seed {
      ArchipelagoClient client;
      explicit Seed(bool shardOption) {
          client.markActive();
          client.setArchipelagoModeSelected(true);
          if (shardOption) {
              ArchipelagoClient::ingestSlotOptionForTest(
                  ArchipelagoClient::kShardRandomizationKey, "true");
          }
      }
  };

  TEST_CASE("without shard randomization the readers see the earned shards",
            "[game][players][progression-view][archipelago]") {
      Seed seed(false);
      ArchipelagoClient::ingestItemReceivedForTest(kTownShard);  // owned, option off
      Relics relics;
      relics.shards = kProvinces;
      relics.pendingShards = 1U << 3;
      CHECK(shardsSeen(relics) == kProvinces);
      CHECK(shardSeen(relics, 3));
      const Relics seen = relicsSeen(relics);
      CHECK(seen.shards == kProvinces);
      CHECK(seen.pendingShards == (1U << 3));
      CHECK_FALSE(addOwnedShards(relics));  // nothing is granted
  }

  TEST_CASE("with shard randomization the readers see only the owned items",
            "[game][players][progression-view][archipelago]") {
      Seed seed(true);
      ArchipelagoClient::ingestItemReceivedForTest(kMountainShard);  // order 2
      Relics relics;
      relics.shards = kProvinces;  // earned by boss kills
      relics.pendingShards = kProvinces;
      CHECK(shardsSeen(relics) == (1U << 2));
      CHECK(shardSeen(relics, 2));
      CHECK_FALSE(shardSeen(relics, 3));
      const Relics seen = relicsSeen(relics);
      CHECK(seen.shards == (1U << 2));
      CHECK(seen.pendingShards == (1U << 2));  // a ceremony only for what is owned
      CHECK(seen.runes == relics.runes);       // nothing else changes
  }

  TEST_CASE("shard orders outside the tower's range are never seen",
            "[game][players][progression-view][archipelago]") {
      Relics relics;
      relics.shards = 0xFFFF;
      CHECK_FALSE(shardSeen(relics, -1));
      CHECK_FALSE(shardSeen(relics, 16));
  }

  TEST_CASE("owned shards are added as newly earned, once",
            "[game][players][progression-view][archipelago]") {
      Seed seed(true);
      ArchipelagoClient::ingestItemReceivedForTest(kTownShard);
      ArchipelagoClient::ingestItemReceivedForTest(kTempleShard);
      ArchipelagoClient::ingestItemReceivedForTest(kUnderworldShard);
      Relics relics;
      CHECK(addOwnedShards(relics));
      CHECK(relics.shards == ((1U << 1) | (1U << 9) | (1U << 10)));
      // The temple's shard is shown in the ceremony queue; the underworld's has no window piece.
      CHECK(relics.pendingShards == ((1U << 1) | (1U << 9)));
      CHECK_FALSE(addOwnedShards(relics));
      relics.pendingShards = 0;  // shown
      CHECK_FALSE(addOwnedShards(relics));
      CHECK(relics.pendingShards == 0);
  }

  } // namespace
  ```

- [ ] **Step 2: Register.** In `tests/CMakeLists.txt`, under `game/players/RelicsTests.cpp` add `game/players/ProgressionViewTests.cpp`. In `src/game/CMakeLists.txt`, under `players/Relics.cpp` add:

  ```cmake
      players/ProgressionView.h
      players/ProgressionView.cpp
  ```

- [ ] **Step 3: Run to verify it fails.** Build; expected compile error: `game/players/ProgressionView.h: No such file`.

- [ ] **Step 4: Create `src/game/players/ProgressionView.h`.**

  ```cpp
  #pragma once

  #include "engine/core/Types.h"

  #include "game/players/Relics.h"

  namespace gdl::game {

  /**
   * How readers of a character's shards see them. With the seed's shard randomization on, the
   * shards are the owned Archipelago shard items (one set for the whole party); otherwise they are
   * the ones the character earned. The tower's window ceremony, the HUD, the inventory panel,
   * Sumner's hints and the rune meter all read through these.
   */
  u16 shardsSeen(const Relics& relics);

  /** Whether the shard of tower order `order` (0 to 15) is seen. */
  bool shardSeen(const Relics& relics, s32 order);

  /** A copy of `relics` whose shards, and pending shards, are the seen ones. */
  Relics relicsSeen(const Relics& relics);

  /**
   * With shard randomization on, adds every owned shard the character lacks as newly earned
   * (so the window ceremony plays on the next return to the tower). True if any was added;
   * always false with the option off.
   */
  bool addOwnedShards(Relics& relics);

  } // namespace gdl::game
  ```

- [ ] **Step 5: Create `src/game/players/ProgressionView.cpp`.**

  ```cpp
  #include "game/players/ProgressionView.h"

  #include "engine/archipelago/ArchipelagoClient.h"
  #include "engine/archipelago/ProgressionItems.h"

  namespace gdl::game {

  namespace {
  constexpr s32 kMostShardOrder = 15;  // Relics::shards is a u16, a bit per order
  }

  u16 shardsSeen(const Relics& relics) {
      const archipelago::ProgressionAccess items = archipelago::ArchipelagoClient::progression();
      return items.shards ? items.shardMask : relics.shards;
  }

  bool shardSeen(const Relics& relics, s32 order) {
      if (order < 0 || order > kMostShardOrder) {
          return false;
      }
      return (shardsSeen(relics) & (1U << static_cast<u32>(order))) != 0;
  }

  Relics relicsSeen(const Relics& relics) {
      const archipelago::ProgressionAccess items = archipelago::ArchipelagoClient::progression();
      if (!items.shards) {
          return relics;
      }
      Relics seen = relics;
      seen.shards = items.shardMask;
      seen.pendingShards = static_cast<u16>(relics.pendingShards & items.shardMask);
      return seen;
  }

  bool addOwnedShards(Relics& relics) {
      const archipelago::ProgressionAccess items = archipelago::ArchipelagoClient::progression();
      if (!items.shards) {
          return false;
      }
      bool added = false;
      for (s32 order = 1; order <= archipelago::kShardItemCount; ++order) {
          if ((items.shardMask & (1U << static_cast<u32>(order))) != 0) {
              added = relics.addShard(order) || added;
          }
      }
      return added;
  }

  } // namespace gdl::game
  ```

- [ ] **Step 6: Switch the readers.** Add `#include "game/players/ProgressionView.h"` to each file below and make exactly this change.

  - `src/game/screens/PartyHud.cpp` (about line 229): `view.bossKeys = save.progress().relics.shards;` becomes `view.bossKeys = shardsSeen(save.progress().relics);`
  - `src/game/screens/InventoryPanel.cpp` (about line 106): `contents.shards = progress.relics.shards;` becomes `contents.shards = shardsSeen(progress.relics);`
  - `src/game/world/SumnerHints.cpp` (about line 71): `if (relics.hasShard(LevelRef::orderOf(world))) {` becomes `if (shardSeen(relics, LevelRef::orderOf(world))) {`
  - `src/game/screens/RuneMeter.cpp` (about line 24): `: progress.relics.hasShard(LevelRef::orderOf(kTemple));` becomes `: shardSeen(progress.relics, LevelRef::orderOf(kTemple));`
  - `src/game/screens/PlaySceneRelics.cpp`, in `PlayScene::beginTowerRelics()`: `collection.push_back(runtime.actor.save().progress().relics);` becomes `collection.push_back(relicsSeen(runtime.actor.save().progress().relics));`. (`TowerRelics::begin` and `TowerCompletion::pending` then build the ceremony from the seen shards; the loop after it still clears the real pending bits.)
  - `src/game/screens/BossSequence.cpp`, in the loop near line 256. Add `#include "engine/archipelago/ArchipelagoClient.h"`. Directly above `u16 found = 0;` add `const bool shardsFromItems = archipelago::ArchipelagoClient::progression().shards;` and change `if (runtime.life == PlayerLife::Standing) {` (the one guarding `addShard(order)`) to `if (runtime.life == PlayerLife::Standing && !shardsFromItems) {`. With the option on, a boss's fall no longer awards its shard (the item does).

- [ ] **Step 7: Build and run.** `cmake --build build/windows-ninja-debug --target tests`; `build/windows-ninja-debug/tests "[progression-view]"` then `build/windows-ninja-debug/tests "[tower-relics],[tower-completion],[pickups]"` (existing; must pass unmodified).

- [ ] **Step 8: Commit (when the developer asks).**

  ```powershell
  git add src/game/players/ProgressionView.h src/game/players/ProgressionView.cpp src/game/CMakeLists.txt src/game/screens/PartyHud.cpp src/game/screens/InventoryPanel.cpp src/game/world/SumnerHints.cpp src/game/screens/RuneMeter.cpp src/game/screens/PlaySceneRelics.cpp src/game/screens/BossSequence.cpp tests/game/players/ProgressionViewTests.cpp tests/CMakeLists.txt
  git commit -m "feat: read owned shard items everywhere the shards are read" -m "Jira: none (confirmed by developer)"
  ```

---

### Task 7: Detect finished levels and full crystal types; silence the gate announcements

> **Status: done 2026-10-31.** Implemented as listed. Deviations: the test helper `twoMembers()` builds `std::vector<PartyMember> party(2)` (brace-init of `PartyMember` is not a safe aggregate form), and three extra tests were added (mode not selected, a level beaten twice, `noteCrystalGate` for every gate). `[pickups]`, `[tower-crystals]`, `[game][players]` pass unmodified.

Calls `notifyLevelBeaten` from the single `recordLevelBeaten` choke point, `notifyCrystalTypeComplete` at the moment a crystal gate's count is first reached, and suppresses the "gate opened" announcements while realm unlocks are on (FR-023). Detection is event-only: a character who loads with progress already made is not credited.

**Files:**

- Modify: `src/engine/archipelago/ArchipelagoClient.h`, `ArchipelagoClient.cpp` (a test observer)
- Modify: `src/game/players/Party.cpp`, `src/game/screens/PartyPickups.h`, `src/game/screens/PartyPickups.cpp`
- Create: `tests/game/players/PartyArchipelagoTests.cpp`, `tests/game/screens/PartyPickupsArchipelagoTests.cpp`
- Modify: `tests/CMakeLists.txt`

- [ ] **Step 1: Write the failing tests.** Create `tests/game/players/PartyArchipelagoTests.cpp`:

  ```cpp
  #include <cstdint>
  #include <vector>

  #include <catch2/catch_test_macros.hpp>

  #include "engine/archipelago/ArchipelagoClient.h"

  #include "game/players/CharacterSave.h"
  #include "game/players/Party.h"

  namespace {

  using namespace gdl;
  using namespace gdl::game;
  using gdl::archipelago::ArchipelagoClient;

  /** An active client in Archipelago mode that records the locations it detects. */
  struct Detections {
      ArchipelagoClient client;
      std::vector<int64_t> ids;
      Detections() {
          client.markActive();
          client.setArchipelagoModeSelected(true);
          ArchipelagoClient::ingestValidLocationsForTest("[63]");
          ArchipelagoClient::setDetectionObserverForTest([this](int64_t id) { ids.push_back(id); });
      }
      ~Detections() { ArchipelagoClient::setDetectionObserverForTest({}); }
      Detections(const Detections&) = delete;
      Detections& operator=(const Detections&) = delete;
  };

  std::vector<PartyMember> twoMembers() {
      return {PartyMember{0, CharacterSave{}}, PartyMember{1, CharacterSave{}}};
  }

  TEST_CASE("beating a level with someone standing detects its location",
            "[game][players][archipelago]") {
      Detections seen;
      auto party = twoMembers();
      party[0].fallen = true;  // one is enough
      CHECK(recordLevelBeaten(party, 7, 0, 0, 0) == 1);
      CHECK(seen.ids == std::vector<int64_t>{63});
  }

  TEST_CASE("a party of the fallen beats nothing and detects nothing",
            "[game][players][archipelago]") {
      Detections seen;
      auto party = twoMembers();
      party[0].fallen = true;
      party[1].fallen = true;
      CHECK(recordLevelBeaten(party, 7, 0, 0, 0) == 0);
      CHECK(seen.ids.empty());
  }

  TEST_CASE("levels outside the seed or the 51 detect nothing", "[game][players][archipelago]") {
      Detections seen;
      auto party = twoMembers();
      recordLevelBeaten(party, 7, 2, 0, 0);   // the cemetery: not in this seed
      recordLevelBeaten(party, 12, 0, 0, 0);  // a secret level
      recordLevelBeaten(party, 13, 0, 0, 0);  // the tower
      CHECK(seen.ids.empty());
  }

  } // namespace
  ```

  Create `tests/game/screens/PartyPickupsArchipelagoTests.cpp`:

  ```cpp
  #include <array>
  #include <cstdint>
  #include <string_view>
  #include <vector>

  #include <catch2/catch_test_macros.hpp>

  #include "engine/archipelago/ArchipelagoClient.h"
  #include "engine/core/Types.h"

  #include "game/screens/PartyPickups.h"
  #include "game/screens/PlayScene.h"
  #include "game/world/LevelCatalog.h"

  namespace {

  using namespace gdl;
  using namespace gdl::game;
  using gdl::archipelago::ArchipelagoClient;

  struct Detections {
      ArchipelagoClient client;
      std::vector<int64_t> ids;
      Detections() {
          client.markActive();
          client.setArchipelagoModeSelected(true);
          ArchipelagoClient::ingestValidLocationsForTest("[25501, 25502]");
          ArchipelagoClient::setDetectionObserverForTest([this](int64_t id) { ids.push_back(id); });
      }
      ~Detections() { ArchipelagoClient::setDetectionObserverForTest({}); }
      Detections(const Detections&) = delete;
      Detections& operator=(const Detections&) = delete;
  };

  TEST_CASE("a crystal gate's location is detected the first time its count is reached",
            "[game][screens][pickups][archipelago]") {
      Detections seen;
      PartyPickups::noteCrystalGate(2, /*enough=*/false, /*alreadyEnough=*/false);
      CHECK(seen.ids.empty());                                    // not there yet
      PartyPickups::noteCrystalGate(2, true, false);
      CHECK(seen.ids == std::vector<int64_t>{25501});             // reached with this pickup
      PartyPickups::noteCrystalGate(2, true, true);
      CHECK(seen.ids == std::vector<int64_t>{25501});             // already reached before
      PartyPickups::noteCrystalGate(3, true, false);
      CHECK(seen.ids == (std::vector<int64_t>{25501, 25502}));
  }

  TEST_CASE("the first crystal gate and gates outside the seed detect nothing",
            "[game][screens][pickups][archipelago]") {
      Detections seen;
      PartyPickups::noteCrystalGate(1, true, false);  // the town's 15: no location
      PartyPickups::noteCrystalGate(4, true, false);  // not in this seed
      CHECK(seen.ids.empty());
  }

  TEST_CASE("with realm unlocks on the tower does not announce a reached crystal count",
            "[pickups][tower-crystals][archipelago]") {
      ArchipelagoClient client;
      client.markActive();
      client.setArchipelagoModeSelected(true);
      LevelWorld world;
      LevelFixtures fixtures;
      PartyHud hud;
      LevelSoundscape audio;
      const ClassDataSet classes;
      std::array<PlayerRuntime, 1> players;
      std::vector<usize> pages;
      PartyPickups::Services services{.world = world,
                                      .fixtures = fixtures,
                                      .hud = hud,
                                      .audio = audio,
                                      .classes = classes,
                                      .sounds = nullptr,
                                      .help = {},
                                      .openMessage = {},
                                      .challengeCoin = {}};
      services.openMessage = [&](std::string_view, usize page) {
          pages.push_back(page);
          return true;
      };
      constexpr usize kRealm = 2;
      const s32 needed = LevelTriggers::crystalsNeeded(kRealm);
      players[0].actor.save().character = 6;
      players[0].actor.save().progress().crystals[kRealm] = needed;

      SECTION("with the option off the count is announced as before") {
          REQUIRE(PartyPickups::announceTowerUnlock(players, services));
          CHECK(pages == std::vector<usize>{kRealm});
      }
      SECTION("with the option on the realm opens through its item and stays quiet") {
          ArchipelagoClient::ingestSlotOptionForTest(ArchipelagoClient::kRealmUnlockItemsKey,
                                                     "true");
          CHECK_FALSE(PartyPickups::announceTowerUnlock(players, services));
          CHECK(pages.empty());
          CHECK(players[0].actor.save().progress().crystals[kRealm] == needed);
      }
  }

  } // namespace
  ```

  In `tests/CMakeLists.txt` add `game/players/PartyArchipelagoTests.cpp` under `game/players/PartyTests.cpp` and `game/screens/PartyPickupsArchipelagoTests.cpp` under the first `game/screens/PartyPickupsTests.cpp` entry (the one inside `add_executable(tests`; leave the entries in the other targets alone).

- [ ] **Step 2: Run to verify it fails.** Build; expected compile errors for `setDetectionObserverForTest` and `noteCrystalGate`.

- [ ] **Step 3: Add the test observer to the client.** In `ArchipelagoClient.h`, after `ingestItemReceivedForTest` add:

  ```cpp
      /** TEST ONLY: calls observer with the id of each location a notify... call detects; an
       * empty function removes it. Nothing is stored. */
      static void setDetectionObserverForTest(std::function<void(int64_t)> observer);
  ```

  In `ArchipelagoClient.cpp`, in the anonymous namespace after `ArchipelagoClient* g_session = nullptr;` add `std::function<void(int64_t)> g_detectionObserver;  // TEST ONLY, game thread`; add `#include <functional>` if it is not already included; in `detectLocation`, directly after the `log::info("Archipelago: Location detected ...")` line add:

  ```cpp
      if (g_detectionObserver) {
          g_detectionObserver(locationId);
      }
  ```

  and define:

  ```cpp
  void ArchipelagoClient::setDetectionObserverForTest(std::function<void(int64_t)> observer) {
      g_detectionObserver = std::move(observer);
  }
  ```

- [ ] **Step 4: Detect finished levels.** In `src/game/players/Party.cpp` add `#include "engine/archipelago/ArchipelagoClient.h"` and change the end of `recordLevelBeaten` to:

  ```cpp
      if (recorded > 0) {
          archipelago::ArchipelagoClient::notifyLevelBeaten(realm, level);
      }
      return recorded;
  ```

  Update the comment in `Party.h` above `recordLevelBeaten`: add `In Archipelago mode a recorded level is also reported to the client as an event (its "beat level" location).`

- [ ] **Step 5: Detect full crystal types and silence the announcements.** In `src/game/screens/PartyPickups.h`, in the `public:` section directly after the declaration of `announceTowerUnlock`, add:

  ```cpp
      /** A crystal pickup moved realm `realm`'s count: reports the Archipelago location of that
       * crystal type the first time any character's count reaches the gate's threshold. */
      static void noteCrystalGate(s32 realm, bool enough, bool alreadyEnough);
  ```

  In `src/game/screens/PartyPickups.cpp`:

  - Add `#include "engine/archipelago/ArchipelagoClient.h"`.
  - Add the definition (anywhere in the namespace, e.g. before `announceUnlock`):

    ```cpp
    void PartyPickups::noteCrystalGate(s32 realm, bool enough, bool alreadyEnough) {
        if (enough && !alreadyEnough) {
            archipelago::ArchipelagoClient::notifyCrystalTypeComplete(realm);
        }
    }
    ```

  - In `PartyPickups::collect`, directly above the comment `// TowerCheckMessages owns both the scroll and its persisted acknowledgement` add `noteCrystalGate(pickup.realm, enough, alreadyEnough);` (it runs in the tower too; only the announcement below is level-only).
  - In `announceUnlock`, directly after the first `if (realm <= 0 || ...) { return; }` block add:

    ```cpp
        // The realm's unlock item opens its door when the seed turns realm unlocks on, so there is
        // no "gate opened" notice for reaching the crystal count.
        if (archipelago::ArchipelagoClient::progression().realmUnlocks) {
            return;
        }
    ```

  - In `announceTowerUnlock`, change the realm loop head `for (usize realm = 1; realm < 8; ++realm) {` to the two lines:

    ```cpp
        const bool realmDoors = archipelago::ArchipelagoClient::progression().realmUnlocks;
        for (usize realm = 1; realm < 8 && !realmDoors; ++realm) {
    ```

    (the gargoyle loop above it is untouched and keeps working).

- [ ] **Step 6: Build and run.** `cmake --build build/windows-ninja-debug --target tests`; `build/windows-ninja-debug/tests "[archipelago]"`; then the existing suites `build/windows-ninja-debug/tests "[pickups],[tower-crystals]"` and `"[game][players]"`. Expected: new tests pass, existing ones unmodified and passing (those that need game assets skip when assets are absent).

- [ ] **Step 7: Commit (when the developer asks).**

  ```powershell
  git add src/engine/archipelago/ArchipelagoClient.h src/engine/archipelago/ArchipelagoClient.cpp src/game/players/Party.h src/game/players/Party.cpp src/game/screens/PartyPickups.h src/game/screens/PartyPickups.cpp tests/game/players/PartyArchipelagoTests.cpp tests/game/screens/PartyPickupsArchipelagoTests.cpp tests/CMakeLists.txt
  git commit -m "feat: detect beaten levels and full crystal types for Archipelago" -m "Jira: none (confirmed by developer)"
  ```

---

### Task 8: Unlocks take effect immediately in the tower

> **Status: code done 2026-10-31; live check still open.** Implemented exactly as listed, plus three extra `ExitPortals::reopen` tests (unknown destination, nothing let through, snapshot invalidation). `[portals]`, `[triggers]`, `[tower-access]`, `[level-triggers]` and `[archipelago]` pass; `[game][screens]` passes except the known G4 failure and one test that only needs to be run from the repository root. The manual checks in Step 7 have **not** been done (the game was not launched). One residual risk: `PlayScene` has a local rewind path (`PlaySceneRewind.cpp`) that restores `m_sim`; a rewind to a snapshot taken before an unlock would bring back the older `TowerAccess` until the owned-items revision changes again. The snapshot is guarded by `matchesLocalControl`, so it is not restorable after a live change, but this was not exercised.

When an item arrives while the player is in the tower (FR-024): re-evaluate `TowerAccess`, light the portals that now open (figure back, glow back), open the crystal doors that now qualify, and add any received shard as newly earned (FR-022). Implemented as a once-per-frame poll that does work only when `ArchipelagoClient::progression().revision` changed.

**Do not** add a field to `PlayScene::Simulation`: it is native-state digested with `digest.fields<23>(value)`. The revision is a plain `PlayScene` member (next to `m_openGeneration`).

**Files:**

- Modify: `src/game/world/ExitPortals.h`, `src/game/world/ExitPortals.cpp`
- Modify: `src/game/world/LevelWorld.h`, `src/game/world/LevelWorld.cpp`
- Modify: `src/game/screens/PlayScene.h`, `src/game/screens/PlayScene.cpp`, `src/game/screens/PlaySceneRelics.cpp`
- Create: `tests/game/world/ExitPortalsReopenTests.cpp`
- Modify: `tests/CMakeLists.txt`

- [ ] **Step 1: Write the failing test.** Create `tests/game/world/ExitPortalsReopenTests.cpp`:

  ```cpp
  #include <array>
  #include <filesystem>
  #include <string_view>
  #include <vector>

  #include <catch2/catch_test_macros.hpp>

  #include "engine/assets/ItemArchive.h"
  #include "engine/assets/WorldLayout.h"
  #include "engine/core/Types.h"
  #include "engine/io/File.h"

  #include "FakeRenderDevice.h"
  #include "TestSupport.h"
  #include "game/players/Progression.h"
  #include "game/world/ExitPortals.h"
  #include "game/world/TowerAccess.h"

  namespace {

  using namespace gdl;
  using namespace gdl::game;

  /** A town with two levels and an exit to each: "g1" at (10, 0, 10), "g2" at (50, 0, 50). */
  std::filesystem::path twoPortalLevel(std::string_view name) {
      const auto dir = test::scratchDirectory(name);
      std::filesystem::create_directories(dir / "wdata");
      writeTextFile(dir / "wdata/TOWN.json", R"({"realm": 7, "prefix": "levelG", "levels": [
        {"name": "G1", "title": "Fields"}, {"name": "G2", "title": "Town"}]})");
      writeTextFile(dir / "world.json", R"({
    "objects": [{"name": "GROUND", "position": [0, 0, 0], "next": -1, "child": -1}],
    "animations": [], "particles": [], "locators": [],
    "itemInfos": [
      {"type": 9, "subtype": 0, "name": "EXIT_PORTAL", "radius": 3, "height": 2}],
    "itemInstances": [
      {"info": 0, "minPlayers": 1, "position": [10, 0, 10], "rotation": [0, 0, 0],
       "params": [0, 0, 0, 0, 103, 49, 0, 0, 0, 0, 0, 0]},
      {"info": 0, "minPlayers": 1, "position": [50, 0, 50], "rotation": [0, 0, 0],
       "params": [0, 0, 0, 0, 103, 50, 0, 0, 0, 0, 0, 0]}]
  })");
      return dir;
  }

  TEST_CASE("a shut portal opens when the tower now lets its party through",
            "[game][world][portals]") {
      test::FakeRenderDevice device;
      WorldLayout layout;
      LevelCatalog catalog;
      ItemArchive items;  // left unloaded: the portals work unseen
      ExitPortals portals;
      const auto dir = twoPortalLevel("portals-reopen");
      REQUIRE(layout.load(dir));
      REQUIRE(catalog.load(dir));

      std::vector<ClassProgress> party(1);
      const TowerAccess closed{party};
      REQUIRE(portals.bind(device, layout, AssetScope(items), catalog, nullptr, &closed));
      REQUIRE(portals.shutGates() == std::vector<ExitPortals::ShutGate>{{7, 1}});
      CHECK_FALSE(portals.portal(0).shut);
      CHECK(portals.portal(1).shut);

      std::array standing{PortalVisitor{Vec3{50, 0, 50}, 0.75f, 0, true}};
      CHECK_FALSE(portals.flamePosition(standing));  // a shut portal takes nobody

      // Nothing changes while the party still cannot pass.
      CHECK(portals.reopen(device, AssetScope(items), closed).empty());
      CHECK(portals.portal(1).shut);

      party[0].levels.recordBeaten(7, 0);  // the town's first level beaten opens the second
      const TowerAccess open{party};
      const auto opened = portals.reopen(device, AssetScope(items), open);
      CHECK(opened == std::vector<ExitPortals::ShutGate>{{7, 1}});
      CHECK(portals.shutGates().empty());
      CHECK_FALSE(portals.portal(1).shut);
      CHECK(portals.flamePosition(standing));  // and it takes visitors now

      CHECK(portals.reopen(device, AssetScope(items), open).empty());  // only once
  }

  } // namespace
  ```

  In `tests/CMakeLists.txt` add `game/world/ExitPortalsReopenTests.cpp` under `game/world/ExitPortalsTests.cpp` (inside `add_executable(tests`).

- [ ] **Step 2: Run to verify it fails.** Build; expected compile error: `no member named 'reopen' in 'ExitPortals'`.

- [ ] **Step 3: Add `ExitPortals::reopen`.** In `ExitPortals.h`, directly after the declaration of `shutGates()` add:

  ```cpp
      /** Opens every portal that is shut but that `access` now lets through, as bind would have
       * left it (its figure back, its sequences running). Returns the gates opened, whose glows
       * the tower lights. Snapshots of the shut state taken earlier no longer restore. */
      std::vector<ShutGate> reopen(RenderDevice& device, const AssetScope& scope,
                                   const TowerAccess& access);
  ```

  In `ExitPortals.cpp`, directly after `ExitPortals::shutGates()` add:

  ```cpp
  std::vector<ExitPortals::ShutGate> ExitPortals::reopen(RenderDevice& device,
                                                         const AssetScope& scope,
                                                         const TowerAccess& access) {
      std::vector<ShutGate> opened;
      ItemArchive* const art = scope.archiveForTree(kFigure);
      for (Portal& portal : m_portals) {
          if (!portal.shut || !portal.destination.has_value() ||
              !access.portalOpen(portal.destination->realmId, gateOf(portal.tag))) {
              continue;
          }
          portal.shut = false;
          if (m_tree != nullptr && art != nullptr &&
              portal.model.bind(*m_tree, art->models, art->textures, device)) {
              portal.archive = art;
              portal.pose.rest(*m_tree);
          }
          advance(portal, 0);
          portal.ticksLeft = 0;
          opened.push_back(ShutGate{portal.destination->realmId, gateOf(portal.tag)});
      }
      if (!opened.empty()) {
          // A snapshot taken while these were shut would restore `shut` but not the figure.
          m_checkpointBinding = std::make_shared<const u8>(0);
      }
      return opened;
  }
  ```

- [ ] **Step 4: Add the two `LevelWorld` helpers.** In `LevelWorld.h`, directly after the declaration of `shutPortalGlow`, add:

  ```cpp
      /** Lights the glow a shut portal had put out (the reverse of shutPortalGlow); false when
       * the level has no such object. */
      bool restorePortalGlow(s32 world, s32 gate);
      /** Opens the gates the visitors now qualify for, mid-scene (what startTriggers does at the
       * start): the crystal doors of the tower once a realm-unlock item arrives. */
      void openMetTriggers(std::span<const TriggerVisitor> visitors);
  ```

  In `LevelWorld.cpp`, directly after `LevelWorld::shutPortalGlow`, add:

  ```cpp
  bool LevelWorld::restorePortalGlow(s32 world, s32 gate) {
      return setObjectVisible(TowerAccess::glowObjectName(world, gate), true);
  }

  void LevelWorld::openMetTriggers(std::span<const TriggerVisitor> visitors) {
      m_triggers.openMet(visitors, m_worldAnimator, m_scene, &m_collision);
      m_worldAnimator.apply(m_scene);
      syncCollision();
      m_sim.particles.syncNodes(m_scene);
  }
  ```

  (This mirrors `LevelWorld::activateTrigger`, minus `snapPresentation`, which is for the first frame.)

- [ ] **Step 5: Add the poll to `PlayScene`.**

  5a. `PlayScene.h`: next to `u64 m_openGeneration = 0;` (private, outside `Simulation`) add:

  ```cpp
      u32 m_progressionRevision = ~0U; ///< the last owned-items revision seen; ~0 forces the first poll
  ```

  and next to `void revealTowerRoutes();` add:

  ```cpp
      /** Adds the shards the seed's shard items grant to every joined character as newly earned;
       * true if any character gained one. */
      bool grantOwnedShards();
      /** Once a frame: when the owned items or options changed, grants shards and, in the tower,
       * re-evaluates the portals, glows and crystal doors so an unlock takes effect at once. */
      void refreshProgression();
  ```

  5b. `PlaySceneRelics.cpp`: add includes `#include <span>`, `#include <vector>`, `#include "engine/archipelago/ArchipelagoClient.h"`, `#include "game/players/CharacterSave.h"`, `#include "game/players/ProgressionView.h"`. At the very start of `PlayScene::beginTowerRelics()` add `grantOwnedShards();`. Then add:

  ```cpp
  bool PlayScene::grantOwnedShards() {
      bool granted = false;
      for (PlayerRuntime& runtime : m_players) {
          if (!runtime.departed) {
              granted = addOwnedShards(runtime.actor.save().progress().relics) || granted;
          }
      }
      return granted;
  }

  void PlayScene::refreshProgression() {
      const archipelago::ProgressionAccess items = archipelago::ArchipelagoClient::progression();
      if (items.revision == m_progressionRevision) {
          return;
      }
      m_progressionRevision = items.revision;
      grantOwnedShards();  // a shard received now plays its ceremony on the next return
      if (!m_world->isTower() || m_device == nullptr) {
          return;
      }
      std::vector<CharacterSave> saves;
      for (const PlayerRuntime& runtime : m_players) {
          if (!runtime.departed) {
              saves.push_back(runtime.actor.save());
          }
      }
      m_sim.towerAccess = TowerAccess{std::span<const CharacterSave>{saves}};
      const std::vector<ExitPortals::ShutGate> opened =
          m_portals.reopen(*m_device, m_world->itemScope(), m_sim.towerAccess);
      for (const ExitPortals::ShutGate& gate : opened) {
          m_world->restorePortalGlow(gate.world, gate.gate);
      }
      if (!opened.empty()) {
          revealTowerRoutes();
      }
      m_world->openMetTriggers(visitors());
  }
  ```

  5c. `PlayScene.cpp`, in `PlayScene::update`: directly above the line `if (relicCeremonyOn()) {` that is followed by `updateTowerRelics(ticks, seconds);` (the start of the ordinary gameplay frame, about line 1206) add `refreshProgression();`. Do not add it anywhere earlier than the game-over and cutscene early-outs; the poll runs on ordinary frames and ceremony frames, which is enough because a revision change is picked up on the next such frame.

- [ ] **Step 6: Build and run.** `cmake --build build/windows-ninja-debug --target tests`; `build/windows-ninja-debug/tests "[portals]"` (new and existing, all pass); then `build/windows-ninja-debug/tests "[game][screens]"` to confirm `PlaySceneTests` still pass.

- [ ] **Step 7: Manual check (cannot be automated here).** With a seed that has all three options on, in the tower: receive a level-unlock item and confirm the portal's figure and glow appear without leaving; receive a realm-door item and confirm the crystal door opens; receive a shard item and confirm the Temple/Underworld/Battlefield portals open and the window ceremony plays after the next level. If the physical door does not open until the player steps on it, `m_triggers.openMet` did not fire the target; read `LevelTriggers::openMet` (`LevelTriggers.cpp` about line 930) and adjust `LevelWorld::openMetTriggers` (the door may need `activate` like the lifts), then add a test beside `LevelTriggersTests.cpp`.

- [ ] **Step 8: Commit (when the developer asks).**

  ```powershell
  git add src/game/world/ExitPortals.h src/game/world/ExitPortals.cpp src/game/world/LevelWorld.h src/game/world/LevelWorld.cpp src/game/screens/PlayScene.h src/game/screens/PlayScene.cpp src/game/screens/PlaySceneRelics.cpp tests/game/world/ExitPortalsReopenTests.cpp tests/CMakeLists.txt
  git commit -m "feat: apply Archipelago unlocks in the tower as items arrive" -m "Jira: none (confirmed by developer)"
  ```

---

### Task 9: Documentation

Brings the earlier chest-swap documents in line (Test and Secret levels are gone from the location list; two new location kinds exist) and records the plan's progress.

**Files:**

- Modify: `Doc/10-29-2026_archipelago-chest-item-swap/Spec.md` (and `intent.md` / the old plan only if the search below finds a now-wrong statement)

- [ ] **Step 1: Find statements that are now wrong.**

  ```powershell
  Select-String -Path "Doc\10-29-2026_archipelago-chest-item-swap\*.md" -Pattern "TEST|Test realm|test level|31001|31501|CHEST_ONLY|types? 1|locations\.json|every location"
  Select-String -Path "docs\**\*.md","README.md","assets\README.md" -Pattern "Archipelago" -ErrorAction SilentlyContinue
  ```

  For every hit that says Test levels are locations, or that a location is only ever a chest, barrel, runestone or legend item, correct the sentence.

- [ ] **Step 2: Add the update note.** Directly under the title line of `Doc/10-29-2026_archipelago-chest-item-swap/Spec.md` add:

  ```markdown
  > **Update 2026-10-31:** Test, Secret and Tower levels no longer have Archipelago locations. Two location kinds were added: beat level (type 5) and crystal type complete (type 6), plus 69 progression items (IDs 1084 to 1152). See `Doc/10-31-2026_archipelago-progression-items-locations/Spec.md`.
  ```

- [ ] **Step 3: Mark this plan's steps done as each task lands** (change `- [ ]` to `- [x]`), and note any deviation in a line under the task heading.

- [ ] **Step 4: Commit (when the developer asks).**

  ```powershell
  git add Doc/10-29-2026_archipelago-chest-item-swap/Spec.md Doc/10-31-2026_archipelago-progression-items-locations/
  git commit -m "docs: record Archipelago progression items and new location kinds" -m "Jira: none (confirmed by developer)"
  ```

---

### Task 10: Full verification and QA review

**Files:** none changed here unless a check fails.

- [ ] **Step 1: Build every target.** `cmake --build build/windows-ninja-debug`. Several test executables compile game sources into their own source lists (`netplayplaytests`, `simulationtests`, `gameplayregressions`, `playerformtests`); a missing link to the new engine files shows up here, not in the `tests` target alone. If one fails with an undefined `ArchipelagoClient::progression` or `ProgressionAccess::levelOwned`, add the engine library to that target the same way its sibling targets link `engine`.

- [ ] **Step 2: Run everything.** `ctest --preset windows-ninja-debug` and `python -m unittest discover -s tests/scripts -v`. Expected: all pass. Compare against a run from before Task 2 if anything unrelated fails (tests that need unpacked game assets skip when the assets are absent).

- [ ] **Step 3: Confirm no existing test was touched.** `git diff origin/HEAD...HEAD --stat -- tests/` must list only new files plus `tests/CMakeLists.txt`. Any modified existing test file means the work broke the contract; stop and ask the developer for "I UNDERSTAND — this is a breaking change." before proceeding.

- [ ] **Step 4: Lint and format.** `python scripts/lint.py --changed origin/HEAD` (fix every finding, never add a `NOLINT` without a one-line reason), then for the changed C++ files `clang-format --dry-run --Werror <files>`; if it reports changes, run `clang-format -i <files>` and rebuild. The two generated `.inc` files are wrapped in `// clang-format off`; do not hand-format them.

- [ ] **Step 5: Check the spec's acceptance criteria.** Walk the table below. Everything marked "unit" runs in Steps 1 and 2; everything marked "manual" needs a seed from the Archipelago world (the world's `slot_data` must contain `valid_locations`, `level_unlock_items`, `realm_unlock_items`, `shard_item_randomization`).

  | AC | What proves it |
  |-|-|
  | AC-01 off = vanilla | unit: every existing tower, trigger, relic, pickup and party test unmodified, plus the "option off" cases in Tasks 4 to 6 |
  | AC-02 realm doors | unit: Task 4 realm tests (Sumner, finished count, start markers) and Task 5 |
  | AC-03 level portals, first portals, H4 | unit: Task 4 level and Battlefield tests |
  | AC-04 shards | unit: Task 4 shard test, Task 6 view tests; manual: HUD, inventory panel, window |
  | AC-05 each option alone | unit: every Task 4 to 6 test enables exactly one option |
  | AC-06 option values | unit: Task 3 toggle tests; mode-off test |
  | AC-07 reset on connect/shutdown | unit: Task 3 clear and shutdown tests |
  | AC-08 items | unit: Task 2 and 3 item tests, Task 1 JSON tests |
  | AC-09 beat-level locations | unit: Task 1 JSON tests, Task 3 id lookup |
  | AC-10 crystal locations | unit: Task 1 JSON tests, Task 3 id lookup |
  | AC-11 no Test or Secret rows | unit: Task 1 JSON test, Task 3 id lookup |
  | AC-12 no id changed | unit: Task 1 legacy pins; the diff check in Task 1 Step 5 |
  | AC-13 event-only detection | unit: Task 7 tests (observer); the "already reached" case |
  | AC-14 nothing stored or sent | review: `git grep -n "sendLocationCheck" src/` shows no new caller; detection stores nothing |
  | AC-15 shard ceremony | unit: Task 6 `addOwnedShards`; manual: receive a shard mid-level, return to the tower, see the window ceremony |
  | AC-16 no gate announcement | unit: Task 7 announcement test |
  | AC-17 live unlocks | unit: Task 8 `reopen` test; manual: Task 8 Step 7 |
  | AC-18 realm and runestone rules remain | unit: Task 4 Temple/Battlefield test |
  | AC-19 same items for every character | unit: items are slot-wide (`progression()` has no per-character input); manual: two characters, earn a shard on one |
  | AC-20 normal gating before connect | unit: "with no active client" and the option-off tests; manual: start in Archipelago mode offline |

- [ ] **Step 6: QA review.** Run the `qa-review` skill. Give the reviewer the spec's acceptance criteria (there is no Jira story), the diff (`git diff origin/HEAD...HEAD`) and the new test files. Resolve or explicitly accept in writing every `critical` and `high` finding.

- [ ] **Step 7: Open the PR (only when the developer asks).** `gh pr create --fill`, with a body that has a summary, what was tested (the table above), the QA Review section (findings found, resolved, accepted risks), and the note that no existing test changed. Never push to the default branch.

---

> **Paths moved after implementation:** the generators now live in `tools/archipelago/` (`gen_archipelago_locations.py`, `gen_archipelago_items.py`; run them as `python tools/archipelago/<name>.py`), and the exported lists in `assets/archipelago/` (`archipelago_items.json`, `archipelago_locations.json`). The listings in this plan show the original `scripts/` and `Doc/10-29-2026_archipelago-chest-item-swap/` paths.

> **Follow-up 2026-11-02:** gargoyle keys were added as location type 7 (23 rows, after each level's beat-level id). The location list now has 3017 entries. The Python tests also check that the exported chest items match `ITEM_NAME_TO_MAPPING` and that the level unlock items match `ArchipelagoLevels.inc`.

## Execution log (2026-10-31, subagent-driven)

Tasks 1 to 9 were implemented by fresh subagents, each followed by a spec-compliance review and a code-quality review with fixes. Nothing was committed (the developer has not asked for commits).

**Task 10 results**

- Build: the `tests` target builds. The game executable, `gameplayregressions` and `playerformtests` could not be built: ninja (the copy bundled with Visual Studio 18) stops with `Assertion failed: edge && !edge->outputs_ready(), build.cc line 435` in the dyndep step before compiling anything. This is a tooling problem, not a compile error. Build these targets in CI or with a different ninja before release. The netplay targets are off in this configuration (`GDL_ENABLE_NETPLAY=OFF`).
- Tests: every new test passes, and every existing test for the changed areas passes unmodified. Seven existing tests fail and were shown to fail identically with this feature's runtime files reverted to HEAD, so they are pre-existing: the G4 exit scenario (`PlaySceneG4Tests.cpp:100`), "courtyard grunts approach the entrance player", three `textureUpdates` tests in `TitleSceneTests`/`PauseMenuTests`, the G2 whole-native-scenes rewind stack overflow, and `gpu.integration`. Do not change them as part of this work.
- Lint and format: clang-format and clang-tidy live in `C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\Llvm\x64\bin` (not on PATH). The new files are clean; only this feature's own lines were formatted in existing files.
- Independent QA review (`qa-review` skill): 0 critical, 2 high, 4 medium, 4 low. Fixed: no automated test for the live tower wiring (7 `PlayScene` tests added), shard consumers tested only at the helper level (12 tests added), the in-level "gate opened" suppression untested (3 tests added), and a misleading "need N crystals" refusal on a shut realm door (suppressed when realm unlocks are on, with 5 tests).
- **Left for a decision** (see the summary given to the developer): gates only ever open, so a tower built before slot data arrives (or in a reconnect gap) can leave vanilla-open gates open; owned shards are written into character saves.
- **Manual checks still open** (the game was never launched): receive each item family in a live tower; reconnect while standing in the tower; shard received in a level then return to the tower for the ceremony; no "gate opened" scroll with realm unlocks on; the door feedback when `openMetTriggers` snaps a door open.
- Follow-up: the title screen now holds in Archipelago mode until the connection is authenticated (ArchipelagoClient::connectState); this closes the gates-only-open race at startup. A reconnect while playing can still briefly see the reset state.

---

## What was verified while writing this plan

On 2026-10-31 the plan's code was checked in a scratch directory (nothing in the repository was changed). The edit instructions were applied mechanically from this document's text to copies of the real files, so wrong anchors would have failed.

- **Task 1:** the generator ran against `assets/unpacked`, printed `wrote 2994 locations and 51 levels`, changed no existing ID (0 of 2936 differ), and the 7 Python tests passed against its output. The crystal totals were re-derived with the game's own rule and match the spec (Town 125, Mountain 96, Castle 114, Sky 140, Forest 150, Desert 140, Ice 191).
- **Tasks 2 and 3:** compiled with the build's flags at `/W4` with no warnings, linked against the real APCpp libraries, and run together with the repo's existing `ArchipelagoClientTests.cpp` (unmodified): 79 test cases, 2211 assertions, all passed.
- **Tasks 4 to 8:** every touched file compiled (`TowerAccess`, `LevelTriggers`, `ProgressionView`, `Party`, `PartyPickups`, `ExitPortals`, `LevelWorld`, `PartyHud`, `InventoryPanel`, `SumnerHints`, `RuneMeter`, `PlayScene`, `PlaySceneRelics`, `BossSequence`). The new tests linked with the existing `TowerAccessTests`, `ExitPortalsTests`, `PartyTests`, `RelicsTests` and `ArchipelagoClientTests` against the unchanged `game.lib`: 128 test cases (126 passed, 2 skipped for missing assets), 3019 assertions, no failures.

**Not verified** (do these during implementation): the CMake registration edits, a full build of every target (Task 10 Step 1), clang-tidy and clang-format, the `PlayScene` poll running in a live tower (`PlayScene` was compiled but not run), the unchanged-behaviour of tests that need game assets (`PartyPickupsTests`, `PlaySceneTests`, `TowerRelicsTests`), and every "manual" row in the Task 10 table. The two warnings seen while compiling (`CharacterSave` declared as both `class` and `struct`, and a shadowed `level` in `PlayScene.cpp`) are in existing code, not in this plan's changes.

---

## Known risks to watch while implementing

1. **`LevelTriggers::openMet` mid-scene (Task 8).** It is written for scene start ("ordinary pads react to contact on the first update too"). Calling it again could fire a pad a visitor is standing on. The manual check in Task 8 Step 7 covers this; the fallback is to open only crystal-door targets.
2. **Thread safety.** `onItemReceived`, `onItemClear` and the slot handlers run on the APCpp thread; `progression()` and the `notify...` calls run on the game thread. `ProgressionState` holds a mutex for every read and write; `m_archipelagoModeSelected` is read only on the game thread, as before.
3. **Netplay and checkpoints.** `PlayScene::Simulation` and `TowerAccess` are natively digested. This plan adds no field to either. `m_sim.towerAccess` is reassigned mid-scene only when the owned items change in Archipelago mode.
4. **Shard saves.** `addOwnedShards` writes owned shards into the characters' saves (additive; the earned bits that were there stay, but readers ignore them while the option is on). Archipelago characters are expected to be Archipelago-only.
5. **Gate 1 intro crystals.** `LevelWorld::startTriggers` retires the tower's introductory crystals when gate 1 is met. With realm unlocks on, that now happens when the Town Realm Unlock is owned, not when 15 crystals are held.
6. **Dependencies.** None added, so no `npm audit` equivalent applies.

---

## Self-review (spec coverage, placeholders, consistency)

**Spec coverage**

| Spec requirement | Task |
|-|-|
| FR-001 to FR-004 (69 items, IDs, progression, apple) | 2, 3 |
| FR-005 (owned items tracked, reset) | 2, 3 |
| FR-006 to FR-010 (options) | 2, 3 |
| FR-011 (realm doors, markers, crystal doors) | 4, 5 |
| FR-012, FR-014 (level portals, remaining realm/rune/key rules) | 4 |
| FR-013 (shard readers) | 4, 6 |
| FR-015 to FR-019 (locations, Test and Secret removed, validity) | 1, 3 |
| FR-020, FR-021, FR-026 (detection, event-only, nothing stored) | 3, 7 |
| FR-022 (received shard plays the ceremony) | 6, 8 |
| FR-023 (announcement suppressed) | 7 |
| FR-024 (immediate effect in the tower) | 8 |
| FR-025 (same items for everyone) | 3 (slot-wide state), 6 |

**Placeholder scan:** no step says TBD, "add error handling", or "similar to Task N"; every code step shows the code. The one conditional instruction is the manual check at Task 8 Step 7, which names the file, function and fix to apply if it fails.

**Type and name consistency:** `ProgressionAccess` (fields `levelUnlocks`, `realmUnlocks`, `shards`, `realmMask`, `shardMask`, `levelMask`, `revision`; methods `levelOwned`, `realmOwned`) is defined in Task 2 and used identically in Tasks 3 to 8. `ArchipelagoClient::progression()`, `notifyLevelBeaten`, `notifyCrystalTypeComplete`, `findLocationById`, `getProgressionItemMappings`, `ingestSlotOptionForTest`, `ingestItemReceivedForTest` (Task 3) and `setDetectionObserverForTest` (Task 7) are used with those exact names and signatures. The free function `addOwnedShards(Relics&)` (Task 6) is distinct from the `PlayScene::grantOwnedShards()` member (Task 8) so the member does not hide it. `ExitPortals::reopen`, `LevelWorld::restorePortalGlow` and `LevelWorld::openMetTriggers` are defined in Task 8 before use. `PartyPickups::noteCrystalGate` is declared and defined in Task 7.

**One decision for the developer before Task 1:** which branch or worktree to build on (see Process notes).

> **Follow-up 2026-11-03:** mirror shard locations were added as location type 8 (10 rows, ids 25508 to 25517, one per tower order, named `<Realm> - Mirror Shard` and tied to the realm's boss level). The location list now has 3027 entries. See `Doc/11-3-2026_mirror-shard-randomizer-locations/`.
