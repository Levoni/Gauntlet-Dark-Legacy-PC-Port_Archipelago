# Spec: Gargoyle Mini-Boss Key Drop Randomization
Source intent: `intent.md` (same folder). Plane ticket GAUNTLETDA-2.

## 1. Overview
In the retail game, a Gargoyle mini-boss that carries no pickup leaves a Gargoyle key of its own form (Serpent, Eagle or Lion) when it dies. These keys are not placed items in the level data, so they are not locations today. The earlier feature `11-2-2026_gargoyle-key-randomization` randomized only the Gargoyle keys lying on the floor (locations named `... - Gargoyle Key n`).

This feature makes the mini-boss key drop a location. When the Gargoyle key randomization setting is on, each such mini-boss is a location that holds whatever item the Archipelago seed placed there. The mini-boss drops that item instead of its key. When the player picks it up, the location's check is sent. With the setting off, nothing changes.

## 2. Goals
- Every key-dropping Gargoyle mini-boss becomes a location when the setting is on.
- The mini-boss drops the item the seed assigned to its location.
- The location's check is sent when the dropped item is picked up.
- Death and Time Bomb items (the exploding chest) are handled where they cannot be dropped as a pickup.
- With the setting off, behavior is exactly as today.

## 3. Non-Goals
- Mini-bosses that do not leave a Gargoyle key: Golems, Generals, and Gargoyles carrying another pickup.
- Floor-pickup Gargoyle keys. They keep their existing locations and behavior.
- Other drop sources, other location kinds, and gating of the in-game gargoyle gates.
- A permanent in-game form for the exploding chest (Time Bomb). The poison apple is a placeholder.
- New item kinds. No item is added to the item table.
- Deciding which locations a seed treats as valid. The client honors the seed's valid-location set.

## 4. Users and Personas
- **Archipelago player:** Defeats Gargoyle mini-bosses and expects a randomized drop and a check.
- **Seed author / AP world maintainer (indirect):** Must publish the new locations and honor the setting on the server side. The client cannot work without that.

## 5. User Experience
### 5.1 Setting off
The mini-boss dies and leaves its vanilla key. No Gargoyle location is active, scouted, or checked.

### 5.2 Setting on, valid location, normal item
1. The player defeats a key-dropping Gargoyle mini-boss.
2. At the end of its death, it drops the seed-assigned item, shown with that item's art, where the key would have appeared.
3. A party member picks it up. The check for `{Realm Name} - {Level Name} - Gargoyle {number}` is sent.
4. The item reaches the player as an item from the server, as for other locations.

### 5.3 Setting on, valid location, Time Bomb item (exploding chest)
The mini-boss drops a poison apple (Rotten Apple, record `GAPPLE`) instead. Picking it up sends the check. This is temporary.

### 5.4 Setting on, valid location, Death item
The Gauntlet Death enemy spawns where the drop would have appeared. There is no pickup, so the check timing follows Section 7 (Death rule).

### 5.5 Setting on, location not valid, or no usable assignment
The mini-boss leaves its vanilla key, as for floor keys when the seed assigns nothing usable. The key it leaves does not send a check.

### 5.6 Other edge cases
- The party leaves the dropped item uncollected: no check is sent.
- The player reconnects or re-enters the level: a location already checked is not re-sent.
- Not connected: the mini-boss drops its vanilla key and play continues.

## 6. Functional Requirements
- **FR-001:** The set of mini-boss locations shall be the Gargoyle mini-bosses that leave a Gargoyle key in the vanilla game. Gargoyles that carry a placed pickup are excluded.
- **FR-002:** Each mini-boss location shall be named `{Realm Name} - {Level Name} - Gargoyle {number}`, numbered per level in the order of the mini-bosses in the level data, starting at 1.
- **FR-003:** Each mini-boss location shall have a stable Archipelago id that does not change any existing location id.
- **FR-004:** A mini-boss location shall be active only when all of these hold: Archipelago mode is selected, the Gargoyle key randomization setting is on, and the location is in the seed's valid-location set.
- **FR-005:** The setting shall be the existing slot setting `gargoyle_key_randomization` (confirmed decision). Its parsing, default off, and per-connection reset stay as they are.
- **FR-006:** When active and the seed's assigned item resolves to a known item, the mini-boss shall drop that item at the end of its death instead of its vanilla key. The dropped pickup shall show that item's art, using the same art path as other randomized floor pickups.
- **FR-007:** When the assigned item is the Time Bomb (the exploding chest), the mini-boss shall drop a poison apple (`GAPPLE`).
- **FR-008:** When the assigned item is Death, the Death enemy shall spawn where the drop would have appeared, with Death's normal behavior.
- **FR-009:** Picking up the dropped pickup, including the poison apple, shall send the location's check once. The pickup shall be tied to its mini-boss location even though it is not a level-layout item.
- **FR-010:** For Death (FR-008), the check shall be sent when Death spawns, once, reported as not handed to the player (confirmed decision).
- **FR-011:** When the location is not active (FR-004) or the assignment is unusable, the mini-boss shall leave its vanilla key and send no check.
- **FR-012:** Active mini-boss locations shall be included in the scout request so assignments resolve. Inactive ones shall not be scouted.
- **FR-013:** The feature shall not change the behavior of floor Gargoyle keys, other mini-bosses, or any other location kind.
- **FR-014:** Mini-boss locations shall respect the party-size rules already used for placed enemies, so a location exists only when its mini-boss appears for that party size. (Assumption A2.)

## 7. Product Behavior
- **Eligibility:** active iff Archipelago mode is selected AND `gargoyle_key_randomization` is on AND the location is valid. Otherwise vanilla.
- **Drop:** one drop per mini-boss death, at the position and time the vanilla key would appear. The existing throw/arc of the dropped bag is kept.
- **Pickup substitution:** the Time Bomb (exploding chest) drops a poison apple (Rotten Apple, `GAPPLE`). This is the same stand-in floor pickups already use for a Time Bomb. It is temporary.
- **Death rule:** Death leaves no pickup, so its check is sent when it spawns, the same principle as a randomized barrel that releases Death. The server's echo of the item is still applied to the player.
- **Check timing:** all other items send the check on pickup. Defeating the mini-boss alone sends nothing.
- **Idempotency:** a check for an already-checked location is ignored by the existing sending path. A mini-boss dies once per level visit.
- **Rewind:** a check shall not be sent from a speculative or rewound evaluation of the death. It is sent only on the committed path.

## 8. Data Model
- **Mini-boss location:** a new location row: name, Archipelago id, realm, level, minimum players, a new location type (Gargoyle mini-boss), and the mini-boss's index in the level's item instances.
- **Location type:** a new type value. Existing type values do not change.
- **Link from pickup to location:** an in-memory association from the dropped pickup to its mini-boss location, for the lifetime of the level visit.
- **Valid locations, assignment cache, setting flag:** existing structures, extended to cover the new type.
- The generated location table and its JSON copy for the AP world gain the new rows. No persistent save data is added.

## 9. Integrations and Dependencies
- **Archipelago world (server side):** must define the same new locations (same names and ids) and place items there. Direction: the world publishes valid locations and assignments, and the client scouts and checks them. Failure behavior: if the world does not list a location as valid, it stays vanilla.
- **Location-table generator:** produces the new rows from the level data. See Section 17.
- **Item table:** already has Death, Time Bomb (id 1070) and Rotten Apple. No new item is needed.
- **Existing check sender:** `checkLevelLocation` and the pickup check path. Gates stay as they are: connected, type enabled, valid location.

## 10. Technical Architecture
No new components. The behavior extends existing pieces:
- **Location generation:** extend the location table generator so each key-dropping mini-boss yields a row after the existing ids in its level block. Regenerate the table and the AP world copy.
- **Location types and setting gate:** add the new type and gate it with the existing Gargoyle key toggle plus the valid-location set.
- **Level load override:** in the per-level override pass, resolve each active mini-boss's assigned item and record it against that mini-boss. This follows the floor-key and runestone override pattern.
- **Drop path:** the point where a dying Gargoyle with no carried pickup leaves its form-named key. It shall drop the assigned item's pickup, the poison apple, or spawn Death instead, and tie the pickup to the location.
- **Check path:** extend the taken-pickup resolution so a pickup tied to a mini-boss location reports that location. Add the Death-at-spawn report, patterned on the barrel Death report.
- **Mini-boss identity:** the statue/placement already carries a source layout instance index for Death statues. The same kind of identity is needed for Gargoyle placements so a dying Gargoyle maps to its location.
- Everything runs on the game thread, like the existing checks.

## 11. Technology Recommendations
- **Required:** Existing C++ client and tooling (Python generator), existing conventions.
- **Preferred:** Reuse the floor-key override, scouting, art pre-pass, check-sending, and test helpers.
- **Recommended Alternatives:** None.

## 12. Security and Privacy
No new surface. Slot data and location ids come over the existing authenticated connection. Malformed or missing slot data degrades to vanilla. No new data is stored or sent beyond location ids already sent for other checks.

## 13. Performance and Scalability
Negligible. At most a handful of additional locations per level and one extra branch at a gargoyle's death.

## 14. Reliability and Failure Handling
- Missing or malformed setting: off, vanilla.
- No assignment cached, unknown item, art unavailable: vanilla key drops, a warning is logged, as for floor keys.
- Disconnected: vanilla key, no check, play continues.
- Rewound death: no stale check (Section 7).
- A mini-boss whose drop cannot be created (for example a refused Death spawn): no check is sent.

## 15. Observability
Reuse existing log levels: an info summary of applied and vanilla mini-boss overrides per level, a warning when a drop falls back to vanilla, and the existing log of sent checks. No new metrics.

## 16. Configuration and Environment
No new settings. The only input is the existing per-seed slot setting `gargoyle_key_randomization`.

## 17. Implementation Considerations
- Location ids shall be appended within each level's id block so no existing id moves. The client table and the AP world must be updated and released together.
- The generator's rule for which Gargoyle placements leave a key must match the game's rule (placed Gargoyle that claims no pickup), including the party-size rule. Verify against the game's runtime result.
- Existing tests are the API contract. Floor-key, barrel, and chest tests must pass unchanged. Add tests beside the existing Archipelago override and check tests.
- Update the docs in `Doc/` that describe gargoyle-key randomization and check timing.
- Project gates apply: type check, lint, format, tests, 85% coverage on touched files.

## 18. Acceptance Criteria
- [ ] Setting off: every Gargoyle mini-boss leaves its vanilla key, and no mini-boss location is scouted or checked.
- [ ] Setting on, valid location: the mini-boss drops the assigned item with that item's art.
- [ ] Picking up the dropped item sends that location's check once, and not before.
- [ ] Defeating the mini-boss without picking up the drop sends nothing.
- [ ] Time Bomb (exploding chest) assigned: a poison apple drops, and picking it up sends the check.
- [ ] Death assigned: the Gauntlet Death enemy spawns where the drop would appear, and the check is sent once at spawn, marked not handed to the player.
- [ ] Setting on, location not valid, or no usable assignment: the vanilla key drops and nothing is sent.
- [ ] Location names follow `{Realm Name} - {Level Name} - Gargoyle {number}` and no existing location id changes.
- [ ] Floor Gargoyle keys, other mini-bosses, and other location kinds behave as before.
- [ ] A rewound or uncommitted death sends no check.
- [ ] Reconnecting resets and reapplies the setting, and an already-checked location is not re-sent.

## 19. Requirements Traceability
| Requirement | Origin |
|-|-|
| FR-001, FR-002 | Ticket: new mini-boss locations in the stated name format; user: only key-dropping Gargoyles |
| FR-004, FR-005 | Ticket: "when the slot setting is on"; user: reuse the existing key |
| FR-006 | Ticket: any Archipelago item can drop from the mini-boss |
| FR-007 | Ticket: exploding chests drop a poison apple for now; user: the exploding chest is the Time Bomb item, and the substitution applies only to it |
| FR-008 | Ticket: Death spawns where the item would drop; user: it is the Gauntlet enemy |
| FR-009 | User: check is sent when the dropped item is picked up |
| FR-010 | User-confirmed Death timing, following the barrel Death spec |
| FR-011, FR-013 | Intent: setting off keeps vanilla; scope limited to key-dropping mini-bosses |
| FR-003, Section 17 | Existing id scheme (ids never move) |

## 20. Decisions and Assumptions
### Confirmed Decisions
- Only Gargoyle mini-bosses that drop a Gargoyle key are in scope (user).
- With the setting off, mini-bosses drop their keys as today (user).
- The check is sent when the dropped item is picked up (user).
- The exploding chest is the existing Time Bomb item. It drops a poison apple, and only it gets this substitution (user).
- Death means the Gauntlet Death enemy, spawned where the drop would appear (user).
- With the setting on, Gargoyle keys are multiworld items and the mini-boss kills are locations (user).
- The existing slot setting `gargoyle_key_randomization` is reused, because this is an enhancement of that feature (user).
- Death's check is sent when Death spawns, since there is nothing to pick up, matching randomized barrels (user).

### Assumptions
- **A1:** Mini-boss numbers are assigned per level in the order of the mini-bosses in the level data. If the AP world numbers them differently, names would mismatch.
- **A2:** A location exists only when its mini-boss exists for the current party size, as with other placed enemies. If the AP world lists locations that a party size never shows, those checks could not be reached.
- **A3:** The Death, Time Bomb and poison-apple cases use the existing Death, Time Bomb and Rotten Apple item records.
- **A4:** Items belonging to other players drop as the existing generic Archipelago item, as for other randomized floor pickups.

## 21. Open Questions
There are no known open questions. The setting name, Death check timing, and the exploding chest item are confirmed.
