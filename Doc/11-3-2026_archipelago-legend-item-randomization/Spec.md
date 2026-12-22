# Spec: Randomize Legend Item Locations in Archipelago Runs

> **Superseded in part by GAUNTLETDA-11** (`Doc/12-21-2026_server-placed-unlocks-and-legends/`): the client no longer reads `legend_randomization`. The gating rule below is now `eligible(legendLocation) = validLocations.contains(id)`.

## 1. Overview

Gauntlet: Dark Legacy's Archipelago integration replaces the items found at certain level
locations (chests, runestones, gargoyle keys) with the items a multiworld seed placed there.
Legend-type locations are already modeled in the location table but are never replaced today;
they always show their original legend item.

This change makes Legend-type locations participate in the same in-level item replacement,
gated by a new per-seed slot-data setting named `legend_randomization`. When a seed turns the
setting on and reports a given Legend location among its valid locations, that location shows
the multiworld item placed there instead of its original legend item. When the setting is off,
or a Legend location is not among the seed's valid locations, the location keeps its original
legend item.

This change is limited to choosing and showing the replacement item at the Legend location in
the level. Granting the received multiworld item to the player and sending the location check
to the multiworld are explicitly deferred to a future story.

## 2. Goals

- Allow Legend-type locations to show multiworld-placed items in the level when the seed opts in.
- Make Legend randomization behave exactly like the existing gargoyle-key randomization, so
  player-facing behavior is consistent across location types.
- Keep Legend locations vanilla (original legend item) whenever the seed has not opted them in.

## 3. Non-Goals

- Granting or applying the received multiworld item to the player when a randomized Legend
  location is collected. (Future story.)
- Sending the location check to the multiworld when a Legend location is collected. (Future story.)
- Adding, removing, renaming, or re-mapping Legend locations. They already exist in the location
  table and are referenced from there.
- Changing randomization of any other location type (chest, barrel, runestone, gargoyle key,
  beat-level, crystal-type).
- Introducing new progression items, inventory behavior, or boss-weakening logic tied to legend
  items, or feeding `ProgressionState`.
- Changing how the seed/world decides which Legend locations to include.

## 4. Users and Personas

- **Archipelago player:** Starts a run against a seed. Experiences the item shown at a Legend
  location as either the multiworld item (when the seed randomized that location) or the original
  legend item (otherwise). Takes no new action beyond normal play.
- **Seed author (indirect):** Controls behavior through slot data (`legend_randomization` and
  `valid_locations`). Not a direct user of the client but sets the inputs this feature reacts to.

## 5. User Experience

### Journey A — Seed with legend randomization off
- **Starting condition:** Player connects to a seed where `legend_randomization` is off, unset,
  or an unusable value.
- **System response:** Every Legend location continues to show its original legend item.
- **Result:** Indistinguishable from today's behavior for Legend locations.

### Journey B — Seed with legend randomization on, location is valid
- **Starting condition:** Player connects to a seed where `legend_randomization` is on and a
  given Legend location is among the seed's reported `valid_locations`.
- **System response:** That Legend location in the level shows the multiworld item the seed placed
  there, using that item's art, in place of the original legend item.
- **Result:** The player sees the shuffled item at the Legend location.

### Journey C — Seed with legend randomization on, location not valid
- **Starting condition:** `legend_randomization` is on, but a given Legend location is not among
  the seed's reported `valid_locations`.
- **System response:** That Legend location keeps its original legend item.
- **Result:** Only the Legend locations the seed confirmed are changed; others stay vanilla.

### Edge cases
- **Reconnection:** On every (re)connection the setting is re-read from slot data and reset to
  off before it is reapplied, consistent with the existing per-connection reset of options and
  valid locations.
- **No valid Legend locations:** When the setting is on but no Legend location is valid, no
  Legend location is replaced; behavior matches Journey A for Legend locations.
- **Setting value forms:** `legend_randomization` is interpreted using the same encoding as the
  other toggles — a JSON boolean, or an integer where non-zero means on; absent or any other
  value means off.

## 6. Functional Requirements

- **FR-001:** The client shall read a slot-data setting named exactly `legend_randomization` and
  interpret it as on/off using the same encoding as the existing randomization toggles (JSON
  boolean, or integer where non-zero is on; absent/invalid is off).
- **FR-002:** The client shall expose the resolved on/off state of `legend_randomization` for use
  by the in-level replacement logic, in the same manner the gargoyle-key toggle is exposed.
- **FR-003:** A Legend-type location shall be eligible for in-level item replacement only when
  `legend_randomization` is on AND that location's id is among the seed's reported
  `valid_locations`.
- **FR-004:** When a Legend location is eligible per FR-003, the level shall show the multiworld
  item assigned to that location (as resolved from scouting) in place of the original legend item,
  including loading that item's art.
- **FR-005:** When a Legend location is not eligible per FR-003, the level shall show the original
  legend item.
- **FR-006:** Legend-type location ids that are eligible per FR-003 shall be included in the set of
  locations scouted so their assigned item names and art can be resolved, in the same manner as
  chest, runestone, and gargoyle-key locations.
- **FR-007:** The on/off state of `legend_randomization` shall be reset to off at the start of
  every (re)connection and reapplied from that connection's slot data.
- **FR-008:** This change shall not grant or apply the received multiworld item to the player, and
  shall not send a location check for Legend locations.
- **FR-009:** Enabling `legend_randomization` shall not alter the replacement behavior of any other
  location type.

## 7. Product Behavior

- **Gating rule:** `eligible(legendLocation) = legendRandomizationOn AND validLocations.contains(id)`.
  This is the same shape as the gargoyle-key rule.
- **Default:** Off. Absent, malformed, or falsey `legend_randomization` yields vanilla Legend
  locations. A single informational/warning log is emitted when the value is present but not a
  usable boolean/integer, matching the existing gargoyle-key handling.
- **Per-connection lifecycle:** Slot data is applied before the connection reaches the
  authenticated state; the setting is therefore known before scouting. On reconnect the flag is
  cleared and reapplied.
- **Idempotency/ordering:** Reading the setting and resolving eligibility are read-only with
  respect to game state and produce the same result for the same slot data. No persistence is
  introduced.
- **Reversibility:** Because no item is granted and no check is sent, enabling the setting only
  changes what is shown at the location; nothing about player inventory or multiworld state is
  mutated by this change.

## 8. Data Model

No new persistent entities. The feature reuses existing in-memory structures:

- The generated location table, in which each Legend location already carries a Legend type marker
  and an Archipelago id.
- The seed's set of valid location ids (from `valid_locations` slot data).
- The scouted assignment cache mapping location id to assigned item name.
- A new in-memory on/off flag holding the resolved `legend_randomization` state, parallel to the
  existing gargoyle-key flag. Network-written, read on the game thread; no retention beyond the
  connection.

## 9. Integrations and Dependencies

- **Archipelago server / APCpp (inbound slot data):**
  - **Purpose:** Supplies `legend_randomization` and `valid_locations`.
  - **Information exchanged:** The toggle value and the list of valid location ids.
  - **Direction:** Server → client, delivered through the existing slot-data raw callbacks.
  - **Constraints:** Slot data arrives before the authenticated state; the setting name is a fixed
    external contract (`legend_randomization`).
  - **Failure behavior:** Missing or malformed setting → off (vanilla). Missing/empty valid
    locations → no Legend location is eligible.
  - **Authentication:** Uses the existing Archipelago connection; no new auth.
- **Archipelago scouting (existing):**
  - **Purpose:** Resolves the item name and art assigned to each eligible location.
  - **Direction:** Client requests scouts; server replies asynchronously.
  - **Constraints:** Only ids the seed reported as valid may be scouted; unknown ids cause the
    whole scout request to be rejected. Legend ids are added only when eligible.

## 10. Technical Architecture

The feature extends the existing Archipelago client, which already implements the identical
pattern for gargoyle keys. The affected responsibilities (described behaviorally, not as code):

- **Slot-data intake:** Register a raw callback for the `legend_randomization` key alongside the
  existing toggles, routed through the existing option-handler mapping. The handler resolves the
  value with the shared boolean/integer encoding and stores it in a new on/off flag.
- **Per-connection reset:** Include the new flag in the existing per-(re)connection reset so each
  connection starts off and is reapplied from its own slot data.
- **Accessor:** Provide a thread-safe accessor for the resolved state, mirroring the gargoyle-key
  accessor.
- **Scout set construction:** In the routine that builds the set of location ids to scout, include
  Legend-type ids when the new flag is on and the id is in valid locations, mirroring the existing
  gargoyle-key inclusion rule.
- **In-level replacement:** In the per-level location visitor, add a Legend branch that keeps the
  location vanilla unless the new flag is on and the id is valid; otherwise it resolves the
  assigned override for that location.
- **Art pre-pass:** Include the Legend type in the pre-pass that collects assigned record names so
  the replacement item's art is loaded for the level.
- **Logging:** Update the enumerations in log messages that currently say "chest, runestone and
  gargoyle key" so Legend locations are represented, consistent with existing log style.

Boundaries: No new components, storage, background processing, messaging, auth, caching, or
external services. No change to how legend items are applied to the player or to check-sending.

## 11. Technology Recommendations

- **Required:** Keep the implementation within the existing C++ Archipelago client and its current
  patterns and conventions (project standard; mirrors gargoyle-key randomization).
- **Preferred:** Reuse the existing slot-data option-handler registration, the shared on/off value
  encoding, the existing valid-locations set, the existing scout/replacement/art paths, and the
  existing test-only ingest helpers rather than introducing new mechanisms.
- **Recommended Alternatives:** None. Deviating from the established gargoyle-key pattern would add
  inconsistency without benefit.

## 12. Security and Privacy

No new security or privacy surface. The feature consumes existing slot data over the existing
connection and introduces no secrets, no new inputs from untrusted sources beyond what the client
already parses, and no new persisted or transmitted player data. Malformed slot data degrades
safely to off.

## 13. Performance and Scalability

Negligible impact. The added work is one extra flag read and one extra location-type branch across
the already-iterated location table per level, plus at most the existing Legend location ids added
to the one-time scout request. No new allocations of significance, no new per-frame cost beyond the
existing polling. (Assumption: Legend location count is small — on the order of one per applicable
realm — consistent with the existing table.)

## 14. Reliability and Failure Handling

- Missing/malformed `legend_randomization` → treated as off; a single log entry noting the invalid
  value, matching gargoyle-key behavior.
- Missing/empty valid locations → no Legend location eligible; existing "no valid locations" warning
  path already covers the scout request.
- Reconnection → flag reset and reapplied; cached assignments handled by the existing reconnect
  logic.
- Because no item is granted and no check is sent, a failure in this feature cannot corrupt player
  inventory or multiworld state; the worst case is a Legend location showing its vanilla item.

## 15. Observability

Reuse existing logging style:

- An informational log when the `legend_randomization` option is resolved (on/off), matching the
  existing per-option logs.
- A warning when the value is present but not a usable boolean/integer.
- The existing per-location "kept vanilla" trace extended to cover the Legend "not randomized"
  case, and the existing enumerations of swappable types updated to include Legend.

No new metrics, traces, or alerts are required.

## 16. Configuration and Environment

The only configuration is the per-seed `legend_randomization` slot-data setting supplied by the
server. No new client configuration files, environment variables, feature flags, or thresholds.

## 17. Implementation Considerations

- Follow the gargoyle-key randomization implementation as the reference; the same set of call sites
  is affected (slot-data key constant and doc comment, option-handler mapping, per-connection reset,
  accessor, scout-set builder, per-level visitor branch, art pre-pass type list, and log strings).
- No data migration, API versioning, or rollout sequencing is required; the behavior is inert until
  a seed sets `legend_randomization` on.
- Keep the feature isolated from `ProgressionState`, matching the gargoyle-key toggle, which does
  not feed progression.
- Verification should reuse the existing test-only ingest helpers for slot options and valid
  locations, and the existing assignment-cache test helper, following the gargoyle-key tests as a
  template.

## 18. Acceptance Criteria

- **AC-001:** With `legend_randomization` off, unset, or malformed, every Legend location shows its
  original legend item.
- **AC-002:** With `legend_randomization` on and a Legend location present in the seed's
  `valid_locations`, that location shows the multiworld item assigned to it (correct item and art).
- **AC-003:** With `legend_randomization` on and a Legend location absent from `valid_locations`,
  that location shows its original legend item.
- **AC-004:** Eligible Legend location ids are included in the scout request; ineligible ones are
  not (so the server does not reject the request).
- **AC-005:** Enabling `legend_randomization` leaves chest, barrel, runestone, gargoyle-key,
  beat-level, and crystal-type behavior unchanged.
- **AC-006:** On reconnection, the setting is reset to off and reapplied from the new connection's
  slot data.
- **AC-007:** The change does not grant the received multiworld item to the player and does not send
  a location check for Legend locations.

## 19. Requirements Traceability

| Requirement | Origin |
|-------------|--------|
| FR-001, FR-002 | Intent constraint: `legend_randomization` is the external on/off contract |
| FR-003, FR-005 | Intent constraint: mirror gargoyle-key valid-location gating |
| FR-004, FR-006 | Intent goal: show the multiworld item at eligible Legend locations |
| FR-007 | Existing per-connection reset convention for options and valid locations |
| FR-008, AC-007 | Intent scope narrowing: granting the item and sending the check are future stories |
| FR-009, AC-005 | Intent non-goal: do not change other location types |

## 20. Decisions and Assumptions

### Confirmed Decisions
- The slot-data setting name is exactly `legend_randomization` (user-confirmed external contract).
- Legend locations mirror gargoyle-key behavior: eligible only when the setting is on AND the id is
  in `valid_locations`; otherwise vanilla (user-confirmed).
- This change only replaces/shows the item in the level. Granting the received item and sending the
  location check are out of scope and deferred to a future story (user-confirmed).
- Legend locations already exist in the location table and are referenced from there; none are
  added or re-mapped (from intent).

### Assumptions
- `legend_randomization` uses the same value encoding as the existing toggles (JSON boolean, or
  integer where non-zero is on; absent/invalid is off). If the server instead sends a different
  encoding, the handler's interpretation would need adjustment. (Low impact; consistent with every
  existing toggle.)
- The `legend_randomization` toggle does not feed `ProgressionState`, matching the gargoyle-key
  toggle. If future work ties legend randomization to progression, that is a separate change.

## 21. Open Questions

There are no known open questions. The setting name, the gating behavior, and the scope boundary
(replace-in-level only, no grant, no check) are confirmed.
