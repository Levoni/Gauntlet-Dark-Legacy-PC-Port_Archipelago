# Spec: Gate Chest Randomization Behind a Slot Flag

## 1. Overview

In Archipelago mode this port currently replaces the contents of every eligible chest with
the multiworld item the seed assigned to that chest location, with no per-slot switch. Every
other randomizable location type — barrels, legend items, gargoyle keys — is already gated by
its own per-seed on/off slot-data flag; chests are the lone exception and randomize
unconditionally.

This change introduces a per-slot `chest_randomization` flag that decides whether chests
participate in randomization at all. When the flag is on, a chest is randomized only if it is
also one of the seed's valid locations for that slot. When the flag is off, absent, or
unreadable, chests keep their vanilla (original game) contents. The feature mirrors the
existing barrel / legend / gargoyle-key flag path end to end: slot-data parsing, the
reconnect reset, exclusion from scouting, and the per-location placement gate.

Scope is limited to the **placement** decision — deciding whether a randomized item should be
assigned to a chest location, and whether that location is scouted. **Applying** the
randomized item (writing it into the chest and swapping the chest model/render) is unchanged
and handled by the existing application path.

## 2. Goals

- Introduce a per-slot `chest_randomization` flag that controls whether chests are eligible
  for Archipelago randomization.
- Gate the chest **placement** decision on the flag combined with the seed's valid-location
  set, evaluated per location.
- Exclude chest locations from server scouting when the flag is off.
- Default the flag to off when the seed does not send it or sends an unreadable value,
  consistent with the existing randomization flags.
- Preserve vanilla chest behavior exactly whenever placement does not apply.
- Leave all other location types (barrel, legend, gargoyle key, runestone, and progression
  checks) behaving exactly as before.

## 3. Non-Goals

- **Applying** the randomized item to a chest (writing contents, swapping the chest model,
  rendering). This is out of scope and handled by the existing application path.
- Changing randomization behavior for barrels, legend items, gargoyle keys, runestones, or
  any location type other than chests.
- Changing how the seed's valid locations are determined or reported. The valid-location
  check for chests reuses the existing mechanism; it is being made explicit for chests, not
  extended.
- Changing vanilla chest contents, choice-list resolution, chest opening, or X-ray preview
  behavior.
- Defining the `chest_randomization` option on the Archipelago world/apworld (generator)
  side. The flag's name is an external contract this port consumes; authoring the option in
  the generator is outside this repository.
- Adding an in-game UI or player-facing control for the flag.

## 4. Users and Personas

- **Archipelago player:** Connects to a seed in Archipelago mode. Experiences chests as
  randomized or vanilla according to the flag their seed carries. Takes no in-game action to
  control it.
- **Seed / world author (indirect):** Decides, outside this project, whether a seed turns on
  `chest_randomization` and which chest locations are listed as valid. This feature consumes
  those decisions; it does not make them.

## 5. User Experience

The flag is slot configuration read on connect; there is no in-game interaction. The
observable journeys are:

### 5.1 Flag on, location valid

- **Starting condition:** A level loads in Archipelago mode; the seed has
  `chest_randomization` on; a specific chest location is in the seed's valid-location set; the
  server has reported (via scouting) the item placed there and it belongs to this player's
  slot.
- **System response:** That chest location is scouted and resolves to the assigned item; the
  placement decision yields the randomized item for that chest.
- **Result:** The chest presents randomized contents (realized by the existing, out-of-scope
  application path).

### 5.2 Flag off, absent, or unreadable

- **Starting condition:** The seed has `chest_randomization` off, provides no value for it, or
  provides a value that cannot be read as a flag — regardless of valid locations.
- **System response:** No chest location is scouted or resolved for replacement.
- **Result:** Every chest keeps its vanilla contents.

### 5.3 Flag on, location not valid

- **Starting condition:** The seed has `chest_randomization` on, but a specific chest location
  is not in the seed's valid-location set.
- **System response:** That location is not scouted or resolved for replacement.
- **Result:** That chest keeps its vanilla contents; other valid chests in the level are
  still randomized.

### 5.4 Logging feedback

- On connect, the client logs whether `chest_randomization` resolved on or off, consistent
  with how the other randomization flags are logged.
- At level bind, the chest override pass logs its applied/vanilla outcome as it does today.

## 6. Functional Requirements

- **FR-001:** The system shall recognize a per-slot setting identified by the slot-data key
  `chest_randomization`, interpreted as a toggle consistent with the existing randomization
  toggles (JSON boolean, or integer where non-zero is on).
- **FR-002:** When the `chest_randomization` slot data is absent or not interpretable as a
  toggle, the system shall treat the setting as off.
- **FR-003:** The system shall reset the `chest_randomization` setting to off on every
  (re)connection, so a reconnect re-reads it from fresh slot data, consistent with the other
  randomization flags.
- **FR-004:** When `chest_randomization` is off, the system shall not include chest locations
  among the locations it scouts from the server.
- **FR-005:** When `chest_randomization` is on, the system shall include a chest location
  among the scouted locations only if that location is in the seed's valid-location set, as it
  does for the other gated location types.
- **FR-006:** The chest placement decision shall resolve a randomized item for a chest
  location only when all hold: Archipelago mode is selected, `chest_randomization` is on, the
  location is in the seed's valid-location set, and there is a usable own-slot assignment with
  a known item mapping. Otherwise the chest stays vanilla.
- **FR-007:** The change shall not alter the behavior of barrel, legend, gargoyle key,
  runestone, or progression (crystal / beat-level) handling.
- **FR-008:** The change shall not alter vanilla chest contents, choice-list resolution, chest
  opening, or X-ray preview behavior.

## 7. Product Behavior

- **Eligibility rule (per chest location):** randomized ⇔ (Archipelago mode selected) ∧
  (`chest_randomization` on) ∧ (location in valid set) ∧ (usable own-slot assignment with a
  known item mapping). Otherwise vanilla.
- **Behavior change from today:** Chests are randomized unconditionally today. After this
  change, a seed that does not send `chest_randomization` (or sends it off) no longer
  randomizes chests. This behavior change is intended and accepted.
- **Toggle parsing:** Identical to the existing toggles — a JSON boolean, or an integer where
  non-zero is on; anything else is treated as off and logged as such.
- **Reset timing:** The flag is cleared to off on item-clear (connection reset) and set from
  slot data, which Archipelago applies before the connection reaches the authenticated state.
- **Scouting consistency:** The scoutable-location set and the per-location placement gate use
  the same flag value, so a chest that is not scouted is never resolved for replacement, and a
  scouted chest is one that can be resolved once its assignment arrives.
- **Ordering / idempotency:** No change to ordering or idempotency of the override passes;
  results remain independent of application order.

## 8. Data Model

No new persisted entities. The relevant conceptual state is in-memory, per connection:

- **Chest-randomization flag:** A boolean, written on the network thread when slot data
  arrives and read on the game thread, defaulting to off and reset on reconnect. Added
  alongside the existing per-connection randomization flags (gargoyle key, legend, barrel).
- **Valid-location set:** Unchanged. The seed's reported valid locations, already used to gate
  scouting and replacement for other types.
- **Location table:** Unchanged. Chest locations already exist in the generated location table
  (type = chest) with their Archipelago id and level-specific instance id.
- **Assignment cache:** Unchanged. Location id → assigned item name/owner, populated by
  scouting replies.

## 9. Integrations and Dependencies

- **Archipelago server (via APCpp):**
  - *Slot data:* Reads `chest_randomization` (new) and the existing `valid_locations`.
    Direction: server → client, at connection time. Absence or an unreadable value for the new
    key → flag off.
  - *Scouting:* Sends location scouts (non-hint) for the eligible locations when applicable.
    Chest ids are included in the scout set only when the flag is on and the location is valid.
    Failure to send resets the one-shot scout trigger so a later poll retries, as today.
- **Game level-bind path:** Unchanged seam. The engine resolves which chest locations map to
  which items and invokes the existing game-side callback that applies the item; this spec
  only changes whether chests are offered to that callback.

## 10. Technical Architecture

The change follows the established flag pattern used for `gargoyle_key_randomization`,
`legend_randomization`, and `barrel_randomization`, confined to the Archipelago client in the
engine layer. No game-layer changes are required for placement.

- **Slot setting:** A new toggle slot-data key `chest_randomization` is registered as a
  raw slot-data callback alongside the existing toggles, parsed by the shared toggle parser,
  stored in a new per-connection boolean flag (network-written, game-read), logged on connect,
  and reset on item-clear. It does not feed the progression-options state (like the barrel /
  legend / gargoyle flags, and unlike the level-unlock / realm-unlock / shard toggles).
- **Scouting gate:** In the routine that computes the scoutable-location ids, chest locations
  become conditional on the new flag. Today chests are unconditionally "swappable"; this
  change makes chest eligibility depend on the flag, mirroring how barrels, legends, and
  gargoyle keys are gated there, while runestones remain unconditional.
- **Placement gate:** In the per-level location iteration that resolves overrides, a new
  early-out for chest-type locations keeps a chest vanilla unless the flag is on and the
  location is valid — mirroring the existing early-outs for barrel, legend, and gargoyle-key
  types.
- **Accessor:** A thread-safe accessor for the new flag is added for parity with the existing
  flag accessors (used by diagnostics/tests), even though the placement and scouting gates
  read the member directly.
- **Application path:** Unchanged. The game-side callback that writes the item into the chest
  and swaps the model is not modified; it is simply invoked for fewer (or zero) chests when the
  flag gates them out.

## 11. Technology Recommendations

- **Required:** Use the existing Archipelago client, APCpp slot-data callback registration,
  and the shared toggle parser already in the engine. The slot-data key must be exactly
  `chest_randomization` (external contract).
- **Preferred:** Reuse the existing flag scaffolding verbatim — the same atomic-boolean member
  style, the same key→handler registration table, the same reset site, and the same scouting
  and placement gate structure used by the barrel / legend / gargoyle-key flags. This keeps
  chests consistent with the other location types and avoids a second pattern.
- **Recommended Alternatives:** None. Introducing a different mechanism for chests would
  diverge from the established pattern without benefit.

## 12. Security and Privacy

No new security or privacy surface. The flag is non-sensitive seed configuration received from
the Archipelago server over the existing connection. No new persisted or user data is
introduced. Unreadable input is handled by defaulting to off rather than failing.

## 13. Performance and Scalability

Negligible impact. The change adds one boolean read to the per-location scouting and placement
loops that already iterate the location table. When the flag is off, chest scouting is skipped,
which slightly reduces scout traffic versus today.

## 14. Reliability and Failure Handling

- **Missing/unreadable slot data:** Treated as off; logged; no failure.
- **No valid chest locations while the flag is on:** Chests stay vanilla, consistent with the
  existing "no valid locations" handling; the existing one-shot scout warning behavior is
  unchanged.
- **Reconnect:** The flag resets to off and is re-read from the new connection's slot data, so
  a reconnect cannot leave a stale on/off value.
- **Scout send failure:** Unchanged retry behavior; the one-shot trigger resets so a later poll
  retries.

## 15. Observability

- A connect-time log line stating whether `chest_randomization` resolved on or off (and a
  warning when the value was unreadable and treated as off), matching the other flags.
- The existing chest override pass log (applied vs. vanilla counts) is retained; chests gated
  out by the flag are reported as kept vanilla with the existing skip-trace messaging style.

## 16. Configuration and Environment

The only configuration is the per-seed `chest_randomization` slot setting supplied by the
Archipelago server. No new local configuration files, environment variables, or build-time
feature flags are introduced in the port.

## 17. Implementation Considerations

- **Behavior-change callout:** Because this flips chests from always-on to default-off, the
  change notes / PR description should call out that seeds without `chest_randomization` stop
  randomizing chests.
- **Single source of truth:** The scouting gate and the placement gate must read the same flag
  so scouted-but-not-placed or placed-but-not-scouted states cannot occur.
- **Test seams:** The existing slot-option and item-clear test seams should exercise the new
  key the same way they cover the other flags (on, off, absent, unreadable, reset on
  reconnect).
- **No generator change here:** The matching option definition on the Archipelago world side is
  outside this repository and is not part of this work.

## 18. Acceptance Criteria

- **AC-001:** With `chest_randomization` off (or absent/unreadable), every chest grants its
  vanilla contents and no chest location is scouted.
- **AC-002:** With `chest_randomization` on, a chest location that is in the seed's valid
  locations and has a usable own-slot assignment is scouted and resolves to the assigned item
  for placement.
- **AC-003:** With `chest_randomization` on, a chest location that is not in the seed's valid
  locations is neither scouted nor resolved for replacement, and stays vanilla.
- **AC-004:** An unreadable `chest_randomization` value is treated as off and logged as such.
- **AC-005:** The flag resets to off on reconnect and is re-read from the new connection's slot
  data.
- **AC-006:** Enabling or disabling `chest_randomization` changes only chest behavior; barrels,
  legends, runestones, gargoyle keys, and progression checks behave exactly as before.
- **AC-007:** Vanilla chest contents, choice-list resolution, chest opening, and X-ray preview
  are unchanged under all flag states.

## 19. Requirements Traceability

| Requirement | Origin |
|-|-|
| FR-001, FR-002 | Intent: per-slot `chest_randomization` flag, default off when missing/unreadable; mirrors existing toggle parsing |
| FR-003 | Convention: existing flags reset on reconnect (item-clear) |
| FR-004, FR-005 | Intent in-scope: exclude chests from scouting when off; valid-location requirement made explicit |
| FR-006 | Intent goal: gate the placement decision; confirmed decision that placement, not application, is in scope |
| FR-007, FR-008 | Intent non-goals + confirmed decision: no new functionality, no change to other types or vanilla behavior |
| AC-001…AC-007 | Intent verification/acceptance criteria |
| Default-off behavior change | Confirmed decision (user): default off even though it changes today's always-on behavior |

## 20. Decisions and Assumptions

### Confirmed Decisions
- The flag defaults to **off** when the seed does not send it or sends an unreadable value,
  even though chests are randomized unconditionally today and this changes that behavior.
- The valid-location requirement for chests is being made **explicit**, not extended; it
  reuses the existing valid-location mechanism.
- When the flag is off, chest locations are **excluded from scouting** entirely.
- Scope is **placement only**; applying the randomized item is out of scope and done later.
- Single `Spec.md` scope: this is one bounded feature within the existing Archipelago client,
  not a multi-subsystem effort.

### Recommendations
- Reuse the existing barrel / legend / gargoyle-key flag scaffolding verbatim (slot-data key,
  parser, atomic flag, reset site, scouting gate, placement early-out, accessor) rather than
  introducing a new mechanism for chests.

### Assumptions
- The slot-data key is exactly `chest_randomization` (lower snake case), matching the naming of
  the existing randomization keys. If the generator ultimately uses a different key, only the
  key constant changes; all other behavior is unaffected.
- The matching option is (or will be) defined on the Archipelago world/generator side outside
  this repository. If it is never defined, the flag simply always resolves off here, which is
  the safe default.

## 21. Open Questions

There are no known open questions. The three materially-impactful decisions (default-off,
explicit valid-location reuse, and exclusion from scouting) were resolved during intent
refinement.
