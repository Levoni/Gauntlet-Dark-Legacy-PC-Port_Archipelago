# Spec: Runestone Location Randomization

Source: `intent.md` in this folder. Scope: single feature, one `Spec.md`.

## 1. Overview
In an Archipelago run, standing runestones in levels become randomized locations. When a runestone's location is in the seed, the world pickup is replaced by the item the multiworld assigned to that location. This extends the existing chest item swap to a second pickup type.

Only the in-game replacement is delivered. Picking up a randomized runestone does not send a location check to the multiworld (deferred to a later effort).

## 2. Goals
- G1. Randomized runestone locations show and behave as their assigned Archipelago item.
- G2. The seed's `valid_locations` slot data alone decides which runestone locations are randomized.
- G3. Everything not randomized stays vanilla, including runs not in Archipelago mode.
- G4. Chest and barrel behavior is unchanged.

## 3. Non-Goals
- Sending location checks on pickup.
- Randomizing other standing pickups (food, treasure, keys, potions, power-ups, gargoyle keys, legend items) or barrels.
- Adding or changing runestone rows or location ids in the location mapping.
- Giving progression items (shards, level or realm unlocks) any progression effect on pickup. That is handled in a later effort.
- Changes to the Archipelago world or seed generation.

## 4. Users and Personas
- **Archipelago player (solo or party):** starts an Archipelago run and plays levels. Sees and picks up the replaced items. No permissions or setup beyond existing Archipelago connection.

## 5. User Experience
**Journey A: randomized runestone, replacement is an ordinary item**
- Start: connected Archipelago run, seed lists the runestone location as valid, the item has been assigned to the player's own slot.
- Action: player loads the level and walks up to the standing item.
- Response: the pickup is shown as the assigned item in place of the runestone, at the same position and with the same party-size visibility. Collecting it has the same effect as that item does anywhere else in the game. No vanilla runestone is granted.

**Journey B: replacement is Death**
- The runestone is replaced by a Death placed at the runestone's position in a frozen state. It stays frozen until players touch it, as vanilla frozen Death placements do. No runestone is shown or granted.

**Journey C: replacement is a Time Bomb**
- The runestone is replaced by a Rotten Apple (the in-game "bad apple") for now.

**Journey D: replacement is a progression item (shard, level unlock, realm unlock)**
- It is shown as an Apple and heals on pickup. It grants no progression effect. This is intended.

**Journey E: replacement is a runestone**
- Vanilla pickup rules apply. If the party already holds that rune, the pickup is refused and the item stays lying, as in vanilla.

**Journey F: stays vanilla**
- The vanilla runestone appears and is granted normally when any of these holds: the location is not in the seed's valid locations, no usable valid-location data was received, the assigned item belongs to another player's slot, the assignment is unknown or has not arrived by the time the level loads, the assigned item name is not recognized, or the replacement's art is unavailable. Not in Archipelago mode also stays vanilla.

## 6. Functional Requirements
- FR-001. A runestone location is randomized only if it has a runestone entry (type 3) in the location mapping and its id is in the seed's valid locations.
- FR-002. Valid runestone locations are included in the set of locations the client asks the server to reveal assignments for, alongside chest locations.
- FR-003. For each randomized runestone whose assignment is available at level load and belongs to the player's own slot, the standing runestone in that level (matched by the mapping's level and instance id) is replaced by the assigned item.
- FR-004. The replacement keeps the runestone's position, floor placement, and party-size visibility rule.
- FR-005. The vanilla runestone is not granted when the pickup was randomized.
- FR-006. An ordinary item (gold, keys, food, potions, weapons, armor, power-ups, scroll, legend items, gargoyle keys, runestones) acts on pickup as it does elsewhere in the game.
- FR-007. A progression item is shown as an Apple and heals on pickup, with no progression effect.
- FR-008. If the assigned item is Death, a Death enemy is placed at the runestone's position in a frozen state until players touch it, and no runestone pickup remains.
- FR-009. If the assigned item is a Time Bomb, a Rotten Apple replaces the runestone.
- FR-010. Any case in Journey F leaves the runestone vanilla and does not block the level from loading.
- FR-011. A run not in Archipelago mode behaves exactly as before.
- FR-012. Chest and barrel randomization are unchanged, including the chest-only scouting counts and messages in logs where they refer to chests.

## 7. Product Behavior
- **Timing:** Assignments arrive asynchronously after connection. A runestone is replaced only if its assignment is present when the level loads. A late reply leaves it vanilla for that load, matching chest behavior. A later reload of the level picks it up.
- **Consistency:** Within a level load, a given runestone is either fully vanilla or fully replaced.
- **Reversibility:** None needed; replacement is per level load and not persisted.
- **Idempotency:** Reloading a level re-applies the same replacements for the same seed and slot.
- **Other game systems:** Systems that look for a standing runestone in the level (rune hints, level exit speech, rune scans) will not find one when it was replaced. The implementation plan must check that each tolerates a level with no standing runestone.

## 8. Data Model
- **Location mapping row (existing, unchanged):** name, Archipelago id, local instance id, level, minimum players, realm, type. Type 3 rows: 13 runestone locations, one each in Town - Fields, Town - Mausoleum, Mountain - Valley, and the other levels listed in the mapping.
- **Seed valid locations (existing):** set of location ids from slot data. Empty and "not received" mean nothing is randomized.
- **Location assignment (existing):** location id to assigned item name and owning player slot, filled from the server's reveal.
- **Item mapping (existing):** assigned item name to in-game record. Death and Time Bomb need special handling here (FR-008, FR-009). Nothing is persisted by this feature.

## 9. Integrations and Dependencies
- **Archipelago server (existing connection):** the client asks it to reveal item assignments for valid locations. Adding runestone ids enlarges that one request. Only ids the seed reports as valid may be requested, because the server rejects requests with unknown ids. Failure behavior: no assignment arrives, runestones stay vanilla.
- **Item art archives:** replacement items such as runes and legend items may need art from another realm's archive. Existing art-reachability rules apply, and unavailable art leaves the runestone vanilla.

## 10. Technical Architecture
- The chest swap works in three chest-only places today: choosing locations to reveal, visiting a level's locations to apply assignments, and preloading art for assigned items. Each must also cover runestone locations without altering chest results.
- Standing pickups are owned by the placed-items component, which has no Archipelago hook. Rather than patch that component, the level's runestone layout entry (matched by level and instance id) is pointed at the assigned item's record before pickups and opponents are bound. The existing loaders then build the pickup, or for Death the vanilla frozen statue, with their normal save/rewind and state-digest handling. The runestone's position, rotation, and minimum-players value are kept.
- Death uses vanilla's existing placed-enemy statue and its wake-on-touch behavior as is; no new frozen logic is created.
- A Death that the vanilla opponent loader cannot place is logged by that loader and leaves no runestone. This is the one case where the "stay vanilla" rule cannot apply.

## 11. Technology Recommendations
- **Required:** existing C++ engine components and the existing Archipelago client. No new libraries.
- **Preferred:** mirror the chest swap pipeline, logging style, and test seams (cached assignments, ingested valid locations).

## 12. Security and Privacy
No new security or privacy surface. Slot data and server replies are already untrusted input and are parsed defensively. Unknown ids or names must never crash a level load.

## 13. Performance and Scalability
13 runestone locations at most are added to one reveal request and one per-level pass. No measurable impact expected. No numeric targets are set.

## 14. Reliability and Failure Handling
- Missing slot data, malformed slot data, missing assignment, other player's item, unknown item, or missing art: runestone stays vanilla, with a trace-level reason, and loading continues.
- Duplicate-rune refusal follows vanilla behavior.
- Failure to place a frozen Death: the vanilla opponent loader logs it and no runestone remains (see section 10).

## 15. Observability
- Info log per replaced runestone in the existing swap format: location name, what it was, what it is now.
- Info summary per level of runestones replaced versus left vanilla.
- Trace log with the reason for each runestone left vanilla.
- Warn when art or a Death placement is unavailable.

## 16. Configuration and Environment
No new settings. Behavior is driven by the existing Archipelago mode selection and the seed's slot data.

## 17. Implementation Considerations
- **Existing tests are the API contract.** No existing test needs to change: the one that checks "valid ids that are not known chests" uses an id absent from the table. The developer gave the breaking-change phrase in case one does; if an existing test fails, stop and report it rather than editing it. Chest swap and item table size and uniqueness tests must not change.
- Jira: no ticket exists, and the developer directed that work be committed to the current branch.
- The client's comment that only chests take part in swapping, and the progression-items spec text that calls runestones "table-only", are out of date once this ships and must be updated.
- The Fortress runestone has a minimum-players value of 0, and the other 12 have 1. Visibility must match the vanilla pickup for each.
- Only the Fields runestone instance id was confirmed against level data. The plan should verify the other 12.

## 18. Acceptance Criteria
- [ ] AC-1. With a runestone location in the valid set and an own-slot assignment present at load, the level shows the assigned item at the runestone's position and no vanilla runestone.
- [ ] AC-2. Picking up that item has that item's normal in-game effect and does not grant a runestone.
- [ ] AC-3. A runestone location not in the valid set is vanilla and grants the runestone.
- [ ] AC-4. With no valid-location data received, or malformed data, all runestones are vanilla.
- [ ] AC-5. An assignment to another player's item leaves the runestone vanilla.
- [ ] AC-6. A missing or unknown assignment, or unavailable replacement art, leaves the runestone vanilla and the level loads.
- [ ] AC-7. Assigned Death results in a frozen Death at the runestone position that stays frozen until players touch it, with no runestone present.
- [ ] AC-8. Assigned Time Bomb results in a Rotten Apple at the runestone position.
- [ ] AC-9. An assigned progression item appears as an Apple, heals on pickup, and grants no progression effect.
- [ ] AC-10. An assigned rune the party already holds is refused and left lying.
- [ ] AC-11. The replacement shows only to the party sizes that would have seen the vanilla runestone.
- [ ] AC-12. Nothing is sent to the Archipelago server when a randomized runestone is picked up.
- [ ] AC-13. Without Archipelago mode, runestones behave as before.
- [ ] AC-14. Chest swaps and barrels behave as before, and their existing tests pass unchanged.
- [ ] AC-15. Rewinding or restoring a checkpoint in a level with a replaced runestone restores the same state.
- [ ] AC-16. Levels with a replaced runestone still complete, with rune hints and exit speech working.

## 19. Requirements Traceability
| Requirement | Origin |
|-|-|
| FR-001, FR-003, FR-005, FR-010 | Intent; user answers 1 and 2 |
| FR-002 | Required by existing chest-only reveal behavior (code investigation) |
| FR-006, FR-007 | User decision: progression items heal with no effect |
| FR-008 | User decision: frozen Death |
| FR-009 | User decision: Rotten Apple stand-in |
| Journey E | User decision: vanilla duplicate-rune behavior |
| Journey F, other player's item | User decision: same as chests |
| AC-12 | User note: no check sending now |

## 20. Decisions and Assumptions
**Confirmed decisions**
- Replace the runestone with the assigned item; no vanilla runestone granted.
- Not-valid locations stay vanilla.
- No check sending in this effort.
- Other players' items leave the runestone vanilla.
- Death spawns frozen at the runestone position. Time Bomb becomes a Rotten Apple. Progression items heal only.
- Duplicate rune pickup follows vanilla refusal.
- Commit to the current branch; no Jira ticket.

- "Bad apple" means the Rotten Apple item (record GAPPLE). Confirmed.
- A late scout reply leaves the runestone vanilla for that level load, as chests do. Confirmed.
- The frozen Death reuses vanilla's existing wake-on-touch behavior. No new frozen or wake logic may be created. If the implementation plan finds no reusable vanilla mechanism, that is raised with the developer rather than invented. Confirmed.

**Assumptions**
None outstanding.

## 21. Open Questions
There are no known open questions.
