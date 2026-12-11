## feat: randomize the key drop of gargoyle mini-bosses

Plane: GAUNTLETDA-2

When `gargoyle_key_randomization` is on, each Gargoyle mini-boss that leaves a Gargoyle key becomes an Archipelago location. It drops the item the seed placed there, and the check is sent when that drop is picked up. With the setting off, nothing changes.

### What changed
- **New location type 9** (`kLocationTypeGargoyleBoss`) with 37 new locations named `{Realm} - {Level} - Gargoyle {n}`. Ids follow each level's floor Gargoyle keys, so no existing id moved. `archipelago_locations.json` (the server export) grows from 3027 to 3064 entries. **The Archipelago world must add the same 37 locations and ids.**
- The existing `gargoyle_key_randomization` setting gates, scouts and applies the new type. No new setting.
- At level load, a hidden pickup of the assigned item is placed at each active gargoyle's post, tagged with its layout instance. The existing "great one carries the pickup it stands on" code makes the gargoyle hold it and drop it on death. The existing pickup report resolves that instance to the new location.
- Time Bomb (the exploding chest) drops a poison apple. Death spawns the Gauntlet Death enemy and its check is sent at spawn (not handed to the player), as randomized barrels do.
- No simulation state, `Bag`, `PlacedEnemies::Placement` or native digest structure changed.

Spec, plan and intent: `Doc/12-10-2026_gargoyle-key-randomization-feature/`.

### Tests
- 19 new cases tagged `[gargoyle-boss]` (generator, client, check report, level placement, kill flow, and a sweep that loads every level and proves all 37 mini-bosses claim their pickup). All pass.
- `[archipelago]`, `[carried]`, `[level-opponents]` pass except as listed below.
- No existing test was modified, skipped or weakened.

### Pre-existing failures (not caused by this change)
- `tests/scripts/test_gen_archipelago_locations.py::test_gargoyle_keys_follow_their_levels_beat_level` fails with `KeyError: 'gargoyle'`.
- `ArchipelagoLevelWorldTests.cpp`, "a listed runestone becomes its assigned pickup" / "a progression item stands in as an Apple". It exercises runestone code this PR does not touch.

### QA Review
Independent review (qa-review skill): **8 findings** (0 critical, 1 high, 4 medium, 3 low).

| Finding | Severity | Status |
|-|-|-|
| Rewound or uncommitted death could send the Death check (AC10) | high | **Accepted.** The check fires from the simulation step, as the existing barrel-Death and floor-Death checks do (`LevelOpponents.cpp` `updateStatues`). The server dedupes checks, so a repeat is harmless. A check for an undone kill is possible and matches existing behavior. |
| Refused Death spawn silently drops the location | medium | **Resolved.** A warning is logged. Dropping the stand-in instead would hand out a real Gargoyle key. |
| No proof all 37 mini-bosses claim their pickup | medium | **Resolved.** Sweep test added over every level. |
| Death check lost when the client is not Ready | medium | **Accepted.** Same as barrel Death. The player can re-enter the level. |
| Re-entering a level places the item again | medium | **Accepted.** Same as other location types. The server check is not re-sent. |
| Test gaps: taking the same drop twice, `obtained` flag, generic/flag-item kill flow | low | **Accepted.** `checkLocation` already dedupes. |
| Generator keeps gargoyles with `minPlayers` above 1 | low | **Accepted.** All 37 current rows have `minPlayers` 1, and a test asserts it. |
| A neighbouring great one could claim a boss's pickup | low | **Accepted.** No such neighbour exists in the data. |

Resolved: 2. Accepted with rationale: 6.

### Manual verification still needed
Against a local Archipelago server with the updated world: kill a mini-boss, pick up its drop, and confirm `... - Gargoyle 1` shows checked. Repeat with Death (check shows at spawn) and a Time Bomb (poison apple drops).
