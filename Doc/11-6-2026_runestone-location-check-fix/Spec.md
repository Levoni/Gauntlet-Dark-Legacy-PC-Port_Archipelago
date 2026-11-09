# Spec: Report Archipelago Location Checks for Currency-Type Floor Pickups (Runestone Fix)

Source intent: `intent.md` in this folder.

## 1. Overview

In Archipelago mode, some floor pickups are "locations". Picking one up must report a location check to the Archipelago server. Runestone locations are swapped at level load for the item the multiworld assigned to them. When the assigned item is **Gold or a Key/Keyring**, picking it up never reports the location check. The player receives the item locally, but the server hears nothing and no local log is written.

This was observed at the Town - Fields runestone (location id 62, assigned a keyring).

Code reading shows the cause. The pickup handler sends Gold and Key pickups down a separate "currency" path that returns before the step that reports floor locations. All other item types pass that step and report correctly. The report step is shared with other floor location types, so the same gap affects them whenever their assigned item is Gold or Keys.

This was established by reading the code. It has not been reproduced at runtime. The first verification step is to reproduce it with an automated test.

## 2. Goals

- G1. Picking up any runestone location reports its location check to the Archipelago server, whatever item the location was swapped to, including Gold and Keys.
- G2. The check produces the same kind of local log entry as other location checks.
- G3. The check is reported once per location, only when the pickup is actually taken.
- G4. Existing behavior (chest checks, other item types, local item granting) is unchanged.

## 3. Non-Goals

- Receiving items from Archipelago (out of scope now and later).
- Changes to chest, beat, crystal, or shard location reporting.
- Changes to how the replacement item is chosen, shown, or granted locally.
- Changing log verbosity levels for location checks. Chest and floor checks keep their current level.
- New Archipelago connection, scouting, or reconnect behavior.

## 4. Users and Personas

- **Player (single or multi-character party) in Archipelago mode:** expects each pickup location to count as checked in the multiworld.
- **Multiworld partner and server host:** needs the server to receive checks so items reach other players and progression logic works.
- **Maintainer or tester:** uses logs and the server log to confirm checks were sent.

## 5. User Experience

**Primary journey (Fields runestone with Keyring)**
- Start: Connected to the server, in Town - Fields, runestone location swapped to a keyring.
- Action: The player picks up the item.
- Response: The player gets the keyring as before. The game logs a location check for id 62. The server receives the check.
- Result: Location 62 is checked on the server.

**Alternative paths**
- Not connected, or not in Archipelago mode: no check is sent. Pickup behaves as today.
- Location not in the seed: the runestone stays vanilla and no check is sent.
- Pickup refused (for example a full key inventory or ineligible collector): nothing is reported. The player can try again, and the check is reported when the pickup is eventually taken.
- Already-checked location (same session or restored session): not sent again.
- Multi-character party: the check is reported once, however many characters are present.

## 6. Functional Requirements

- FR-001. When a pickup that is a randomized runestone location is taken and its assigned item is Gold, Keys, or a Keyring, the game reports that location's check.
- FR-002. The report happens only after the pickup is accepted and taken. A refused pickup, or one rejected before being taken, reports nothing.
- FR-003. The report uses the same resolution as other floor locations: the level and the pickup's instance identify the location. The type toggle, seed validity, connection state, and once-only rule apply.
- FR-004. Runestone locations whose assigned item is any other type (potion, food, powerup, scroll, and so on) keep reporting as they do today, exactly once.
- FR-005. A Gold/Keys pickup that is not a location (ordinary floor gold or keys, or a location not in the seed) reports nothing and behaves exactly as today.
- FR-006. All 13 runestone locations are covered, not only Town - Fields.
- FR-007. Pickup effects for Gold and Keys are unchanged: currency amounts, help messages, cards, sounds, theft barks, and challenge coin events.
- FR-008. A location check is written to the local log with the same level and wording as other location checks.

## 7. Product Behavior

- **Ordering:** The check is reported when the pickup is judged as taken, before or alongside granting effects. A later failure in a purely cosmetic step (for example a publishing failure for a card or sound) must not decide whether the location counts as taken; it follows the existing accepted/refused decision of the pickup.
- **Idempotency:** The existing once-per-session dedupe applies. Repeated pickup attempts, or a pickup re-evaluated after being refused, do not produce duplicate sends.
- **Speculative evaluation:** Pickups may be evaluated speculatively (rewind or prediction). Reporting must happen only on the committed pass, as for chests, so a rewound pickup never reports twice or reports a pickup that is later undone. The implementer must confirm how the current non-currency path guarantees this and match it.
- **Reversibility:** A sent check cannot be recalled.

## 8. Data Model

No new data. Existing concepts:
- Location: id, level, type (runestone = 3), game instance id. Generated from `assets/archipelago/archipelago_locations.json` via `tools/archipelago`.
- Checked-locations set: per session and seed, already persisted. Not changed.

Runestone locations (13): Town - Fields (62), Town - Mausoleum (1565), Mountain - Valley (2520), Castle - Armory (7050), Sky - Docks (9090), Sky - Mothership (10129), Forest - Roots (11571), Desert - Ruins (13574), Ice - Camp (16604), Ice - Mine (17095), Dream - Nightmare (20116), Dream - Illusion (20566), Battlefield - Fortress (24588).

## 9. Integrations and Dependencies

- **Archipelago server:** receives location checks from the game client. Direction: game to server. Failure behavior is the existing one (warn if not connected, error if the send fails).
- **Existing shared location resolver and client check method:** reused as is. No change to their behavior.

## 10. Technical Architecture

- The fix belongs in the party pickup handling, on the path that takes Gold and Keys. That path must trigger the same location reporting that the generic path triggers after a pickup is accepted.
- The reporting step must keep using the shared location resolver so the toggle, seed validity, and dedupe rules stay in one place.
- Preferred approach (recommendation): report from a single point that every accepted pickup passes through, so a new pickup path cannot skip it. The alternative is adding the call to the currency path. Either is acceptable if FR-002 and the speculative-evaluation rule hold. The choice is left to the implementation plan.
- The currency path can fail partway (a publisher rejects an event). The plan must define whether a partial failure counts as "taken", consistent with the pickup's returned accepted/refused result.

## 11. Technology Recommendations

- **Required:** the existing C++ code base, test framework, and Archipelago client. No new dependencies.
- Tests use the existing send-observer test hook on the client, as the chest check tests do.

## 12. Security and Privacy

- No new data is sent. The check carries only a location id, as today.
- No credentials or session data are logged by this change.

## 13. Performance and Scalability

- One extra resolver lookup per accepted Gold/Keys pickup. This is negligible, and the same lookup is already done per accepted pickup of other types.

## 14. Reliability and Failure Handling

- Not connected: existing warning, no crash, pickup unaffected.
- Send exception: existing error log, pickup unaffected.
- Not in the seed or toggle off: silent no-op, as today.
- A failed send is not retried by this change. The checked-set dedupe means a location marked checked in the session will not be resent. This is existing behavior, and the spec does not change it.

## 15. Observability

- The location check is logged locally in the same way as chest and other floor checks. At present that send message is written at trace level, so it is only visible at trace verbosity. The tester must run with trace logging enabled to see it.
- The replacement message at level load (`Archipelago: <location> replaced <vanilla> with <item>`) already exists and is unchanged.
- The server's own received-check log is the second confirmation.

## 16. Configuration and Environment

- No new configuration. Verification of the log entry requires trace-level logging.

## 17. Implementation Considerations

- The same early-return gap applies to barrel, legend, and gargoyle-key floor locations whose assigned item is Gold or Keys, because they share the report step. The recommendation is to fix the shared path, so these are fixed too, and to cover them with tests. The user's intent names runestones only. This is a consequence of the shared path rather than a separate feature (see Section 20).
- There is a known pre-existing crash in a rewind test (`PlaySceneLocalRewindTests.cpp`, level G2 section). Do not include that tag in verification runs.
- Test commands and tag conventions are in `Doc/verification-reference.md`. Prefer narrow tags such as `[archipelago]`, `[runestone]`, and `[levelworld]`.
- Existing tests are the API contract. This fix should require no change to any existing test.

## 18. Acceptance Criteria

- AC-1. With a runestone location swapped to a Keyring (or any Keys item) in a seed, taking the pickup while connected sends exactly one location check with that location's id (observed through the test send hook).
- AC-2. The same holds when the runestone is swapped to Gold.
- AC-3. Runestone locations swapped to non-currency items still send exactly one check (regression).
- AC-4. An ordinary Gold or Keys floor pickup that is not a location sends nothing.
- AC-5. A Gold/Keys location pickup that is refused sends nothing. Taking it later sends exactly one check.
- AC-6. Taking the same location again in the same session sends nothing further.
- AC-7. Not connected or not in Archipelago mode: nothing is sent, and the player still receives the item.
- AC-8. Gold/Keys pickup effects (amount, messages, cards, sounds) are unchanged, and the player still receives the item.
- AC-9. Chest checks and their existing tests are unchanged and pass.
- AC-10. Manual check: in Town - Fields with a keyring on the runestone, picking it up produces a trace-level log of a sent check for location 62, and the Archipelago server logs the received check.
- AC-11. Every one of the 13 runestone locations resolves to a reportable location through this path (covered by a data-driven or representative test).

## 19. Requirements Traceability

| Requirement | Origin |
|-|-|
| FR-001, FR-006, AC-1, AC-2, AC-11 | Intent goal and user's decision that all runestone locations are in scope |
| FR-002, FR-003, AC-5, AC-6 | Intent constraint: reported once, only for real pickups |
| FR-004, FR-005, FR-007, AC-3, AC-4, AC-8 | Intent constraint: existing behavior unchanged |
| FR-008, AC-10 | Intent: log like chest locations |
| Non-goal on item receiving | Intent out-of-scope |
| Root cause (Gold/Keys early return) | Code reading of `PartyPickups.cpp`, not yet reproduced |

## 20. Decisions and Assumptions

**Confirmed decisions**
- D1. All runestone locations are in scope, not only Town - Fields (user).
- D2. Item receiving from Archipelago stays out of scope (user).
- D3. Single `Spec.md` (bounded bug fix in one subsystem).

**Recommendations**
- R1. Fix the shared Gold/Keys pickup path, which also covers barrel, legend, and gargoyle-key locations that hold Gold or Keys. If wrong (the user wants runestones only), the plan must limit the report to runestone instances, and the other types keep the gap.
- R2. Report from one point that all accepted pickups pass through.

**Assumptions**
- A1. The root cause is the early return for Gold/Keys. If runtime reproduction shows otherwise, this spec is revisited.
- A2. "Same log as chests" means the existing send message, not a new message or a higher log level. If the user wants it visible at normal verbosity, a log-level change must be added as a separate decision.
- A3. A pickup that returns "taken" from the pickup judge counts as taken, even if a later cosmetic publish step fails.

## 21. Open Questions

There are no known open questions that block planning. Assumptions A1 to A3 and recommendation R1 are stated so the user can correct them.
