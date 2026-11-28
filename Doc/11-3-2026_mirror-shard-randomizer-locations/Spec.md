# Spec: Mirror Shard Randomizer Locations

Source intent: `intent.md` (same folder). Builds on `Doc/10-31-2026_archipelago-progression-items-locations/` (which added the 10 mirror shard items, the `shard_item_randomization` option, and the beat-level and crystal-type locations).

## 1. Overview

In the vanilla game, defeating each realm's boss gives the party a mirror shard. There are ten: the eight provinces, the Temple boss and the Underworld boss. The Archipelago item pool already holds ten "Mirror Shard" items, but there is nowhere for the multiworld to place items in exchange for those shards.

This effort adds ten Archipelago **locations**, one per vanilla mirror shard. With `shard_item_randomization` on, the multiworld can place an item at each one. It only creates the locations. It does not detect them, send them to the server, or hand out the item placed there. Those are later stories.

The players are people playing a seed in Archipelago mode. The world generator is a second consumer, because it reads the exported location list.

## 2. Goals

- G1. Define one location for each mirror shard the vanilla game awards for defeating a boss, matching the ten mirror shard items already in the pool.
- G2. Give each location a stable, unique ID and a clear name, tied to the boss reward it stands for.
- G3. Make the locations available to the seed through the existing location table and the exported location list.
- G4. Leave every existing location, item, ID and behavior unchanged, and leave the vanilla shard award unchanged.

## 3. Non-Goals

- Detecting that a shard location was reached, or sending a location check to the server. (A later story.)
- Giving the player the item placed at a shard location. (A later story.)
- Changing how mirror shard items are received or applied.
- Scouting these locations or swapping items into the boss reward.
- Changing any other location kind (chest, barrel, runestone, legend, beat level, crystal type, gargoyle key).
- Adding a location for the Battlefield boss. It has no mirror shard item.
- Creating or changing the `shard_item_randomization` option, or changing how the Archipelago world decides `valid_locations`. The option and the item pool already exist.
- Any on-screen message or gameplay change.

## 4. Users and Personas

| User | Relationship to this feature |
|-|-|
| Player in Archipelago mode | Plays a seed where the shard locations may hold items. Sees no change in this story. |
| Archipelago world (generator) | Reads the exported location list and decides which locations a seed uses (`valid_locations`). |
| Developer of the later "send check" and "apply item" stories | Relies on stable IDs and names, and on each location knowing its boss level. |

## 5. User Experience

This story adds no player-visible behavior.

| Situation | Result |
|-|-|
| Archipelago mode off, or `shard_item_randomization` off | Bosses award mirror shards exactly as in the vanilla game. |
| Seed with `shard_item_randomization` on, in Archipelago mode | Same in-game behavior as above for now. The locations exist, so the world can place items at them. Nothing is detected or sent yet. |
| Seed whose `valid_locations` omits a shard location | That location is not used for that seed. The game does not mind. |

## 6. Functional Requirements

- FR-001. The location table contains exactly ten mirror shard locations, one for each tower order 1 to 10, listed in section 7.
- FR-002. Each location's name is `<Realm> - Mirror Shard`, using the realm names the table already uses (Town, Mountain, Castle, Sky, Forest, Desert, Ice, Dream, Temple, Underworld).
- FR-003. Each location is tied to its realm's boss level, the level the player must enter to beat that boss.
- FR-004. Location IDs run from 25508 to 25517 in tower order, continuing straight after the crystal-type block (25501 to 25507). No existing ID changes.
- FR-005. The ten locations form a new location kind with its own type value. It is distinct from every existing kind, and it is table-only: it takes no part in scouting, item swapping or in-level replacement.
- FR-006. The location kind is documented next to the existing kind list, as the other kinds are.
- FR-007. The exported, game-agnostic location list includes the ten locations with the same names and IDs, so the world can offer them.
- FR-008. The location table, the exported list and the generator's documentation stay in step. All of them are produced by the existing generator, never edited by hand.
- FR-009. No Battlefield location is created.
> **Extended (2026-11-25)** by `Doc/11-25-2026_archipelago-owned-mirror-shards/Spec.md` v1.3: the
> ten locations and their ids are unchanged, and a boss defeat now also grants the game's own
> mirror shard when the seed does not offer that realm's location.

- FR-010. Whether a shard location is used in a seed is decided only by that seed's `valid_locations`. The game adds no extra gating. In particular, the game does not stop the seed from listing these locations when `shard_item_randomization` is off.
- FR-011. Looking up a location by level and instance for the existing kinds returns the same result as before. This includes boss levels, which now also hold a shard location.
- FR-012. Awarding mirror shards on boss defeat is unchanged, with the option on or off.

## 7. Product Behavior

The ten locations, in tower order (the order of the existing shard items):

| Order | Location name | ID | Realm data file | Boss level | Boss level title |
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

- The boss level is each realm's level whose record names a boss. The Battlefield's Citadel (H4) also has a boss, but its tower order (11) has no shard item and no location.
- The names are deliberately different from the item names ("Mirror Shard - Town"), so an item and a location are never confused.
- Behavior with the option off is vanilla. With the option on, this story changes nothing the player sees.
- Idempotency: regenerating the table and the export gives byte-identical output for every existing row.

## 8. Data Model

One new location kind, using the existing location record. Fields for a shard location:

| Field | Value |
|-|-|
| Name | `<Realm> - Mirror Shard` |
| Archipelago ID | 25508 to 25517, in tower order |
| Local game instance ID | -1 (it is not a placed object in a level) |
| Level | The boss level's folder name in the table (such as LEVELG5). The exported copy holds the level's title (such as "Lich"), as for the other kinds. |
| Minimum players | 0 |
| Realm | The realm data file of the boss's realm. This differs from the crystal rows, whose realm is where the crystals are found. |
| Type | A new value, the next unused one after the existing kinds (see section 20) |

IDs are permanent once released.

## 9. Integrations and Dependencies

- **Archipelago world (external):** reads the exported location list. It adds the shard locations to its location set. It is outside this repository. This story only makes the export correct and complete.
- **Seed slot data:** the existing `valid_locations` list decides which locations a seed uses. It is read as today.
- **Existing generator:** produces the location table, the level table and both exported lists from the unpacked game data.
- **Prior effort:** assumes the ten shard items (IDs 1084 to 1093) and the `shard_item_randomization` option already exist.

## 10. Technical Architecture

- The location table is a generated file read by the client. The generator already adds non-level locations (beat level, crystal type), so it also adds the shard locations. A new section after the crystal rows keeps the ID order intact.
- The generator learns each realm's boss level from the unpacked realm data (the level whose record names a boss), rather than a hard-coded list, and the generator fails loudly if a realm has no boss level or more than one that qualifies. It already treats the tower, secret and test realms as non-randomized.
- The new location kind gets a new type constant next to the existing kind constants. It is documented as table-only.
- Existing consumers of the table select by kind. The scouting and in-level replacement passes only handle named kinds, so a new kind falls outside them. This must be confirmed (see section 17).
- No new slot data key, no new runtime state, no networking change.

## 11. Technology Recommendations

- **Required:** the existing generator, location table format and exported list format.
- **Preferred:** following the way beat-level and crystal-type locations were added (a distinct type, instance -1, generated rows).
- **Recommended alternatives:** none.

## 12. Security and Privacy

No new data, secrets, network calls or permissions. Not applicable beyond the generator keeping its rule of refusing names that cannot be written safely into a string.

## 13. Performance and Scalability

Ten extra rows in a table of about three thousand. No measurable effect expected. No targets are set.

## 14. Reliability and Failure Handling

- If the generator cannot find exactly one boss level for a shard realm, it stops with a clear message and writes nothing.
- If a seed's `valid_locations` contains an ID that is not in the table, the existing behavior applies. If it omits a shard ID, that location is simply unused.
- Existing IDs must not move. A comparison of old and new exports must show no difference apart from the ten additions.

## 15. Observability

None new. No logging or detection is added, because nothing detects these locations yet.

## 16. Configuration and Environment

No new configuration. The existing `shard_item_randomization` option is unchanged and is not read by any new code in this story.

## 17. Implementation Considerations

- **Lookup collision.** The level-and-instance lookup matches on level plus instance ID. Shard locations use instance -1, as beat-level locations do, and both would now sit on the same boss level. Before adding rows, check that nothing looks locations up with instance -1, and that boss-level lookups for real instances are unaffected (FR-011).
- **New type value must not leak into swapping.** Check the scouting and in-level replacement passes (they filter by named kinds) so that the new kind is ignored there (FR-005).
- **Existing test that will change (breaking change, approved).** The developer replied "I UNDERSTAND — this is a breaking change." for exactly this test: the location lookup test in `tests/engine/archipelago/ArchipelagoProgressionTests.cpp` that expects ID 25508 to be absent. After this story 25508 is the Town shard location, so the assertion must change. Only that assertion may change. The pull request description must flag the break. The ID is still absent in the lookup tests for the test levels (31001, 31501).
- **Other existing tests to re-check, not expected to break.** The crystal tests that put 25508 in a seed's valid list work because gate 9 has no location, and the generator test that lists the crystal IDs checks the type, not the whole table. If any test asserts the total number of locations or the full set of exported IDs, it would also be affected, and the developer must be asked before it is changed.
- **Regeneration.** Run the generator, then confirm no existing row changed.
- **Documentation.** Update the generator's documentation block, the kind comment beside the type constants and the header comment written into the generated table, so that all of them list the new kind. Mark the related plan notes if they refer to the location count.
- **Process.** Commit as a conventional commit with a Jira reference. No Jira ticket has been supplied yet.

## 18. Acceptance Criteria

Each criterion has a test strategy. All are automated.

| # | Criterion | Strategy | Type |
|-|-|-|-|
| AC-1 | The table has exactly ten mirror shard locations, with the names and IDs in section 7. | Unit test over the table, by ID and by name | Automated |
| AC-2 | IDs are 25508 to 25517 in tower order and are unique. Nothing else uses them. | Unit test plus the generator's duplicate-name check | Automated |
| AC-3 | Each shard location's level is its realm's boss level, and its realm is the boss's realm file. | Unit test on a few rows (first, a province, Temple, Underworld) plus a generator test on all ten | Automated |
| AC-4 | The new type value differs from every existing kind, and shard locations are not returned by the scouting or item-swap selection. | Unit test with every toggle on and all ten IDs valid | Automated |
| AC-5 | The exported location list contains the ten locations with matching names, IDs, realm and boss level title. | Generator test over the exported file | Automated |
| AC-6 | Regenerating leaves every existing row and every existing ID unchanged, and gives identical output when run twice. | Generator test and a before/after comparison | Automated |
| AC-7 | There is no Battlefield mirror shard location. | Table test | Automated |
| AC-8 | Looking up a level's real instances returns the same locations as before, including in the ten boss levels. | Unit test on the lookup | Automated |
| AC-9 | With the option off or on, awarding shards on boss defeat is unchanged. | Run the existing shard and boss-sequence tests unchanged | Automated |
| AC-10 | A seed listing a shard ID is accepted, and a seed omitting it is also accepted. | Unit test with `valid_locations` fixtures | Automated |

Edge cases covered: the Temple and Underworld (two-level realms where the boss level is the second), the Dream (boss is not the last numbered level), the Battlefield (excluded), a missing or duplicated boss level in the generator input (fails loudly).

## 19. Requirements Traceability

| Requirement | Origin |
|-|-|
| FR-001, FR-009 | Intent: one location per vanilla shard. Developer: same numbers as the vanilla shards. |
| FR-002 | Developer decision: name is `<Realm> - Mirror Shard`. |
| FR-003, section 8 level | Developer decision: the level is the boss level. |
| FR-004 | Developer decision: continue right after the crystal block. |
| FR-005, FR-010, FR-012 | Intent: flag on means locations exist; flag off means vanilla. Detecting, sending and applying are out of scope. |
| FR-007, FR-008 | Existing project convention: generated table plus exported list. |
| FR-011 | Engineering risk found while reading the lookup. |

## 20. Decisions and Assumptions

### Confirmed decisions

- D1. Ten locations, one per mirror shard item, in tower order. No Battlefield location.
- D2. IDs 25508 to 25517, directly after the crystal block.
- D3. Name format `<Realm> - Mirror Shard`.
- D4. The location's level is the realm's boss level.
- D5. The locations always appear in the table and export. The seed's `valid_locations` decides use. No extra client gating.
- D6. Detecting, sending and applying are later stories.
- D7. The existing test that expects ID 25508 to be absent may change (developer approval recorded in section 17).

### Assumptions (low impact)

- A1. The new type value is 8, the next unused value. If another change takes 8 first, use the next free one. Only the number changes.
- A2. The "realm" field is the boss's realm file (TOWN, MOUNT, CASTLE, SKY, FOREST, DESERT, ICE, DREAM, TEMPLE, HELL). If the world wants the crystal convention instead, only the realm field changes.
- A3. Minimum players is 0 and the instance ID is -1, as for beat-level and crystal-type locations.
- A4. The exported copy holds the boss level's title in its level field, as for other kinds.
- A5. The vanilla award runs for every boss, including the Temple and Underworld bosses, through the same boss-defeat path. This was read from the code but not run in the game.
- A6. The generator's boss level is the one realm level whose record names a boss. This was confirmed from the realm data for all ten realms.

## 21. Open Questions

There are no known open questions.
