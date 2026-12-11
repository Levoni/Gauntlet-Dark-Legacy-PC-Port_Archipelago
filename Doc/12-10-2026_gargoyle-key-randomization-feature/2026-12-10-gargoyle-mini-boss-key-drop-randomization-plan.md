# Gargoyle Mini-Boss Key Drop Randomization Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use subagent-driven-development (recommended) to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** When `gargoyle_key_randomization` is on, each Gargoyle mini-boss that leaves a Gargoyle key becomes an Archipelago location. It drops the item the seed placed there, the check is sent when that drop is picked up, and Death or a Time Bomb are handled as the spec says.

**Architecture:** The generator adds one location per placed `GAR` enemy (new location type 9, ids after the floor keys). The client gates and scouts type 9 with the existing Gargoyle key toggle. At level load, `LevelWorld` places a hidden pickup of the assigned item at each active gargoyle's spot, tagged with the gargoyle's layout instance. The existing "great one carries the pickup it stands on" code (`OpponentPlacements::load` calls `claim`) makes the gargoyle carry it and release it on death. The existing taken-pickup report then resolves the pickup's layout instance to the new location. Death has no pickup, so `dropCarried` spawns the Death enemy and reports the check at once.

**Tech Stack:** C++ (CMake, Ninja, MSVC), Catch2, Python generator and `unittest`. Spec: `Spec.md` in this folder. Intent: `intent.md`.

---

## Before you start

Read `Doc/verification-reference.md`. Key points, already applied in the commands below:

- Run every command from the repo root `c:\Users\levon\Documents\Repos\Gauntlet-Dark-Legacy-PC-Port`.
- Build only through `python scripts/devenv.py -- ...`. The test binary is `build\windows-ninja-debug\bin\tests.exe`.
- Ignore the `execute_pwsh` wrapper's "Exit Code". End each command with `"exit=$LASTEXITCODE"` and read that plus the Catch2 summary.
- Run one test tag per command.
- Existing tests are the API contract. This plan only adds tests and never edits an existing test case. Do not edit, skip, or weaken one.
- The Python test `test_gargoyle_keys_follow_their_levels_beat_level` in `tests/scripts/test_gen_archipelago_locations.py` already fails before this work (`KeyError: 'gargoyle'`). Leave it alone and note it in the PR description.
- Commit on branch `feat/archipelago`. Stage files by name, never `git add .`. Every commit body carries `Plane: GAUNTLETDA-2` (the user chose the Plane ticket over a Jira key).
- Squash to one conventional commit before the PR (see Task 7).

### Build command (reuse in every C++ task)

```powershell
$o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
$o | Select-String -Pattern "error|FAILED|LNK" | Select-Object -First 30
$o | Select-Object -Last 2
"exit=$LASTEXITCODE"
```

Green: last lines include `Linking CXX executable bin\tests.exe` and `exit=0`. A compile error before the implementation exists (`exit=2`) is the expected red state.

### Test command (reuse with a different tag)

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "TAG" 2>&1
"exit=$LASTEXITCODE"
$o | Select-String "FAILED|passed|failed" | Select-Object -Last 10
```

### Python test command

```powershell
python -m unittest tests/scripts/test_gen_gargoyle_bosses.py 2>&1 | Select-Object -Last 15
"exit=$LASTEXITCODE"
```

## Facts the tasks rely on

- `ArchipelagoLocations.inc` row layout: `{"name", {"name", archipelagoId, instanceId, "LEVELxx", minPlayers, "REALMFILE", type}}`.
- Level ids: level `k` starts at `k * 500 + 1`. In a level the order is chests, barrels, runestone, legend, beat level, floor gargoyle keys, then (new) gargoyle mini-bosses. A mini-boss id is `beatId + floorKeyCount + n`.
- 37 placed `GAR` enemies exist in the randomizable levels. All have `minPlayers` 1. None stands within two units of a pickup, so none carries a placed pickup.
- Reference rows used by the tests:

| Location | Id | Level | Instance | Realm file |
|-|-|-|-|-|
| Town - Town - Gargoyle 1 | 601 | LEVELG2 | 74 | TOWN |
| Mountain - Valley - Gargoyle 1 | 2522 | LEVELB1 | 24 | MOUNT |
| Castle - Courtyard - Gargoyle 1 | 5575 | LEVELA1 | 134 | CASTLE |
| Sky - Docks - Gargoyle 2 | 9093 | LEVELK3 | 157 | SKY |
| Ice - Mine - Gargoyle 2 | 17099 | LEVELI3 | 128 | ICE |

- `ItemInfo::kPlacedEnemy` is 4. `kGargoyleEnemyKind` is 32 and the level data names it `GAR`.
- A great one's `claim(position, 2, 3)` takes the nearest untaken pickup within 2 along the ground and under 3 up or down whose `minPlayers` is at most 1. The claimed pickup is hidden and its index is kept in `m_sim.carried[critterId]`. On death `dropCarried` throws it as a bag.
- `reportTakenLocation` (in `PartyPickups.cpp`) passes `placedItems().item(i).instance` to `checkTakenPickupLocation`. A pickup whose `instance` is a gargoyle's layout index therefore resolves to that gargoyle's location with no other plumbing.

## Spec requirement to task map

| Spec | Task |
|-|-|
| FR-001, FR-002, FR-003, FR-014 (locations, names, ids, party size) | 1 |
| FR-004, FR-005, FR-012 (gate, setting, scouting) | 2 |
| FR-006, FR-007 (assigned item, Time Bomb to poison apple) | 4, 5 |
| FR-008, FR-010 (Death, check at spawn) | 5 |
| FR-009 (check on pickup) | 3, 5 |
| FR-011, FR-013 (vanilla when inactive, no other kind changes) | 2, 4, 5 |
| Acceptance criteria, docs | 6, 7 |

## File structure

| File | Change |
|-|-|
| `tools/archipelago/gen_archipelago_locations.py` | Add type 9 and `gargoyle_bosses` |
| `src/engine/archipelago/ArchipelagoLocations.inc` | Regenerated (new rows) |
| `assets/archipelago/archipelago_locations.json` | Regenerated (new entries) |
| `tests/scripts/test_gen_gargoyle_bosses.py` | New: generator and export tests |
| `src/engine/archipelago/ArchipelagoClient.h` / `.cpp` | Type constant, gate, scout, override pass |
| `tests/engine/archipelago/ArchipelagoGargoyleBossTests.cpp` | New: client tests |
| `tests/CMakeLists.txt` | Register the new test file |
| `src/game/level/ArchipelagoLocationChecks.cpp` | Type 9 follows the Gargoyle key toggle |
| `tests/game/level/ArchipelagoTakenPickupTests.cpp` | Add check-report tests |
| `src/game/level/PlacedItems.h` / `.cpp` | `placeForInstance` |
| `src/game/level/LevelWorld.h` / `.cpp` | Place hidden boss pickups; `gargoyleBossReleasesDeath` |
| `tests/game/level/ArchipelagoLevelWorldTests.cpp` | Add real-level A1 tests |
| `src/game/enemies/LevelOpponents.h` / `.cpp` / `LevelOpponentsDeath.cpp` | Death release for a boss drop |
| `tests/game/enemies/LevelOpponentsTests.cpp` | Add real-level kill tests |
| `Doc/...` | Docs (Task 6) |

No simulation state, `Bag`, `PlacedEnemies::Placement`, or native digest structure changes. That is deliberate: those are mirrored by rollback test-support code.

---

### Task 1: Generator emits the mini-boss locations

**Files:**
- Modify: `tools/archipelago/gen_archipelago_locations.py`
- Regenerate: `src/engine/archipelago/ArchipelagoLocations.inc`, `assets/archipelago/archipelago_locations.json`
- Test: `tests/scripts/test_gen_gargoyle_bosses.py` (new)

- [ ] **Step 1: Write the failing tests**

Create `tests/scripts/test_gen_gargoyle_bosses.py`:

```python
"""Gargoyle mini-boss locations: one per placed gargoyle that leaves its own key."""
import json
import pathlib
import re
import sys
import unittest

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[2] / "tools" / "archipelago"))
import gen_archipelago_locations as gen  # noqa: E402

EXPORTS = pathlib.Path(__file__).resolve().parents[2] / "assets" / "archipelago"
SRC = pathlib.Path(__file__).resolve().parents[2] / "src" / "engine" / "archipelago"
LOCATIONS = json.loads((EXPORTS / "archipelago_locations.json").read_text(encoding="utf-8"))["locations"]
LOCATIONS_INC = (SRC / "ArchipelagoLocations.inc").read_text(encoding="utf-8")
BOSS = 9
FLOOR_KEY = 7
BEAT = 5


def of_type(kind):
    return [entry for entry in LOCATIONS if entry["type"] == kind]


def world(instances):
    infos = [{"type": 4, "subtype": 0, "name": "GAR"},
             {"type": 4, "subtype": 0, "name": "GRU"},
             {"type": 1, "subtype": 3, "name": "APPLE", "value": 25}]
    return {"itemInfos": infos, "itemInstances": instances}


def at(info, x, y, z, **extra):
    return {"info": info, "position": [x, y, z], **extra}


class GargoyleBossGeneratorTests(unittest.TestCase):
    def test_the_type_is_nine(self):
        self.assertEqual(gen.TYPE_GARGOYLE_BOSS, 9)

    def test_only_placed_gargoyles_count_and_names_are_case_blind(self):
        found = gen.gargoyle_bosses(world([at(0, 0, 0, 0), at(1, 10, 0, 0),
                                           at(0, 50, 0, 0, minPlayers=2)]))
        self.assertEqual(found, [(0, 0), (2, 2)])
        lower = world([at(0, 0, 0, 0)])
        lower["itemInfos"][0]["name"] = "gar"
        self.assertEqual(gen.gargoyle_bosses(lower), [(0, 0)])

    def test_a_gargoyle_standing_on_a_pickup_carries_it_and_leaves_no_key(self):
        near = world([at(0, 0, 0, 0), at(2, 1, 0, 1)])
        self.assertEqual(gen.gargoyle_bosses(near), [])

    def test_a_pickup_too_high_or_for_a_larger_party_is_not_carried(self):
        high = world([at(0, 0, 0, 0), at(2, 1, 5, 1)])
        self.assertEqual(gen.gargoyle_bosses(high), [(0, 0)])
        big = world([at(0, 0, 0, 0), at(2, 1, 0, 1, minPlayers=2)])
        self.assertEqual(gen.gargoyle_bosses(big), [(0, 0)])


class GargoyleBossLocationTests(unittest.TestCase):
    def test_there_are_thirty_seven_and_they_are_named_by_number(self):
        bosses = of_type(BOSS)
        self.assertEqual(len(bosses), 37)
        for entry in bosses:
            self.assertRegex(entry["name"], r"^[A-Za-z]+ - .+ - Gargoyle [1-9]$")
            self.assertEqual(entry["minPlayers"], 1)

    def test_reference_rows(self):
        by_name = {entry["name"]: entry["id"] for entry in of_type(BOSS)}
        self.assertEqual(by_name["Town - Town - Gargoyle 1"], 601)
        self.assertEqual(by_name["Mountain - Valley - Gargoyle 1"], 2522)
        self.assertEqual(by_name["Castle - Courtyard - Gargoyle 1"], 5575)
        self.assertEqual(by_name["Sky - Docks - Gargoyle 2"], 9093)
        self.assertEqual(by_name["Ice - Mine - Gargoyle 2"], 17099)

    def test_ids_follow_the_floor_keys_of_their_level(self):
        beats = {(e["realm"], e["level"]): e["id"] for e in of_type(BEAT)}
        floor_keys = {}
        for entry in of_type(FLOOR_KEY):
            floor_keys[(entry["realm"], entry["level"])] = \
                floor_keys.get((entry["realm"], entry["level"]), 0) + 1
        for entry in of_type(BOSS):
            level = (entry["realm"], entry["level"])
            number = int(entry["name"].rsplit(" ", 1)[1])
            self.assertEqual(entry["id"], beats[level] + floor_keys.get(level, 0) + number,
                             entry["name"])

    def test_no_id_or_name_is_reused(self):
        self.assertEqual(len({e["id"] for e in LOCATIONS}), len(LOCATIONS))
        self.assertEqual(len({e["name"] for e in LOCATIONS}), len(LOCATIONS))

    def test_the_table_rows_carry_the_layout_instance(self):
        rows = {
            '{"Town - Town - Gargoyle 1", {"Town - Town - Gargoyle 1", 601, 74, "LEVELG2", 1, "TOWN", 9}},',
            '{"Castle - Courtyard - Gargoyle 1", {"Castle - Courtyard - Gargoyle 1", 5575, 134, "LEVELA1", 1, "CASTLE", 9}},',
            '{"Ice - Mine - Gargoyle 2", {"Ice - Mine - Gargoyle 2", 17099, 128, "LEVELI3", 1, "ICE", 9}},',
        }
        for row in rows:
            self.assertIn(row, LOCATIONS_INC)
        self.assertEqual(len(re.findall(r", 9\}\},", LOCATIONS_INC)), 37)
        self.assertIn("9 = gargoyle mini-boss", LOCATIONS_INC.splitlines()[1])


if __name__ == "__main__":
    unittest.main()
```

- [ ] **Step 2: Run to verify it fails**

Run the Python test command. Expected: errors such as `AttributeError: module 'gen_archipelago_locations' has no attribute 'TYPE_GARGOYLE_BOSS'`, `exit=1`.

- [ ] **Step 3: Implement in the generator**

In `tools/archipelago/gen_archipelago_locations.py`:

3a. Add `import math` below `import json`.

3b. Below `TYPE_SHARD = 8` add:

```python
TYPE_GARGOYLE_BOSS = 9
PLACED_ENEMY_TYPE = 4
GARGOYLE_ENEMY_NAME = "GAR"
# OpponentPlacements: a great one carries the nearest untaken pickup within two along the ground
# and under three up or down (kCarryReach, kCarryRise) whose minPlayers is at most one.
CARRY_REACH = 2.0
CARRY_RISE = 3.0
```

3c. Below the `gargoyle_keys` function add:

```python
def gargoyle_bosses(world: dict) -> list[tuple[int, int]]:
    """(instance index, minPlayers) of every placed gargoyle that carries no pickup.

    Such a gargoyle leaves the key of its own form when it dies, so it is a location. A gargoyle
    standing on a pickup carries that pickup instead (OpponentPlacements::load) and is not one.
    """
    infos = world["itemInfos"]
    instances = world["itemInstances"]

    def record(instance: dict) -> dict | None:
        info = instance.get("info", -1)
        return infos[info] if 0 <= info < len(infos) else None

    pickups = [instance for instance in instances
               if (record(instance) or {}).get("type") == POWERUP_TYPE
               and int(instance.get("minPlayers", 0)) <= 1]
    found = []
    for index, instance in enumerate(instances):
        info = record(instance)
        if (info is None or info["type"] != PLACED_ENEMY_TYPE
                or info["name"].upper() != GARGOYLE_ENEMY_NAME):
            continue
        x, y, z = instance["position"]
        carries = any(math.hypot(p["position"][0] - x, p["position"][2] - z) < CARRY_REACH
                      and abs(p["position"][1] - y) < CARRY_RISE for p in pickups)
        if not carries:
            found.append((index, int(instance.get("minPlayers", 0))))
    return found
```

3d. In `main()` replace

```python
        keys = gargoyle_keys(world)
        used = total + 1 + len(keys)  # + 1: the beat level
```

with

```python
        keys = gargoyle_keys(world)
        bosses = gargoyle_bosses(world)
        used = total + 1 + len(keys) + len(bosses)  # + 1: the beat level
```

3e. In the `rows.append(f"    // {level} ...` comment, change `f"{len(keys)} gargoyle key(s), ids from {start}")` to `f"{len(keys)} gargoyle key(s), {len(bosses)} gargoyle boss(es), ids from {start}")`.

3f. After the `for number, (instance, min_players, _statue) in enumerate(keys, start=1):` loop add:

```python
        for number, (instance, min_players) in enumerate(bosses, start=1):
            add_location(rows, entries, names,
                         name=f"{REALM_NAMES[realm]} - {title} - Gargoyle {number}",
                         location_id=beat_id + len(keys) + number, instance=instance,
                         level_code=f"LEVEL{level}", min_players=min_players, realm=realm,
                         title=title, kind=TYPE_GARGOYLE_BOSS)
```

3g. In the `.inc` header string change `"6 = crystal type, 7 = gargoyle key, 8 = mirror shard.\n"` to `"6 = crystal type, 7 = gargoyle key, 8 = mirror shard, 9 = gargoyle mini-boss.\n"`.

3h. In the module docstring: add `Gargoyle {n}` to the name list (`<Chest n|Barrel n|Runestone|Legend|Beat Level|Gargoyle Key n|Gargoyle n>`), add "then the gargoyle mini-bosses" after "then the gargoyle keys" in the id order sentence, and `9 gargoyle mini-boss (a placed gargoyle that carries no pickup)` to the `type` list.

- [ ] **Step 4: Regenerate and check the diff**

```powershell
python tools/archipelago/gen_archipelago_locations.py
"exit=$LASTEXITCODE"
git diff --stat
```

Expected: `wrote 3064 locations and 51 levels` (3027 + 37) and `exit=0`. The diff stat lists only `ArchipelagoLocations.inc`, `archipelago_locations.json` and the generator. If `archipelago_items.json` or `ArchipelagoLevels.inc` appear, stop: the generator changed an id it must not.

- [ ] **Step 5: Run the tests**

Python test command for `test_gen_gargoyle_bosses.py`: expect `OK`. Then run the old file:

```powershell
python -m unittest tests/scripts/test_gen_archipelago_locations.py 2>&1 | Select-Object -Last 6
```

Expected: exactly one failure, `test_gargoyle_keys_follow_their_levels_beat_level` (`KeyError: 'gargoyle'`), the same as before this work. Anything else is a regression.

- [ ] **Step 6: Commit**

```powershell
git add tools/archipelago/gen_archipelago_locations.py src/engine/archipelago/ArchipelagoLocations.inc assets/archipelago/archipelago_locations.json tests/scripts/test_gen_gargoyle_bosses.py
git commit -m "feat: add gargoyle mini-boss locations to the generated table" -m "Plane: GAUNTLETDA-2"
```

---

### Task 2: Client gates, scouts and applies type 9

**Files:**
- Modify: `src/engine/archipelago/ArchipelagoClient.h`
- Modify: `src/engine/archipelago/ArchipelagoClient.cpp`
- Modify: `tests/CMakeLists.txt` (one line)
- Test: `tests/engine/archipelago/ArchipelagoGargoyleBossTests.cpp` (new)

- [ ] **Step 1: Write the failing tests**

Create `tests/engine/archipelago/ArchipelagoGargoyleBossTests.cpp`:

```cpp
#include <cstdint>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>
#include <catch2/catch_test_macros.hpp>
#include "engine/archipelago/ArchipelagoClient.h"

using gdl::archipelago::ArchipelagoClient;
using gdl::archipelago::ItemMapping;
namespace ap = gdl::archipelago;

namespace {
constexpr int64_t kBoss = 601; // "Town - Town - Gargoyle 1": LEVELG2, layout instance 74
constexpr int64_t kBossInstance = 74;
constexpr int kOtherPlayer = 2;

/** A client in Archipelago mode with a known own slot, the Gargoyle key toggle as asked and
 * the listed locations valid. */
struct BossSession {
    ArchipelagoClient client;
    explicit BossSession(bool toggle = true, const std::string& valid = "[601]") {
        ArchipelagoClient::resetSessionForTest();
        client.markActive();
        client.setArchipelagoModeSelected(true);
        client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
        if (toggle) {
            ArchipelagoClient::ingestSlotOptionForTest(
                ArchipelagoClient::kGargoyleKeyRandomizationKey, "true");
        }
        ArchipelagoClient::ingestValidLocationsForTest(valid);
    }
    ~BossSession() { ArchipelagoClient::resetSessionForTest(); }
    BossSession(const BossSession&) = delete;
    BossSession& operator=(const BossSession&) = delete;

    /** What applyGargoyleBossOverrides hands its callback for LEVELG2. */
    std::vector<std::pair<int64_t, std::string>> applied() {
        std::vector<std::pair<int64_t, std::string>> out;
        client.applyGargoyleBossOverrides("LEVELG2", [&](int64_t instance, const ItemMapping& item) {
            out.emplace_back(instance, item.name);
            return true;
        });
        return out;
    }
};
} // namespace

TEST_CASE("gargoyle mini-boss locations follow the floor keys and carry their layout instance",
          "[archipelago][gargoyle-boss]") {
    CHECK(ap::kLocationTypeGargoyleBoss == 9);
    const auto* boss = ArchipelagoClient::findLocationById(kBoss);
    REQUIRE(boss != nullptr);
    CHECK(boss->name == "Town - Town - Gargoyle 1");
    CHECK(boss->level == "LEVELG2");
    CHECK(boss->realm == "TOWN");
    CHECK(boss->localGameInstanceId == kBossInstance);
    CHECK(boss->minPlayers == 1);
    CHECK(boss->type == ap::kLocationTypeGargoyleBoss);
    CHECK(ArchipelagoClient::findLocation("LEVELG2", kBossInstance) == boss);
    // The floor key just before it keeps its own type and id.
    const auto* floorKey = ArchipelagoClient::findLocationById(600);
    REQUIRE(floorKey != nullptr);
    CHECK(floorKey->type == ap::kLocationTypeGargoyleKey);
    const auto* castle = ArchipelagoClient::findLocationById(5575);
    REQUIRE(castle != nullptr);
    CHECK(castle->name == "Castle - Courtyard - Gargoyle 1");
    CHECK(castle->localGameInstanceId == 134);
}

TEST_CASE("a mini-boss is scouted only with the Gargoyle key toggle on and the location valid",
          "[archipelago][gargoyle-boss]") {
    {
        const BossSession on;
        CHECK(on.client.scoutableLocationIds() == std::set<int64_t>{kBoss});
    }
    {
        const BossSession off(/*toggle=*/false);
        CHECK(off.client.scoutableLocationIds().empty());
    }
    {
        const BossSession unlisted(/*toggle=*/true, "[1]");
        CHECK(unlisted.client.scoutableLocationIds().empty()); // 601 is not in the seed (1 is a chest)
    }
}

TEST_CASE("the mini-boss pass applies an own-slot item and nothing when gated",
          "[archipelago][gargoyle-boss]") {
    {
        BossSession session;
        session.client.cacheAssignmentForTest(kBoss, "Apple");
        const auto applied = session.applied();
        REQUIRE(applied.size() == 1);
        CHECK(applied[0].first == kBossInstance);
        CHECK(applied[0].second == "Apple");
    }
    {
        BossSession off(/*toggle=*/false);
        off.client.cacheAssignmentForTest(kBoss, "Apple");
        CHECK(off.applied().empty());
    }
    {
        BossSession unlisted(/*toggle=*/true, "[1]");
        unlisted.client.cacheAssignmentForTest(kBoss, "Apple");
        CHECK(unlisted.applied().empty());
    }
    {
        BossSession unassigned;
        CHECK(unassigned.applied().empty());
    }
}

TEST_CASE("another player's item at a mini-boss is a generic item and its art is wanted",
          "[archipelago][gargoyle-boss]") {
    BossSession session;
    session.client.cacheAssignmentForTest(kBoss, "Sword", kOtherPlayer);
    CHECK(session.applied().empty()); // not an own-slot item
    std::vector<int64_t> generic;
    session.client.applyGenericOverrides("LEVELG2", ap::kLocationTypeGargoyleBoss,
                                         [&](int64_t instance, const ItemMapping& item) {
                                             CHECK(item.recordName == "ARCHIPELAGO");
                                             generic.push_back(instance);
                                             return true;
                                         });
    CHECK(generic == std::vector<int64_t>{kBossInstance});
    CHECK(session.client.hasGenericItems("LEVELG2"));
}

TEST_CASE("a mini-boss's own-slot item adds its art to the level's record names",
          "[archipelago][gargoyle-boss]") {
    BossSession session;
    session.client.cacheAssignmentForTest(kBoss, "Apple");
    const auto names = session.client.assignedRecordNames("LEVELG2");
    CHECK(std::find(names.begin(), names.end(), "APPLE") != names.end());
}
```

Add `#include <algorithm>` at the top of the file (used by `std::find`).

Register it: in `tests/CMakeLists.txt` add `    engine/archipelago/ArchipelagoGargoyleBossTests.cpp` on the line after `    engine/archipelago/ArchipelagoProgressionTests.cpp` (line 292). Do not run clang-format on `CMakeLists.txt`.

- [ ] **Step 2: Run to verify it fails**

Build command. Expected: `exit=2`, error `kLocationTypeGargoyleBoss` is not a member of `gdl::archipelago` (and `applyGargoyleBossOverrides` is not a member).

- [ ] **Step 3: Implement**

In `src/engine/archipelago/ArchipelagoClient.h`:

After `inline constexpr int32_t kLocationTypeGargoyleKey = 7; ///< a gargoyle key floor pickup` add:

```cpp
inline constexpr int32_t kLocationTypeGargoyleBoss = 9; ///< the key a Gargoyle mini-boss drops
```

Change the comment above (`Types 5 ... are in ProgressionItems.h.`) to say type 9 is the mini-boss drop and is item-swapped.

After the `applyGargoyleKeyOverrides` declaration add:

```cpp
    /**
     * Like applyGargoyleKeyOverrides, for the Gargoyle mini-bosses of levelName that leave a
     * Gargoyle key. Resolves a location only when gargoyle key randomization is on and the seed
     * reported the location as valid; any other stays vanilla. Calls applyOne with the
     * mini-boss's ItemInstance id (its layout index) and the item it should drop.
     */
    void applyGargoyleBossOverrides(std::string_view levelName, const ChestOverrideFn& applyOne);
```

In `src/engine/archipelago/ArchipelagoClient.cpp`:

1. In `scoutableLocationIds` replace `(keysOn && info.type == kLocationTypeGargoyleKey) ||` with:

```cpp
                               (keysOn && (info.type == kLocationTypeGargoyleKey ||
                                           info.type == kLocationTypeGargoyleBoss)) ||
```

2. After `applyGargoyleKeyOverrides` add:

```cpp
void ArchipelagoClient::applyGargoyleBossOverrides(std::string_view levelName,
                                                   const ChestOverrideFn& applyOne) {
    applyOverrides(levelName, kLocationTypeGargoyleBoss, "Gargoyle Boss", applyOne);
}
```

3. In `assignedRecordNames` and in `hasGenericItems` change the type list `{kLocationTypeChest, kLocationTypeRunestone, kLocationTypeGargoyleKey, kLocationTypeLegend, kLocationTypeBarrel}` to also contain `kLocationTypeGargoyleBoss` (after `kLocationTypeGargoyleKey`).

4. In `swapBlockedReason` change

```cpp
    case kLocationTypeGargoyleKey:
        return m_gargoyleKeyRandomization.load() && listed ? "" : "gargoyle key not randomized";
```

to

```cpp
    case kLocationTypeGargoyleKey:
    case kLocationTypeGargoyleBoss:
        return m_gargoyleKeyRandomization.load() && listed ? "" : "gargoyle key not randomized";
```

5. In `forEachGenericLocation` add `kLocationTypeGargoyleBoss` to `kSwapTypes` (after `kLocationTypeGargoyleKey`).

- [ ] **Step 4: Run to verify it passes**

Build command (`exit=0`). Then test command with tag `[gargoyle-boss]`: expect `All tests passed`. Then test command with tag `[archipelago]`: expect `All tests passed` (this also proves the existing mirror-shard and progression cases still hold).

- [ ] **Step 5: Commit**

```powershell
git add src/engine/archipelago/ArchipelagoClient.h src/engine/archipelago/ArchipelagoClient.cpp tests/CMakeLists.txt tests/engine/archipelago/ArchipelagoGargoyleBossTests.cpp
git commit -m "feat: gate, scout and apply gargoyle mini-boss locations" -m "Plane: GAUNTLETDA-2"
```

---

### Task 3: A taken pickup reports its mini-boss location

**Files:**
- Modify: `src/game/level/ArchipelagoLocationChecks.cpp`
- Test: `tests/game/level/ArchipelagoTakenPickupTests.cpp` (append; already registered)

- [ ] **Step 1: Write the failing tests**

Append to the end of `tests/game/level/ArchipelagoTakenPickupTests.cpp` (after the last `TEST_CASE`; `Session`, `kDroppedItem` and the includes are already in the file):

```cpp
TEST_CASE("a taken pickup that stands for a gargoyle mini-boss reports its location",
          "[archipelago][gargoyle-boss]") {
    Session session;
    ArchipelagoClient::ingestSlotOptionForTest(ArchipelagoClient::kGargoyleKeyRandomizationKey,
                                               "true");
    ArchipelagoClient::ingestValidLocationsForTest("[601]");
    session.client.cacheAssignmentForTest(601, "Apple");
    Chests chests;
    Breakables barrels;
    // The drop carries the gargoyle's layout instance (74 in LEVELG2) as its placed instance.
    checkTakenPickupLocation("LEVELG2", chests, barrels, kDroppedItem, 74);
    CHECK(session.sent == std::vector<int64_t>{601});
}

TEST_CASE("a mini-boss location sends nothing with the toggle off, unlisted, or for another instance",
          "[archipelago][gargoyle-boss]") {
    Chests chests;
    Breakables barrels;
    {
        Session session; // the Gargoyle key toggle was never turned on
        ArchipelagoClient::ingestValidLocationsForTest("[601]");
        session.client.cacheAssignmentForTest(601, "Apple");
        checkTakenPickupLocation("LEVELG2", chests, barrels, kDroppedItem, 74);
        CHECK(session.sent.empty());
    }
    {
        Session session;
        ArchipelagoClient::ingestSlotOptionForTest(
            ArchipelagoClient::kGargoyleKeyRandomizationKey, "true");
        ArchipelagoClient::ingestValidLocationsForTest("[1]"); // 601 is not in the seed
        checkTakenPickupLocation("LEVELG2", chests, barrels, kDroppedItem, 74);
        CHECK(session.sent.empty());
    }
    {
        Session session;
        ArchipelagoClient::ingestSlotOptionForTest(
            ArchipelagoClient::kGargoyleKeyRandomizationKey, "true");
        ArchipelagoClient::ingestValidLocationsForTest("[601]");
        checkTakenPickupLocation("LEVELG2", chests, barrels, kDroppedItem, 75); // not a location
        checkTakenPickupLocation("LEVELG2", chests, barrels, kDroppedItem, -1); // no instance
        CHECK(session.sent.empty());
    }
}

TEST_CASE("a mini-boss location reported without its item leaves the echo to arrive",
          "[archipelago][gargoyle-boss]") {
    Session session;
    ArchipelagoClient::ingestSlotOptionForTest(ArchipelagoClient::kGargoyleKeyRandomizationKey,
                                               "true");
    ArchipelagoClient::ingestValidLocationsForTest("[601]");
    session.client.cacheAssignmentForTest(601, "Apple");
    checkLevelLocation("LEVELG2", 74, /*obtained=*/false); // what a released Death does
    CHECK(session.sent == std::vector<int64_t>{601});
}
```

- [ ] **Step 2: Run to verify it fails**

Build command, then `tests.exe "[gargoyle-boss]"`. Expected: the build is green; the first and third new cases fail (`session.sent` is empty) because `typeRandomizationOn` returns false for type 9.

- [ ] **Step 3: Implement**

In `src/game/level/ArchipelagoLocationChecks.cpp`, in `typeRandomizationOn`, change

```cpp
    case kLocationTypeGargoyleKey: return client.gargoyleKeyRandomization();
```

to

```cpp
    case kLocationTypeGargoyleKey:
    case kLocationTypeGargoyleBoss: return client.gargoyleKeyRandomization();
```

- [ ] **Step 4: Run to verify it passes**

Build command, then `tests.exe "[gargoyle-boss]"` (expect `All tests passed`) and, in its own command, `tests.exe "[archipelago]"` (expect `All tests passed`).

- [ ] **Step 5: Commit**

```powershell
git add src/game/level/ArchipelagoLocationChecks.cpp tests/game/level/ArchipelagoTakenPickupTests.cpp
git commit -m "feat: report a taken pickup's gargoyle mini-boss location" -m "Plane: GAUNTLETDA-2"
```

---

### Task 4: The level places a hidden pickup at each active mini-boss

**Files:**
- Modify: `src/game/level/PlacedItems.h`, `src/game/level/PlacedItems.cpp`
- Modify: `src/game/level/LevelWorld.h`, `src/game/level/LevelWorld.cpp`
- Test: `tests/game/level/ArchipelagoLevelWorldTests.cpp` (append; already registered)

- [ ] **Step 1: Write the failing tests**

Append to `tests/game/level/ArchipelagoLevelWorldTests.cpp` (also add `#include "game/level/ArchipelagoGenericItem.h"`; the generic case needs the scoped art root shown below). First, inside the existing anonymous namespace, directly before its closing `} // namespace` line (the one just above the first `TEST_CASE`), add:

```cpp
/** The unpacked root holding the real LEVELA1; skips the test when the game data is absent. */
std::filesystem::path realA1Root() {
    return test::assetOrSkip("LEVELS/LEVELA1/WORLDS.PS2").parent_path().parent_path().parent_path();
}

/** Loads the real A1 with one assignment for its gargoyle mini-boss: location 5575, layout
 * instance 134. The Gargoyle key toggle is on unless @p randomize is false. */
struct GargoyleBossA1 {
    static constexpr usize kInstance = 134;
    ArchipelagoClient client;
    test::FakeRenderDevice device;
    LevelWorld world;
    GargoyleBossA1(const std::filesystem::path& root, std::string_view item, bool listed = true,
                   bool randomize = true, int player = ArchipelagoClient::kTestOwnSlot) {
        ArchipelagoClient::resetSessionForTest();
        client.markActive();
        client.setArchipelagoModeSelected(true);
        client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
        if (randomize) {
            ArchipelagoClient::ingestSlotOptionForTest(
                ArchipelagoClient::kGargoyleKeyRandomizationKey, "true");
        }
        if (listed) {
            ArchipelagoClient::ingestValidLocationsForTest("[5575]");
        }
        if (!item.empty()) {
            client.cacheAssignmentForTest(5575, std::string(item), player);
        }
        LevelCatalog catalog;
        REQUIRE(catalog.load(root));
        REQUIRE(world.load(device, root, *catalog.byName("A1")));
    }
    /** The hidden pickup placed for the mini-boss, or null. */
    const PlacedItems::Item* pickup() const {
        const PlacedItems& placed = world.placedItems();
        for (usize i = 0; i < placed.size(); ++i) {
            if (placed.item(i).instance == static_cast<s32>(kInstance)) {
                return &placed.item(i);
            }
        }
        return nullptr;
    }
};
```

Then append at the end of the file:

```cpp
TEST_CASE("an own item assigned to a gargoyle mini-boss is placed as a pickup of its record",
          "[archipelago][levelworld][gargoyle-boss]") {
    const GargoyleBossA1 a1(realA1Root(), "Apple");
    const auto* pickup = a1.pickup();
    REQUIRE(pickup != nullptr);
    CHECK(pickup->name == "APPLE");
    CHECK(pickup->minPlayers == 0);
    CHECK_FALSE(a1.world.gargoyleBossReleasesDeath(GargoyleBossA1::kInstance));
}

TEST_CASE("a Time Bomb assigned to a gargoyle mini-boss stands in as a rotten apple",
          "[archipelago][levelworld][gargoyle-boss]") {
    const GargoyleBossA1 a1(realA1Root(), "Time Bomb");
    const auto* pickup = a1.pickup();
    REQUIRE(pickup != nullptr);
    CHECK(pickup->name == "GAPPLE");
    CHECK_FALSE(a1.world.gargoyleBossReleasesDeath(GargoyleBossA1::kInstance));
}

TEST_CASE("Death assigned to a gargoyle mini-boss is marked and carried by a stand-in pickup",
          "[archipelago][levelworld][gargoyle-boss]") {
    const GargoyleBossA1 a1(realA1Root(), "Death");
    const auto* pickup = a1.pickup();
    REQUIRE(pickup != nullptr);
    CHECK(pickup->name == "GARGEAGL"); // never shown: the gargoyle carries it unseen
    CHECK(a1.world.gargoyleBossReleasesDeath(GargoyleBossA1::kInstance));
}

TEST_CASE("another player's item at a gargoyle mini-boss is the generic Archipelago pickup",
          "[archipelago][levelworld][gargoyle-boss]") {
    const ScopedGenericItemArtRootForTest art(GDL_TEST_ARCHIPELAGO_ART_DIR);
    const GargoyleBossA1 a1(realA1Root(), "Sword", true, true, /*player=*/2);
    const auto* pickup = a1.pickup();
    REQUIRE(pickup != nullptr);
    CHECK(pickup->name == "ARCHIPELAGO");
    CHECK_FALSE(a1.world.gargoyleBossReleasesDeath(GargoyleBossA1::kInstance));
}

TEST_CASE("a gargoyle mini-boss stays vanilla when it is gated or unassigned",
          "[archipelago][levelworld][gargoyle-boss]") {
    const auto root = realA1Root();
    CHECK(GargoyleBossA1(root, "Apple", /*listed=*/false).pickup() == nullptr);
    CHECK(GargoyleBossA1(root, "Apple", true, /*randomize=*/false).pickup() == nullptr);
    CHECK(GargoyleBossA1(root, "").pickup() == nullptr);
    CHECK_FALSE(GargoyleBossA1(root, "Death", true, false)
                    .world.gargoyleBossReleasesDeath(GargoyleBossA1::kInstance));
}
```

- [ ] **Step 2: Run to verify it fails**

Build command. Expected: `exit=2`, `gargoyleBossReleasesDeath` is not a member of `LevelWorld`.

- [ ] **Step 3: Implement `PlacedItems::placeForInstance`**

In `src/game/level/PlacedItems.h`, after the `placeRecord` declaration add:

```cpp
    /** Like `placeRecord`, and tags the new pickup as layout instance `instance`, so taking it
     * reports the Archipelago location that instance stands for. */
    bool placeForInstance(RenderDevice& device, s32 record, const Vec3& position,
                          const WorldCollision* collision, s32 instance);
```

In `src/game/level/PlacedItems.cpp`, after `placeRecord` add:

```cpp
bool PlacedItems::placeForInstance(RenderDevice& device, s32 record, const Vec3& position,
                                   const WorldCollision* collision, s32 instance) {
    if (!placeRecord(device, record, position, collision)) {
        return false;
    }
    m_sim.items.back().instance = instance;
    return true;
}
```

- [ ] **Step 4: Implement the level hook**

In `src/game/level/LevelWorld.h`, next to the other `applyArchipelago*` declarations (after `replaceLegend`) add:

```cpp
    /** Gives each listed, assigned gargoyle mini-boss a hidden pickup of the item the seed placed
     * there, standing at its post tagged with its layout instance: the gargoyle then carries it
     * (OpponentPlacements claims the pickup it stands on) and lets it go when slain. Death has no
     * pickup, so a carried stand-in marks it (see gargoyleBossReleasesDeath). Runs after the
     * pickups bind. */
    void applyArchipelagoGargoyleBosses(RenderDevice& device);
    /** Places the pickup for mini-boss @p instance: record @p recordName (item @p itemName, for
     * the log); @p death marks the location as one that releases Death. False, leaving the
     * gargoyle vanilla, when that cannot be done. */
    bool placeGargoyleBossItem(RenderDevice& device, int64_t instance, std::string_view itemName,
                               std::string_view recordName, bool death);
    std::set<int64_t> m_deathBosses; ///< the mini-bosses whose location holds Death
```

and in the public section next to `archipelagoLoaded()` add:

```cpp
    /** Whether mini-boss layout instance @p instance holds Death: it spawns Death when slain
     * instead of dropping a pickup. */
    bool gargoyleBossReleasesDeath(int64_t instance) const { return m_deathBosses.contains(instance); }
```

In `src/game/level/LevelWorld.cpp`:

1. Add `#include "game/enemies/EnemyKinds.h"` after the `game/effects/DynamicLights.h` include (`LevelFixtures.cpp` in this directory already depends on it), and `#include <set>` is already available through `LevelWorld.h` (it declares `m_reachableArt` as a `std::set`).

2. After `replaceLegend` (before `applyArchipelagoGeneric`) add:

```cpp
void LevelWorld::applyArchipelagoGargoyleBosses(RenderDevice& device) {
    m_deathBosses.clear();
    auto* const client = archipelago::ArchipelagoClient::current();
    if (m_archipelagoBase < 0 || client == nullptr) {
        return;
    }
    const auto level = m_ref.directoryName();
    client->applyGargoyleBossOverrides(
        level, [&](int64_t instance, const archipelago::ItemMapping& item) {
            // Shard, realm and level unlock items have no pickup of their own: the generic pass
            // below shows them as the Archipelago model.
            if (archipelago::isFlagItem(item.archipelagoId)) {
                return false;
            }
            // Death has no pickup: a stand-in the gargoyle carries unseen marks the location.
            if (item.recordName == "DEATH") {
                return placeGargoyleBossItem(device, instance, item.name, kBossDeathStandIn, true);
            }
            // A Time Bomb cannot lie on the floor: a Rotten Apple stands in for it.
            const std::string_view recordName =
                item.recordName == "TIMEBOMB" ? "GAPPLE" : std::string_view{item.recordName};
            return placeGargoyleBossItem(device, instance, item.name, recordName, false);
        });
    if (m_genericBase >= 0) {
        client->applyGenericOverrides(
            level, archipelago::kLocationTypeGargoyleBoss,
            [&](int64_t instance, const archipelago::ItemMapping& item) {
                return placeGargoyleBossItem(device, instance, item.name, item.recordName, false);
            });
    }
}
bool LevelWorld::placeGargoyleBossItem(RenderDevice& device, int64_t instance,
                                       std::string_view itemName, std::string_view recordName,
                                       bool death) {
    const auto& instances = m_layout.itemInstances();
    const auto& infos = m_layout.itemInfos();
    if (instance < 0 || static_cast<usize>(instance) >= instances.size()) {
        return false;
    }
    const auto& post = instances[static_cast<usize>(instance)];
    if (post.info < 0 || static_cast<usize>(post.info) >= infos.size() ||
        infos[static_cast<usize>(post.info)].type != ItemInfo::kPlacedEnemy ||
        enemyKindOf(infos[static_cast<usize>(post.info)].name) != kGargoyleEnemyKind) {
        log::warn("Level: instance {} is not a gargoyle; it stays vanilla", instance);
        return false;
    }
    const s32 record = archipelagoRecord(recordName);
    if (record < 0 || (!death && !archipelagoArtReachable(recordName))) {
        log::warn("Level: gargoyle {} stays vanilla; {} is unavailable", instance, recordName);
        return false;
    }
    if (!m_placedItems.placeForInstance(device, record, post.position,
                                        m_collision.loaded() ? &m_collision : nullptr,
                                        static_cast<s32>(instance))) {
        log::warn("Level: gargoyle {} stays vanilla; {} could not be placed", instance,
                  recordName);
        return false;
    }
    if (death) {
        m_deathBosses.insert(instance);
    }
    const auto* const location =
        archipelago::ArchipelagoClient::findLocation(m_ref.directoryName(), instance);
    log::info("Archipelago: {} will drop {} [{}]",
              location != nullptr ? location->name
                                  : std::format("{} gargoyle {}", m_ref.directoryName(), instance),
              itemName, recordName);
    return true;
}
```

3. Add this constant inside the existing anonymous namespace at the top of `LevelWorld.cpp` (it opens at line 30 and closes at line 63 with `} // namespace`), just before that closing line:

```cpp
/** The pickup a gargoyle carries unseen to mark a location that releases Death. Any record whose
 * art is always loaded works; the gargoyle keys live in the POWERUPS archive. */
constexpr std::string_view kBossDeathStandIn = "GARGEAGL";
```

4. In `LevelWorld::load`, directly after the block

```cpp
    if (!m_placedItems.bind(device, m_layout, m_collision.loaded() ? &m_collision : nullptr,
                            archives)) {
        log::warn("Level: none of the level's pickups could be placed");
    }
```

add:

```cpp
    applyArchipelagoGargoyleBosses(device);
```

- [ ] **Step 5: Run to verify it passes**

Build command (`exit=0`). `tests.exe "[gargoyle-boss]"`: expect `All tests passed`, with no skipped cases (a skip means the game data was not found; the plan needs those cases to run, see verification reference section 8). Then, in its own command, `tests.exe "[levelworld]"`: expect `All tests passed`.

- [ ] **Step 6: Commit**

```powershell
git add src/game/level/PlacedItems.h src/game/level/PlacedItems.cpp src/game/level/LevelWorld.h src/game/level/LevelWorld.cpp tests/game/level/ArchipelagoLevelWorldTests.cpp
git commit -m "feat: place a hidden pickup at each randomized gargoyle mini-boss" -m "Plane: GAUNTLETDA-2"
```

---

### Task 5: A slain mini-boss drops its item, or releases Death

**Files:**
- Modify: `src/game/enemies/LevelOpponents.h`, `src/game/enemies/LevelOpponents.cpp`, `src/game/enemies/LevelOpponentsDeath.cpp`
- Test: `tests/game/enemies/LevelOpponentsTests.cpp` (append; already registered)

- [ ] **Step 1: Write the failing tests**

Add these includes near the top of `tests/game/enemies/LevelOpponentsTests.cpp` (skip any already present):

```cpp
#include "engine/archipelago/ArchipelagoClient.h"
#include "game/level/ArchipelagoLocationChecks.h"
#include "game/level/Breakables.h"
#include "game/level/Chests.h"
```

Append at the end of the file (after the last `TEST_CASE`, still inside no namespace block of its own: the file's helpers live in an anonymous namespace that closes before the test cases, so declare the helper in a new anonymous namespace):

```cpp
namespace {
using gdl::archipelago::ArchipelagoClient;

/** A1 with one assignment for its gargoyle mini-boss (location 5575, layout instance 134), the
 * party standing far off, and a client that records the checks it sends. */
struct BossKill {
    static constexpr int64_t kLocation = 5575;
    static constexpr s32 kInstance = 134;
    std::filesystem::path root;
    ArchipelagoClient client;
    std::vector<int64_t> sent;
    test::FakeRenderDevice device;
    LevelCatalog catalog;
    LevelWorld world;
    ItemArchive weapons;
    EffectTrees effects;
    LevelSoundscape audio;
    LevelOpponents opponents;
    std::array<PlayerRuntime, 1> players;
    LevelOpponents::Events events;

    BossKill(std::string_view item, bool toggle = true) {
        root = test::assetOrSkip("LEVELS/LEVELA1/WORLDS.PS2")
                   .parent_path()
                   .parent_path()
                   .parent_path();
        test::assetOrSkip("MONSTERS/GAR_EAGL/ANIM.PS2");
        ArchipelagoClient::resetSessionForTest();
        client.markActive();
        client.setArchipelagoModeSelected(true);
        client.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready);
        client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
        ArchipelagoClient::ingestItemClearForTest();
        client.bindCheckedSession("seed", 1);
        client.loadReceivedLedger("");
        if (toggle) {
            ArchipelagoClient::ingestSlotOptionForTest(
                ArchipelagoClient::kGargoyleKeyRandomizationKey, "true");
        }
        ArchipelagoClient::ingestValidLocationsForTest("[5575]");
        client.cacheAssignmentForTest(kLocation, std::string(item));
        client.setSendObserverForTest([this](int64_t id) { sent.push_back(id); });
        REQUIRE(catalog.load(root));
        REQUIRE(world.load(device, root, *catalog.byName("A1")));
        world.setPlayerCount(1);
        REQUIRE(weapons.load(root / "WEAPONS"));
        players[0].actor.spawn(0, {}, nullptr, Vec3{-34.0f, 0.1f, 32.7f}, 0);
        opponents.open({device, world, weapons, effects, audio, root, 1}, players);
        events.settleBlasts = [] {};
        events.advanceLegend = [](f32) {};
        events.advanceVictory = [](s32, f32) {};
        events.levels = [] {};
        events.award = [](s32, s32, bool) {};
        events.hurt = [](usize, f32, HurtKind, bool, const PlayerImpact&) {};
    }
    ~BossKill() {
        opponents.close();
        ArchipelagoClient::resetSessionForTest();
    }
    BossKill(const BossKill&) = delete;
    BossKill& operator=(const BossKill&) = delete;

    std::optional<usize> gargoyleStatue() const {
        for (usize i = 0; i < opponents.statues().count(); ++i) {
            if (opponents.statues().placement(i).kind == CombatantKind::Gargoyle) {
                return i;
            }
        }
        return std::nullopt;
    }
    void step() {
        world.update(1.0f / 30);
        effects.update(1.0f / 30);
        opponents.update(2, 1.0f / 30, players, {}, events);
        opponents.settleRewards(players, events);
    }
    /** Wakes the gargoyle, lets it rise, slays it, and runs until its drop has landed. */
    void slay() {
        const auto statue = gargoyleStatue();
        REQUIRE(statue.has_value());
        opponents.wakeStatue(*statue);
        for (s32 frame = 0; frame < 200 && gargoyleStatue().has_value(); ++frame) {
            step();
        }
        REQUIRE_FALSE(gargoyleStatue().has_value());
        std::optional<s32> id;
        for (s32 slot = 0; slot < Critters::kMost; ++slot) {
            if (opponents.critters().alive(slot) &&
                opponents.critters().kindOf(slot) == CombatantKind::Gargoyle) {
                id = slot;
            }
        }
        REQUIRE(id.has_value());
        EnemyHit hit;
        hit.player = 0;
        hit.damage = 1000000;
        opponents.critters().hurt(*id, hit);
        for (s32 frame = 0; frame < 180; ++frame) {
            step();
        }
    }
    /** The pickup the mini-boss's location stands for, or null. */
    const PlacedItems::Item* drop(usize* index = nullptr) const {
        const PlacedItems& placed = world.placedItems();
        for (usize i = 0; i < placed.size(); ++i) {
            if (placed.item(i).instance == kInstance) {
                if (index != nullptr) {
                    *index = i;
                }
                return &placed.item(i);
            }
        }
        return nullptr;
    }
    bool deathStands() const {
        for (s32 id = 0; id < opponents.enemies().most(); ++id) {
            if (opponents.enemies().alive(id) && opponents.enemies().kindOf(id) == kDeathKind) {
                return true;
            }
        }
        return false;
    }
};
} // namespace

TEST_CASE("a randomized gargoyle mini-boss carries its assigned pickup unseen",
          "[level-opponents][carried][gargoyle-boss][assets]") {
    BossKill kill("Apple");
    const auto statue = kill.gargoyleStatue();
    REQUIRE(statue.has_value());
    const auto carried = kill.opponents.statues().placement(*statue).carried;
    REQUIRE(carried.has_value());
    const auto& held = kill.world.placedItems().item(*carried);
    CHECK(held.instance == BossKill::kInstance);
    CHECK(held.carried);
    CHECK_FALSE(held.visible);
}

TEST_CASE("a slain gargoyle mini-boss drops its item and the pickup sends the check",
          "[level-opponents][carried][gargoyle-boss][assets]") {
    BossKill kill("Apple");
    kill.slay();
    usize index = 0;
    const auto* drop = kill.drop(&index);
    REQUIRE(drop != nullptr);
    CHECK(drop->name == "APPLE");
    CHECK_FALSE(drop->carried);
    CHECK(drop->takeable());
    CHECK(kill.sent.empty()); // killing it sends nothing; taking the drop does
    Chests chests;
    Breakables barrels;
    checkTakenPickupLocation("LEVELA1", chests, barrels, index, drop->instance);
    CHECK(kill.sent == std::vector<int64_t>{BossKill::kLocation});
}

TEST_CASE("a slain gargoyle mini-boss holding a Time Bomb drops a rotten apple",
          "[level-opponents][carried][gargoyle-boss][assets]") {
    BossKill kill("Time Bomb");
    kill.slay();
    const auto* drop = kill.drop();
    REQUIRE(drop != nullptr);
    CHECK(drop->name == "GAPPLE");
    CHECK(drop->takeable());
}

TEST_CASE("a slain gargoyle mini-boss holding Death lets Death out and sends the check once",
          "[level-opponents][carried][gargoyle-boss][assets]") {
    BossKill kill("Death");
    kill.slay();
    CHECK(kill.deathStands());
    CHECK(kill.sent == std::vector<int64_t>{BossKill::kLocation});
    const auto* held = kill.drop();
    REQUIRE(held != nullptr);
    CHECK_FALSE(held->takeable()); // the stand-in never appears
}

TEST_CASE("a slain gargoyle mini-boss is vanilla when the toggle is off",
          "[level-opponents][carried][gargoyle-boss][assets]") {
    BossKill kill("Apple", /*toggle=*/false);
    const auto statue = kill.gargoyleStatue();
    REQUIRE(statue.has_value());
    CHECK_FALSE(kill.opponents.statues().placement(*statue).carried.has_value());
    kill.slay();
    CHECK(kill.drop() == nullptr);
    CHECK_FALSE(kill.deathStands());
    CHECK(kill.sent.empty());
}
```

The player's start position `{-34, 0.1, 32.7}` sits about 41 units east of the A1 gargoyle at `{-74.98, 0.10, 32.67}`, outside its wake range, like the existing A1 test's `gargoyle + Vec3{40,0,0}`.

- [ ] **Step 2: Run to verify it fails**

Build command (expect `exit=0`; the helper only uses existing API). Then `tests.exe "[gargoyle-boss][level-opponents]"`. Expected: the first, second and fourth cases fail on the red state of the drop (no `drop->name == "APPLE"`: the vanilla `GARGEAGL` key drops, or Death never stands), and the toggle-off case passes. Read the failure text to confirm the cause is the missing opponents change, not a setup problem (for example `REQUIRE(carried.has_value())` failing means the hidden pickup was not claimed: re-check the position in Task 4).

- [ ] **Step 3: Implement**

3a. `src/game/enemies/LevelOpponents.h`, next to `releaseDeath` add:

```cpp
    /** Spawns Death at @p position at @p tier (one red, two black); false when it will not
     * stand. The caller has loaded the kind. */
    bool spawnDeath(const Vec3& position, s32 tier);
```

and in the private part next to `dropCarried` add:

```cpp
    /** Lets Death out, in place of a drop, when the pickup @p item a great one carried marks a
     * randomized gargoyle mini-boss whose location holds Death: Death spawns at @p position and
     * the location is reported, since nothing will be taken later. False when @p item marks no
     * such location. Game thread only. */
    bool releaseRandomizedDeath(usize item, const Vec3& position);
```

3b. `src/game/enemies/LevelOpponentsDeath.cpp`: add `#include "game/level/ArchipelagoLocationChecks.h"` with the includes. Replace the tail of `releaseDeath`

```cpp
    EnemySpawn spawn;
    spawn.kind = kDeathKind;
    spawn.tier = count != 0 ? 2 : 1;
    spawn.position = position;
    spawn.placed = true;
    return m_enemies.spawn(spawn, {}).has_value();
}
```

with

```cpp
    return spawnDeath(position, count != 0 ? 2 : 1);
}
bool LevelOpponents::spawnDeath(const Vec3& position, s32 tier) {
    EnemySpawn spawn;
    spawn.kind = kDeathKind;
    spawn.tier = tier;
    spawn.position = position;
    spawn.placed = true;
    return m_enemies.spawn(spawn, {}).has_value();
}
bool LevelOpponents::releaseRandomizedDeath(usize item, const Vec3& position) {
    if (!m_resources.has_value()) {
        return false;
    }
    const auto& world = m_resources->world;
    if (item >= world.placedItems().size()) {
        return false;
    }
    const s32 instance = world.placedItems().item(item).instance;
    if (instance < 0 || !world.gargoyleBossReleasesDeath(instance)) {
        return false;
    }
    // Death is no pickup and not the seed's item: report the location when Death stands (nothing
    // will be taken later) and leave the server's item to arrive by echo. A refused spawn
    // reports nothing.
    if (m_enemies.loadKind(kDeathKind) && spawnDeath(position, 1)) {
        checkLevelLocation(world.ref().directoryName(), instance, /*obtained=*/false);
    }
    return true;
}
```

3c. `src/game/enemies/LevelOpponents.cpp`: replace `dropCarried`'s opening through the `throwBag(bag);` call. Current text:

```cpp
    Bag bag;
    bag.position = loss.position;
    if (loss.critter >= 0 && static_cast<usize>(loss.critter) < m_sim.carried.size()) {
        std::optional<usize>& carried = m_sim.carried[static_cast<usize>(loss.critter)];
        if (carried.has_value()) {
            bag.item = carried;
            carried.reset();
        }
    }
    if (!bag.item && loss.kind == CombatantKind::Gargoyle && !loss.form.empty()) {
        // A gargoyle carrying nothing leaves the piece its form is named by.
        bag.name = "GARG" + loss.form;
    }
    if (!bag.item && bag.name.empty()) {
        return;
    }
    throwBag(bag);
    if (!events.help) {
```

New text:

```cpp
    Bag bag;
    bag.position = loss.position;
    bool deathReleased = false; // Death let out stands in for the bag
    if (loss.critter >= 0 && static_cast<usize>(loss.critter) < m_sim.carried.size()) {
        std::optional<usize>& carried = m_sim.carried[static_cast<usize>(loss.critter)];
        if (carried.has_value()) {
            deathReleased = releaseRandomizedDeath(*carried, loss.position);
            if (!deathReleased) {
                bag.item = carried;
            }
            carried.reset();
        }
    }
    if (!deathReleased) {
        if (!bag.item && loss.kind == CombatantKind::Gargoyle && !loss.form.empty()) {
            // A gargoyle carrying nothing leaves the piece its form is named by.
            bag.name = "GARG" + loss.form;
        }
        if (!bag.item && bag.name.empty()) {
            return;
        }
        throwBag(bag);
    }
    if (!events.help) {
```

(the rest of the function is unchanged, so the gargoyle's lesson still plays.)

- [ ] **Step 4: Run to verify it passes**

Build command (`exit=0`). `tests.exe "[gargoyle-boss]"`: expect `All tests passed`, none skipped. Then, each in its own command: `tests.exe "[carried]"` (existing general and B1 gargoyle drop tests must still pass), `tests.exe "[level-opponents]"`, and `tests.exe "[archipelago]"`. All expect `All tests passed`.

If a Death-related existing test fails, `releaseDeath`'s behavior changed: it must be identical, since `spawnDeath` holds its old tail verbatim.

- [ ] **Step 5: Commit**

```powershell
git add src/game/enemies/LevelOpponents.h src/game/enemies/LevelOpponents.cpp src/game/enemies/LevelOpponentsDeath.cpp tests/game/enemies/LevelOpponentsTests.cpp
git commit -m "feat: drop the seed's item from a randomized gargoyle mini-boss" -m "Plane: GAUNTLETDA-2"
```

---

### Task 6: Documentation

**Files:**
- Modify: `Doc/11-2-2026_gargoyle-key-randomization/Spec.md`
- Modify: any file the grep below finds

- [ ] **Step 1: Find references that the change makes stale**

```powershell
rg -n "7 = gargoyle|8 = mirror shard|gargoyle key|Gargoyle Key" Doc docs assets/README.md tools/archipelago --glob '!Doc/12-10-2026_*' --glob '!docs/changelog/*' | Select-Object -First 40
```

- [ ] **Step 2: Update them**

- Wherever a list ends `... 7 = gargoyle key, 8 = mirror shard` add `, 9 = gargoyle mini-boss`.
- In `Doc/11-2-2026_gargoyle-key-randomization/Spec.md`, at the end of section 3 (Non-Goals), add the line:

```markdown
- Gargoyle mini-bosses that carry no pickup also leave a Gargoyle key. They are covered by `Doc/12-10-2026_gargoyle-key-randomization-feature/Spec.md`, not by this spec.
```

- Add a short entry to the newest release notes only if the repo's release process adds notes by hand: check `git log -3 -- docs/changelog` first. If notes are generated at release time, add nothing.

- [ ] **Step 3: Verify**

```powershell
rg -n "9 = gargoyle mini-boss" Doc docs tools src assets | Select-Object -First 10
```

Expected: the generated `.inc` header, the generator docstring and any doc you edited.

- [ ] **Step 4: Commit**

```powershell
git add -- Doc docs
git commit -m "docs: describe gargoyle mini-boss locations" -m "Plane: GAUNTLETDA-2"
```

(Stage only files that changed: use `git status --short` first and name them.)

---

### Task 7: Full verification, QA review, and PR

- [ ] **Step 1: Format only the changed lines**

Run the loop from `Doc/verification-reference.md` (section "Formatting"). Format the new untracked test file whole: `& $cf -i tests\engine\archipelago\ArchipelagoGargoyleBossTests.cpp`. Never format `tests\CMakeLists.txt`.

- [ ] **Step 2: Rebuild and run the relevant tags, one command each**

Build command, then `tests.exe` with: `"[gargoyle-boss]"`, `"[archipelago]"`, `"[levelworld]"`, `"[carried]"`, `"[level-opponents]"`. Each must report `All tests passed`. Then:

```powershell
python -m unittest tests/scripts/test_gen_gargoyle_bosses.py tests/scripts/test_gen_archipelago_locations.py 2>&1 | Select-Object -Last 8
```

Expected: only the one pre-existing failure (`test_gargoyle_keys_follow_their_levels_beat_level`).

- [ ] **Step 3: Full-suite run as a background job**

Per verification reference section 5, `ctest` is slow. Run it in the background with `-j 8`, write to a log, poll it, and stop leftover processes afterward: `Get-Process ctest, tests | Stop-Process -Force`. Compare any failures against the same run on `origin/main` before blaming this change.

- [ ] **Step 4: Lint**

```powershell
$env:CLANG_TIDY = "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\Llvm\x64\bin\clang-tidy.exe"
python scripts/lint.py --changed origin/main --quick --profile fast
"exit=$LASTEXITCODE"
```

Fix findings in lines you changed.

- [ ] **Step 5: Manual check against a local Archipelago server (not automatable)**

With a seed that has `gargoyle_key_randomization` on and the new locations valid: kill a mini-boss, pick up its drop, and confirm the server shows `... - Gargoyle 1` checked. Repeat with an assignment of Death (check shows at spawn) and a Time Bomb (poison apple drops). The AP world must list the same new locations and ids first. Record the result in the PR description.

- [ ] **Step 6: QA review**

Run the `qa-review` skill. Give it the acceptance criteria from `Spec.md` section 18, `git diff origin/HEAD...HEAD`, and the test files from Tasks 1 to 5. Resolve all `critical` and `high` findings, or accept them in writing. Put the findings count, resolved count and accepted risks in the PR's QA Review section.

- [ ] **Step 7: Squash and open the PR**

```powershell
git fetch origin
git rebase origin/HEAD
git reset --soft origin/HEAD
git commit -m "feat: randomize the key drop of gargoyle mini-bosses" -m "Plane: GAUNTLETDA-2"
gh pr create --fill
```

State in the PR description: the new location type 9 and ids (the AP world must add them), the one pre-existing failing Python test, and that no existing test was changed.

---

## Self-review

**Spec coverage**

| Requirement | Where |
|-|-|
| FR-001 mini-boss set | Task 1 `gargoyle_bosses`, 37-row test |
| FR-002 names | Task 1 name regex and reference rows |
| FR-003 ids never move | Task 1 step 4 diff check, id-order test |
| FR-004 active condition | Task 2 gate tests, Task 4 gated test |
| FR-005 reuse `gargoyle_key_randomization` | Task 2 (shared gate), no new setting |
| FR-006 drops the assigned item with its art | Task 4 placement, Task 5 drop test |
| FR-007 Time Bomb to poison apple | Task 4 (`GAPPLE`), Task 5 test |
| FR-008 Death spawns | Task 5 `releaseRandomizedDeath`, test |
| FR-009 check on pickup | Task 3, Task 5 test |
| FR-010 Death check at spawn, not handed over | Task 5 (`obtained=false`), Task 3 test |
| FR-011 vanilla when inactive | Task 2, 4, 5 gated tests |
| FR-012 scouting | Task 2 scout test |
| FR-013 no other kind changes | `[archipelago]`, `[carried]`, `[levelworld]` reruns |
| FR-014 party size | all 37 have `minPlayers` 1 (Task 1 test); locations keep their `minPlayers` |

**Known limits to watch**

- A hidden pickup is placed whether or not the gargoyle's opponents load. All 37 gargoyles show for every party size, so this does not happen in the shipped levels. In a scene that never opens opponents, the pickup would lie visibly at the gargoyle's post.
- The Death report runs in the same per-tick path as the existing floor-Death report (`updateStatues`). It has the same exposure to speculative evaluation as that code, which Spec section 7 accepts.
- The scroll's page number (`params[0] = 1` in the floor path) is not set for a mini-boss drop. A Scroll dropped here uses the record's own value.
