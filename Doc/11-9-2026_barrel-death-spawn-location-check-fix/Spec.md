# Spec: Randomized Barrel Reports Its Location When It Releases Death

Source intent: `intent.md` (same folder).

## 1. Overview
In Archipelago mode, a barrel can be a randomized location whose contents the seed has replaced. A barrel whose content is a normal pickup reports its location when a player picks the pickup up. A barrel whose content is Death releases an enemy and leaves no pickup, so nothing ever reports its location. The check stays unsent and the multiworld cannot progress through that location.

This spec changes only the Death case: a randomized barrel that releases Death reports its location when it is destroyed.

## 2. Goals
- A randomized barrel that releases Death reports its location check once, at the moment it is destroyed and Death comes out.
- Barrels that release a normal pickup keep reporting only when that pickup is picked up.
- Death's spawn behavior is unchanged.

## 3. Non-Goals
- Changing which barrels are locations, or how barrel contents are randomized.
- Changing check timing for any barrel pickup, chest, floor pickup, statue, or other location type.
- Changing Death's behavior, stats, or spawn rules.
- Other enemy or trap contents in barrels. Death is the only randomized barrel content whose timing changes (confirmed by the user).
- Any change to the server protocol or to the shape of what is sent.

## 4. Users
- **Player:** breaks barrels and expects every randomized location to count.
- **Tester / multiworld partners:** rely on the location being marked checked on the server so items route correctly.

## 5. User Experience
| Situation | Result |
|-|-|
| Player breaks a randomized barrel holding a normal pickup | Pickup appears. Nothing is sent. Check is sent when a party member picks it up (unchanged). |
| Player breaks a randomized barrel holding Death | Death appears as today. The barrel's check is sent immediately. |
| Player breaks a randomized pickup barrel and leaves the pickup | Nothing is sent (unchanged). |
| Barrel is not a location, or barrel randomization is off, or the client is not connected | Nothing is sent (unchanged). |
| Player breaks a barrel that is not a location and holds Death | Nothing is sent (it is not a location). |
| Player breaks a location barrel that kept its vanilla contents, and they are Death | Check is sent immediately; the seed's item for that location arrives by the server's echo (Death is the only vanilla barrel content that leaves no pickup). |

## 6. Functional Requirements
- **FR-001** When a barrel that is a valid randomized location is destroyed and the contents released are an enemy (Death), the barrel's location check is sent.
- **FR-002** The check in FR-001 is sent at most once per barrel location.
- **FR-003** The check in FR-001 is reported as "not handed to the player": Death is not an item the player obtained, so the server's echo of the location's item must still be applied to the player (same treatment as a chest whose item is destroyed unpicked).
- **FR-004** When a barrel releases a pickup, no check is sent at destruction. The check is sent only when that pickup is taken, as it is today.
- **FR-005** FR-001 respects the same gates as every other location check: the client is connected, barrel randomization is on, and the barrel is in the valid-locations set. If any gate fails, nothing is sent.
- **FR-006** Death spawns from the barrel exactly as before, with the same sounds, help message, and effects.
- **FR-007** The report happens only when the destruction is committed, not on any speculative or rewound evaluation of the same strike, so a rewound strike cannot send a check that the final game state does not contain.

## 7. Product Behavior
- **Trigger:** the barrel break releases an enemy rather than placing a pickup. A barrel that releases no pickup and no enemy (an empty or vanilla non-location barrel) is not a location and sends nothing.
- **Idempotency:** a barrel can only be broken once per level visit. Re-entering a level or reloading must not resend a check for a barrel already reported; the existing check-sending path already ignores locations that are already checked, and this change relies on that.
- **Partial release failure:** if the release of Death is refused or fails, no check is sent.
- **Ordering:** the check follows a successful release; it is not required to precede or follow Death's first frame.

## 8. Data Model
No new persistent data. Uses the existing association between a barrel instance and its location, and the existing "swapped" marker that tells whether the seed replaced the barrel's contents.

## 9. Integrations and Dependencies
- Existing Archipelago location-check sending (`checkLevelLocation`). Direction: game to server. Information: the location id and whether the item was handed to the player. Failure behavior is unchanged (unconnected play sends nothing and keeps playing).

## 10. Technical Architecture
The Death-release path in barrel destruction is where the missing report belongs. Today, the barrel release routine only records which barrel dropped a pickup (so picking it up reports the barrel). When an enemy is released, nothing is recorded and nothing is reported. The change adds a report in that routine for the released-enemy branch, and only when a pickup was not placed. Chests already handle the analogous case by reporting on open when no pickup exists (`Chests::reportsOnOpen`); the barrel behavior should follow the same principle.

Constraints on placement:
- It must run on the committed strike path only (FR-007). The barrel release routine can also be driven by a caller that publishes the result and owns undo, so the report must not fire where that caller may roll back.
- It must go through the existing check function so all gates in FR-005 apply.

## 11. Technology Recommendations
Required: existing project stack and conventions only. No new dependencies.

## 12. Security and Privacy
No change. No new data leaves the client; the same location id is sent as for other checks.

## 13. Performance and Scalability
Negligible: one location check per Death barrel destroyed.

## 14. Reliability and Failure Handling
- Not connected: nothing is sent, Death still spawns, and play continues (unchanged).
- Rollback or rewind of the strike: no stale check (FR-007).
- A check for an already-checked location is harmless.

## 15. Observability
Existing logging of sent location checks applies. No new logs required.

## 16. Configuration and Environment
No new settings. Existing barrel-randomization option continues to gate the behavior.

## 17. Implementation Considerations
- Add tests next to the existing barrel check tests (`tests/game/scenes/ArchipelagoBarrelCheckTests.cpp`), which already build a level with a swapped barrel and record sent checks.
- Existing tests are the API contract: none of them may be changed, skipped, or weakened. Their assertions that a pickup barrel sends nothing until the pickup is taken must keep passing.
- Docs under `Doc/` that describe barrel check timing should be updated to mention the Death exception.
- Project gates apply: type/compile, lint, format, tests, and 85% coverage on touched files.

## 18. Acceptance Criteria
- [ ] Breaking a randomized, valid-location barrel that holds Death sends that barrel's location check exactly once.
- [ ] That check is sent with the item marked as not handed to the player.
- [ ] Death appears with the same behavior as before the change.
- [ ] Breaking a randomized barrel holding a normal pickup sends nothing until the pickup is picked up, then sends the check once (existing tests still pass unchanged).
- [ ] Breaking a randomized pickup barrel and leaving the pickup sends nothing.
- [ ] A Death barrel sends nothing when barrel randomization is off, the barrel is not a valid location, or the client is not connected.
- [ ] A strike that is rewound or not committed sends nothing.
- [ ] After a Death barrel is destroyed, the server shows that location as checked.

## 19. Requirements Traceability
| Requirement | Origin |
|-|-|
| FR-001, FR-002 | Intent: send check when the barrel is destroyed and Death is spawned |
| FR-004 | User clarification: non-Death items still report only on pickup |
| FR-003 | Consistency with the existing chest-destroyed-unpicked behavior |
| FR-005, FR-007 | Project conventions for location checks and committed-only reporting |

## 20. Decisions and Assumptions
**Confirmed decisions**
- Death is the only randomized barrel content whose check timing changes.
- Non-Death items still report only when picked up.

**Assumptions**
- Death reaches a barrel only as the barrel's vanilla contents (the item catalogue the seed swaps in has no Death record), so the barrel is a location that was not swapped. Either way the check is reported as not handed to the player.
- Death cannot be picked up, so no later event would report the location. If a Death barrel can leave a collectable, the report might be sent twice or not at all.
- The server's echo of the location's item must still be applied to the player (FR-003), as with an unpicked chest item. If the echo were suppressed instead, the player would never receive the item in that slot.
- Other non-pickup contents (enemies other than Death) are not randomized into barrels. If they are, they would need the same treatment.

## 21. Open Questions
No known open questions.
