# Spec: Barrel Item Randomization

## 1. Overview

This feature extends the game's existing Archipelago in-level item randomization to
barrels. Today, chests, runestones, legend items, and gargoyle keys can be replaced
with the items an Archipelago server assigned to their locations; barrels cannot,
even though every eligible barrel is already enumerated as an Archipelago location.

When a player runs an Archipelago seed whose slot data turns `barrel_randomization`
on, and the seed marks a barrel's location as valid, breaking that barrel should
yield the server-assigned item for the player's own slot instead of the barrel's
vanilla contents. The experience should match how chests already behave in the same
run.

This effort covers only the local item replacement inside barrels. It does not send
the barrel location check back to the Archipelago server; that is a separate, later
story.

## 2. Goals

- Replace eligible barrels' contents with the server-assigned item when
  `barrel_randomization` is on and the barrel's location is valid for the seed.
- Make barrels behave consistently with the other already-randomized location types
  from the player's perspective within a single run.
- Reuse the existing randomization pipeline (slot-data toggle, valid-locations
  gating, own-slot assignment resolution, per-level apply pass) rather than
  introducing a parallel mechanism.

## 3. Non-Goals

- Sending or reporting the barrel location check to the Archipelago server when a
  barrel breaks. (Deferred to a later story.)
- Randomizing exploding or poison barrels, or converting any barrel into a different
  kind.
- Changing how chests, runestones, legend items, or gargoyle keys are randomized.
- Adding any player-facing UI or local configuration for the barrel toggle; the
  setting arrives only through server slot data.
- Changing barrel break mechanics, hit-point/armor handling, break animation, or the
  physical drop path beyond delivering the replaced contents.
- Editing the Archipelago location mapping or the item/location JSON data. The data
  already enumerates only eligible item-holding barrels; data correctness is a
  verification, not an edit.

## 4. Users and Personas

- **Archipelago player:** Starts a multiworld run whose slot data may turn
  `barrel_randomization` on. Breaks barrels during normal play and expects randomized
  barrels to deliver the assigned item. Has no new controls; behavior is driven
  entirely by the seed.
- **Seed/world author (indirect):** Produces the slot data (`barrel_randomization`
  toggle and `valid_locations`) and the server-side item assignments. Not a direct
  user of this feature but defines its inputs.

## 5. User Experience

### Journey A — Randomized barrel yields the assigned item

- **Starting condition:** Archipelago mode is selected; the seed's slot data has
  `barrel_randomization` on; the seed lists the barrel's location id as valid; the
  server has assigned an item owned by the player's own slot to that barrel location;
  the player enters a level containing that barrel.
- **User action:** The player strikes the barrel until it breaks.
- **System response:** The barrel releases the server-assigned item (as a floor
  pickup or, where the assigned item maps to a placed enemy such as Death, that
  enemy) using the same release path barrels already use.
- **Result:** The player receives the assigned item rather than the barrel's vanilla
  contents.
- **Alternative paths:** If the assigned item maps to a record that cannot lie on the
  floor, the same substitution floor pickups use applies (see FR-006).
- **Edge cases / recovery:** If the assigned item's record or art is unavailable, or
  the item name is unknown, the barrel keeps its vanilla contents (see Section 7).

### Journey B — Toggle off

- **Starting condition:** Archipelago mode is selected but `barrel_randomization` is
  off (absent or not a recognized on value).
- **User action:** The player breaks any barrel.
- **System response / result:** Every barrel yields its vanilla contents, regardless
  of the valid locations the seed reports.

### Journey C — Barrel location not valid for the seed

- **Starting condition:** `barrel_randomization` is on, but this barrel's location id
  is not in the seed's `valid_locations`.
- **User action:** The player breaks that barrel.
- **System response / result:** The barrel yields its vanilla contents.

### Journey D — Exploding or poison barrel

- **Starting condition:** Any run, any toggle state.
- **User action:** The player breaks an exploding or poison barrel.
- **System response / result:** It explodes or releases gas exactly as in vanilla; it
  is never randomized and never yields an item.

### Journey E — Assignment belongs to another player

- **Starting condition:** `barrel_randomization` is on and the barrel's location is
  valid, but the item the server placed there is owned by another slot.
- **User action:** The player breaks the barrel.
- **System response / result:** The barrel keeps its vanilla contents.

## 6. Functional Requirements

- **FR-001:** The client shall recognize a `barrel_randomization` slot-data toggle
  using the same encoding as the existing in-level toggles (a JSON boolean, or an
  integer where non-zero means on); an absent or otherwise-typed value is treated as
  off.
- **FR-002:** The client shall reset the barrel-randomization toggle to off at the
  start of every (re)connection, before slot data is applied, consistent with the
  existing gargoyle-key and legend toggles.
- **FR-003:** The client shall treat barrel locations as scoutable only when
  `barrel_randomization` is on, so that the server reports the assigned item for
  barrel locations that exist in the seed.
- **FR-004:** During a level's apply pass, the client shall resolve each barrel
  location for the player's own slot and, when an assigned item is resolved, request
  its replacement into the matching barrel. A barrel location is eligible for
  replacement only when `barrel_randomization` is on and the location id is in the
  seed's `valid_locations`.
- **FR-005:** The game shall replace the contents of the matching eligible barrel so
  that breaking it yields the assigned item (or the assigned placed enemy) instead of
  its vanilla contents, delivered through the barrel's existing release path.
- **FR-006:** When the assigned item maps to a record that cannot be delivered as
  barrel contents, the game shall apply the same fallback behavior used for floor
  pickups: substitute the equivalent record where one exists (for example, the Time
  Bomb substitution floor pickups already use), and otherwise leave the barrel's
  contents vanilla when the record or its art is unavailable.
- **FR-007:** The game shall restrict barrel replacement to eligible item-holding
  barrels; exploding and poison barrels shall never be randomized.
- **FR-008:** The game shall keep a barrel's vanilla contents when the resolved
  assignment is owned by another player's slot or names an item the game does not
  recognize.
- **FR-009:** The game shall preload the art for items assigned to barrel locations in
  a level, alongside the art it already preloads for other randomized location types,
  so an assigned barrel item can be delivered.
- **FR-010:** The game shall not send any location check to the Archipelago server
  when a barrel is broken.

## 7. Product Behavior

- **Eligibility gating:** A barrel is randomized only when both the toggle is on and
  its location id is in the seed's valid locations. No additional condition gates it.
  This mirrors the gargoyle-key and legend gating exactly.
- **Own-slot and known-item filtering:** The shared resolution step applies: an
  assignment is used only if it exists, is owned by the player's own slot, and names a
  recognized in-game item. Otherwise the barrel stays vanilla.
- **Kind restriction:** Only item-holding barrels (the container-kind barrels the game
  already treats as holding contents) are candidates. Exploding and poison barrels are
  a different kind, carry no contents, and are excluded by construction — they are not
  enumerated as barrel locations and are not targeted by the apply pass.
- **Fallback / substitution:** Barrel contents are released onto the floor via the
  same path chests and floor pickups use. The same unplaceable-item substitution that
  floor pickups apply (Time Bomb to Rotten Apple) applies to barrel contents. When the
  resolved record or its art is unavailable, the barrel is left vanilla rather than
  failing.
- **Count / scroll handling:** Replaced barrel contents use the same count handling as
  the existing item replacement (for example, a scroll opens at its first page), so a
  replaced item behaves like the same item from any other randomized source.
- **Reversibility / idempotency:** Replacement happens once per level load during the
  apply pass, consistent with chests. Breaking a barrel does not re-resolve or re-apply
  an assignment.
- **Timing:** Replacement is applied at level setup after barrels are bound, before the
  player can break them, matching the chest apply pass.

## 8. Data Model

No new persistent data is introduced.

- **Barrel location (existing):** Each eligible barrel is already an Archipelago
  location with an `archipelagoId`, a level-specific instance id, a level, a realm,
  a minimum-players value, and a barrel location type. The location mapping and the
  exported item/location JSON already enumerate only item-holding container barrels
  and already exclude exploding and poison barrels. This feature requires no change to
  that data.
- **Barrel runtime state (existing):** A bound barrel already carries its kind, its
  contents record, and a count. Replacement updates the contents (and count, per the
  existing count rule) of the matching item-holding barrel in memory for the current
  level.
- **Toggle state (new, in-memory only):** A per-connection on/off flag for
  `barrel_randomization`, reset on every (re)connection, held the same way as the
  existing in-level toggles.
- **Assignment cache (existing):** The server's per-location item assignments (item
  name and owning slot) are already cached from scouting and are reused unchanged.

## 9. Integrations and Dependencies

- **Archipelago server (via the existing client library):**
  - *Purpose:* Supplies the `barrel_randomization` toggle and `valid_locations` via
    slot data, and the per-location item assignments via scout replies.
  - *Information exchanged:* Inbound slot data and inbound scout replies for barrel
    locations. No outbound barrel location checks in this story.
  - *Direction:* Inbound for this feature.
  - *Constraints:* Barrel locations may be scouted only when they are in the seed's
    valid locations; the server rejects scouts for unknown locations.
  - *Failure behavior:* If slot data is missing or malformed, the toggle is off and
    barrels stay vanilla. If scout replies have not arrived, affected barrels stay
    vanilla.
  - *Authentication:* Uses the existing authenticated client session; no new auth.

## 10. Technical Architecture

This feature adds a new location type into the existing randomization pipeline and a
new world-side apply path for barrels; it introduces no new subsystems.

- **Client toggle plumbing:** Add a `barrel_randomization` slot-data key, its
  per-connection on/off state, a getter, a slot-data handler that parses the toggle,
  registration in the slot-data callback setup and in the option-handler table, and a
  reset on (re)connection — all mirroring the gargoyle-key and legend toggles.
- **Scouting and valid-location gating:** Include barrel locations in the set of
  scoutable locations when the toggle is on and the location is valid, mirroring the
  existing per-type conditions.
- **Per-level apply pass:** Add a barrel apply entry point in the client that iterates
  the level's barrel locations, gating each on the toggle plus valid-location
  membership, resolving the own-slot assignment, and invoking a world-supplied
  callback with the barrel's instance id and the resolved item — mirroring the existing
  chest/runestone/legend/gargoyle-key apply wrappers.
- **Art preloading:** Include barrel locations in the pre-pass that collects which item
  art a level must load, so assigned barrel items can be delivered.
- **World-side replacement:** Barrels are owned by the breakables subsystem, not by
  chests, so replacement cannot reuse the chest replacement method. Add a barrel
  replacement entry point on the breakables owner that finds the matching standing,
  item-holding barrel by instance id and updates its contents (and count) to the
  resolved record, applying the floor-pickup substitution/fallback rules. Wire this to
  the client's barrel apply pass at level setup, alongside the existing chest apply.
- **Boundaries:** All server interaction stays within the existing client; the
  breakables owner and level-setup code consume the resolved items. No outbound server
  calls are added.

## 11. Technology Recommendations

- **Required:** Follow the existing project standards (C++ toolchain, build, lint,
  type, formatting, and coverage gates described in the repository standards). No new
  technologies.
- **Preferred:** Reuse the established randomization pipeline and the existing
  breakables/release code paths rather than introducing new abstractions. Model the
  barrel toggle and apply path directly on the gargoyle-key and legend
  implementations for consistency and reviewability.
- **Recommended Alternatives:** None. There is no product reason to diverge from the
  existing pattern.

## 12. Security and Privacy

- No new authentication or authorization surface; the feature rides the existing
  authenticated client session.
- Inbound slot data and scout replies are treated as untrusted: a missing or
  malformed toggle is treated as off, and unrecognized or other-slot items leave
  barrels vanilla rather than applying unexpected effects.
- No sensitive data is stored or transmitted by this feature.

## 13. Performance and Scalability

- The apply pass runs once per level load and iterates that level's barrel locations,
  a bounded, small set comparable to the existing chest pass. No measurable runtime
  cost during play is expected beyond the one-time setup.
- *Assumption:* Barrel counts per level are of the same order as chest counts already
  handled, so no new performance concern arises. If a level had an unusually large
  barrel count, the only effect would be marginally more work during the one-time
  apply pass.

## 14. Reliability and Failure Handling

- Missing or malformed slot data, unresolved scouts, unknown item names, other-slot
  items, and unavailable records or art all degrade gracefully to vanilla barrel
  contents; none should prevent the level from loading or the barrel from breaking.
- Replacement is applied once at setup; a failed replacement for one barrel does not
  affect other barrels or other location types.

## 15. Observability

- Follow the existing logging pattern for the randomization pipeline: log the barrel
  toggle value on receipt, log the per-level applied/vanilla counts for barrels, and
  log skips (not valid, not randomized, unknown item, other slot, unavailable art) at
  the same trace/info levels used by the other location types.
- No new metrics, traces, or alerts are required for this story.

## 16. Configuration and Environment

- The only configuration is the server-provided `barrel_randomization` slot-data
  toggle; there is no local setting, feature flag, or environment variable.
- No environment-specific behavior.

## 17. Implementation Considerations

- Mirror the gargoyle-key/legend toggle implementation end to end (key constant,
  state, getter, handler, registration, option-handler table entry, reconnection
  reset) to minimize divergence and review burden.
- The world-side replacement must target the breakables owner, since chests
  explicitly skip barrels; do not attempt to reuse the chest replacement method.
- Ensure the art-preload pre-pass includes barrel locations, or assigned barrel items
  may resolve to unavailable art and fall back to vanilla.
- Keep the Time Bomb substitution consistent with floor pickups, since barrel
  contents are released onto the floor.
- Confirm (without editing) that the location mapping and JSON already enumerate only
  item-holding barrels; treat any discovered mismatch as out of scope for this story
  and raise it separately.
- Deliberately leave the barrel location-check send unimplemented; it is owned by the
  later story.

## 18. Acceptance Criteria

- **AC-001:** With `barrel_randomization` on and a barrel location listed as valid,
  breaking that eligible item-holding barrel yields the server-assigned item for that
  location instead of its vanilla contents.
- **AC-002:** With `barrel_randomization` off (absent or not a recognized on value),
  every barrel yields its vanilla contents regardless of the seed's valid locations.
- **AC-003:** With `barrel_randomization` on but a barrel's location id not in the
  seed's valid locations, that barrel yields its vanilla contents.
- **AC-004:** Exploding and poison barrels are never randomized and retain their
  vanilla behavior in all toggle and valid-location states.
- **AC-005:** When the assigned item maps to a record that cannot be delivered as
  barrel contents, the barrel applies the floor-pickup substitution (for example, Time
  Bomb to Rotten Apple); when the record or its art is unavailable, the barrel keeps
  its vanilla contents.
- **AC-006:** An assignment owned by another player's slot, or naming an unrecognized
  item, leaves the barrel's contents vanilla.
- **AC-007:** The barrel toggle is off at the start of every connection and reflects
  the seed's value only after slot data is applied.
- **AC-008:** No location check is sent to the server when a barrel is broken.
- **AC-009:** The location mapping and item/location JSON are verified to enumerate
  only eligible item-holding barrels, with no data edits made.

## 19. Requirements Traceability

| Requirement | Origin |
|-------------|--------|
| FR-001, FR-002 | Intent decision: slot-data key is exactly `barrel_randomization`, same encoding/reset as existing toggles |
| FR-003, FR-004 | Intent gating rule: randomize only when toggle on AND location in `valid_locations` |
| FR-005 | Intent goal: breaking an eligible barrel yields the assigned item |
| FR-006 | Intent decision: use the same fallbacks as floor pickups |
| FR-007 | Intent decision: limit to item-holding barrels; exclude exploding/poison |
| FR-008 | Existing pipeline behavior: own-slot and known-item filtering |
| FR-009 | Existing pipeline behavior: art preload pre-pass must cover barrels |
| FR-010 | Intent non-goal: sending the barrel check is a later story |
| AC-009 / data non-goal | Intent clarification: data already correct, no edit required |

## 20. Decisions and Assumptions

### Confirmed Decisions

- The slot-data key is exactly `barrel_randomization`, using the same encoding and
  per-connection reset as the existing in-level toggles.
- A barrel is randomized only when the toggle is on and its location id is in the
  seed's valid locations; no further gating.
- Only item-holding barrels are eligible; exploding and poison barrels are never
  randomized or converted.
- Barrel contents use the same fallback/substitution behavior as floor pickups.
- No change to the location mapping or item/location JSON is required; the data
  already enumerates only eligible item-holding barrels.
- Sending the barrel location check to the server is out of scope for this story.

### Assumptions

- Barrel counts per level are of the same order as chest counts already handled, so no
  new performance concern arises. If wrong, the only impact is marginally more one-time
  setup work.
- The existing art-preload pre-pass can be extended to barrel locations the same way it
  already covers other randomized types. If wrong, assigned barrel items would fall
  back to vanilla until art loading is addressed, which is a graceful degradation.

## 21. Open Questions

There are no known open questions. All material decisions have been confirmed with the
product owner.
