# Spec: Report Barrel Locations to the Archipelago Server

Source: `intent.md` in this folder. Jira: to be supplied (see Section 20).

## 1. Overview
In an Archipelago seed with barrel randomization on, item-holding barrels are locations. The game already replaces a barrel's contents with the seed's item, and the player receives that item when they pick it up. The location check for the barrel is never sent to the server, so the multiworld never learns the barrel was cleared.

Code reading (not yet reproduced at runtime) points to the cause:

- A location check is sent when a collected pickup can be traced to a location. A pickup is traced by the level layout instance it carries (floor items, runestones, legends and gargoyle keys) or by the chest that holds it (chests).
- When a barrel breaks, its contents are dropped as a new pickup that carries no layout instance. It is also not linked to the barrel the way a chest links to its item.
- The collection step therefore finds no location for the pickup and sends nothing.
- The slot option is read correctly and gates both the replacement and the check. It is not the cause.

This spec requires that a barrel's pickup be traceable back to the barrel's location so that collecting it sends the check, while keeping the slot option's gating and the no-double-grant rule.

## 2. Goals
- Collecting the item from a randomized item-holding barrel sends that barrel's location check, once.
- `barrel_randomization` off, absent or invalid means vanilla barrels and no barrel checks.
- The player receives the barrel's item exactly once, including after the server echoes the check.
- A regression test fails if barrel checks stop being sent.

## 3. Non-Goals
- Changes to chest, runestone, legend, gargoyle key, beat-level, crystal or shard reporting.
- Changes to how barrel contents are chosen, shown or replaced.
- Plain, exploding and poison barrels (not locations).
- Changes to the Archipelago world, slot option names, or location and item tables.
- Reporting a barrel when it breaks (rather than when its item is collected), except when it lets Death out: Death leaves no pickup, so that barrel reports when it breaks (see `Doc/11-9-2026_barrel-death-spawn-location-check-fix/Spec.md`). See Decision D3.

## 4. Users and Personas
- **Archipelago player:** Plays a connected seed, expects each cleared barrel to count toward the multiworld.
- **Other multiworld players:** Depend on the barrel's check to receive items placed in that barrel.
- **Local co-op players:** Any party member can break a barrel or collect its item.

## 5. User Experience
**Journey 1: barrel randomization on (primary)**
- Start: Connected and Ready, seed lists the barrel as a valid location, barrel shows the seed's item.
- Action: A player breaks the barrel, then collects the dropped item.
- Response: The item is granted as today. A check for the barrel is sent to the server.
- Result: The location shows as checked for the multiworld. No second grant occurs when the server echoes the check.

**Journey 2: barrel randomization off**
- Breaking and collecting from a barrel is exactly as vanilla. No check is sent.

**Alternative paths and edge cases**
- The barrel breaks but the item is never collected (left behind, lost): no check is sent until it is collected.
- The same barrel is encountered again (level re-entry, another player, restore from a checkpoint or rewind): at most one check per session.
- Not connected, not Ready, or Archipelago mode not selected: no check is sent and nothing is queued.
- The seed does not list the barrel as a valid location: no check is sent.
- A barrel whose seed item cannot be shown (art unavailable) keeps its vanilla contents. See Assumption A2.
- Plain, exploding and poison barrels, and their drops, send nothing.

## 6. Functional Requirements
- **FR-001:** When a pickup that came out of an item-holding barrel is collected, the system reports that barrel's location through the same report path used for other floor locations.
- **FR-002:** The report is made only if the barrel randomization option is on and the seed lists the location as valid. Otherwise nothing is sent.
- **FR-003:** The report marks the item as already given to the player, so the server echo is not applied a second time.
- **FR-004:** Each barrel location is reported at most once per session.
- **FR-005:** Collection by any party member reports the barrel's location.
- **FR-006:** Pickups that did not come from a randomized barrel (chest items, enemy drops, plain barrel drops, pickups placed in the level) keep their current reporting behavior.
- **FR-007:** Vanilla behavior is unchanged when barrel randomization is off or Archipelago mode is not selected.
- **FR-008:** The link between a dropped pickup and its barrel must survive the same state restores (checkpoint, rewind) that already preserve the pickup itself, so a restored pickup still reports correctly and a location already reported is not reported again.

## 7. Product Behavior
| Condition at collection | Result |
|-|-|
| Option on, location valid, Ready, not yet checked | One check sent, item marked as given |
| Option on, location already checked | Nothing sent |
| Option on, location not valid for the seed | Nothing sent |
| Option off, absent or invalid | Nothing sent, barrel vanilla |
| Not Ready or mode not selected | Nothing sent |
| Pickup not from a barrel | Existing behavior |

The option is read from slot data as a boolean or 0/1. Anything else is treated as off and logged, as it is today.

## 8. Data Model
Conceptual only.
- **Barrel:** Identified by its layout instance within a level. Maps to a barrel location by level name and instance.
- **Dropped pickup:** Must carry, or be linked to, the layout instance of the barrel it came from. Lifetime is the same as the dropped pickup, including state restores.
- **Reported-location set:** Existing per-session set that enforces once-only reporting. No new persistent data.

## 9. Integrations and Dependencies
- **Archipelago server (via the existing client):** Receives one location check per reported barrel. Failure behavior is unchanged: if the connection is not Ready, nothing is sent.
- **Location table:** Existing level and instance to location lookup, which already includes barrel locations.

## 10. Technical Architecture
- The barrel break result must identify which barrel broke, so that the drop can be tied to it.
- The dropped pickup must be tied to that barrel in a way the pickup collection step can read. Either mechanism satisfies the spec: the pickup carries the barrel's layout instance, or the barrel records the pickup that it released, as chests do. The plan chooses between them.
- Both drop paths must apply the tie: the ordinary drop and the path that publishes the pickup with a caller-supplied index.
- The collection step reports through the existing level location report. Its type gating, validity check and dedupe are reused as they are.
- No new slot data, network messages or location ids.

## 11. Technology Recommendations
- **Required:** Existing project language, build and test framework. Existing client and location report functions are reused.
- **Preferred:** Tie the pickup to the barrel with the least new state, following the chest precedent or the existing instance field on pickups.

## 12. Security and Privacy
No new data or permissions. The check carries only a location id the seed already lists. Reporting must not send a location the seed did not list as valid.

## 13. Performance and Scalability
No measurable impact expected. The change adds one lookup when an item is collected. Assumption: barrel counts per level are small.

## 14. Reliability and Failure Handling
- Check sent before Ready: refused by the client and not queued. This is existing behavior for all types.
- Duplicate reports (re-entry, restores, multiple players): absorbed by once-only dedupe.
- Item collected by one party member while another is disconnected: the report is client-wide and unaffected.
- A failure to tie a drop to its barrel must not break the drop. The pickup is still created and granted, and the failure is logged.

## 15. Observability
- A log line when a barrel location is reported, at the same level as other location reports.
- A log line (warning) if a randomized barrel's drop cannot be tied to its location.
- No new metrics.

## 16. Configuration and Environment
- Slot option `barrel_randomization` (existing). No new settings or flags.

## 17. Implementation Considerations
- Chest reporting is the model to follow, including its handling of the echo and of items that are never collected.
- Existing tests are the API contract. Existing tests must not be altered. New behavior is covered by new tests.
- Pickup state is part of checkpoint and rewind state. Adding or changing stored fields requires keeping those restores consistent (FR-008).
- Multiplayer and replay paths that publish the drop with a supplied pickup index need the same tie.
- Update the Archipelago plan documents under `Doc/` that describe barrel location behavior if they state barrels report differently.

## 18. Acceptance Criteria
| ID | Criterion | Test strategy | Type |
|-|-|-|-|
| AC-1 | Option on: breaking and collecting a randomized barrel's item sends one check for its location id | Automated: scene/fixture test with the send observer | Automated |
| AC-2 | The check is sent with the item marked as given; the later server echo grants nothing more | Automated: client test on echo handling after a barrel check | Automated |
| AC-3 | Second collection or repeat of the same barrel in a session sends nothing | Automated | Automated |
| AC-4 | Option off, absent or non-boolean: no check, barrel vanilla | Automated, one case per value | Automated |
| AC-5 | Location not valid in the seed: no check | Automated | Automated |
| AC-6 | Not Ready or mode not selected: no check | Automated | Automated |
| AC-7 | Broken but uncollected: no check until collection | Automated | Automated |
| AC-8 | Any party member collecting reports the check | Automated: two-player case | Automated |
| AC-9 | Chest, runestone, legend and gargoyle key reports, and non-barrel pickups, are unchanged | Existing tests pass unchanged, plus a plain-barrel drop case sending nothing | Automated |
| AC-10 | After a checkpoint or rewind restore, a pending barrel pickup still reports on collection and an already reported one does not report again | Automated | Automated |
| AC-11 | In a connected seed, a barrel check appears on the server and the item is given once | Manual with a real or local server | Manual |

Project gates also apply: build, existing test suite, formatting and lint checks per the repository standards.

## 19. Requirements Traceability
| Requirement | Origin |
|-|-|
| FR-001, FR-005 | Intent: Goal, Expected Behavior |
| FR-002, FR-007 | Intent: Expected Behavior (option governs replacement and report); constraint on vanilla |
| FR-003 | Intent: Constraint, no duplicate grant |
| FR-004 | Intent: Acceptance, once per session |
| FR-006 | Intent: Out-of-scope, other location types |
| FR-008 | Agent recommendation, from pickup state being rewound |
| Section 10 | Code reading of the drop path and the chest precedent |

## 20. Decisions and Assumptions
**Confirmed decisions**
- D1: Scope is item-holding barrels only (Intent).
- D2: Existing tests cannot be changed (project rule, Intent constraint).
- D3: The report is made on item collection, not on break, matching the existing report-on-pickup design. Recommendation, consistent with the project's current design and the intent wording "collecting its item".

**Assumptions**
- A1: The root cause is the missing tie between a barrel's drop and its location, as read from the code. If a runtime reproduction shows something else (for example the check is sent but refused), the plan must be revisited. The first plan step is to reproduce it in a test.
- A2: A barrel that stays vanilla because the seed item's art is unavailable is treated like any other listed barrel: collecting its drop reports the location with the item not marked as given, so the server's item still arrives. If the team prefers not to report these, only FR-001's scope changes.
- A3: Jira: no ticket was supplied. One must be created or supplied before commits (`Jira: <key>`).

## 21. Open Questions
None known. A1 and A2 are verification points for planning, not blockers.
