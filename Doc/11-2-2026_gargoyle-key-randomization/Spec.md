# Spec: Gargoyle Key Location Randomization

## 1. Overview

This feature lets an Archipelago run replace the item shown at Gargoyle key locations with the
item the Archipelago seed placed there. When enabled for a run and valid for a given location, a
Gargoyle key floor pickup presents the seed-assigned item in the level instead of the vanilla
Gargoyle key. When not enabled or not valid, the location keeps its vanilla Gargoyle key.

Gargoyle keys become a fourth randomizable in-level location kind alongside chests, runestones,
and (progression-side) crystal/beat-level checks. The feature mirrors the existing standing
runestone override path end to end: scouting, assignment caching, art preloading, and in-level
item replacement. It is controlled by a new per-run slot setting, `gargoyle_key_randomization`,
and gated per location by the run's valid-location set.

This change governs only what item is shown in the level. Sending the Archipelago location check
when a Gargoyle key is collected, and applying the item the player receives from Archipelago, are
explicitly out of scope and handled in a future story.

## 2. Goals

- Replace the in-level item at eligible Gargoyle key locations with the seed-assigned item.
- Gate replacement on the new `gargoyle_key_randomization` slot setting combined with the run's
  valid-location set, evaluated per location.
- Preserve vanilla behavior exactly whenever replacement does not apply.
- Reuse the Gargoyle key locations already defined in the location mapping as the authoritative
  set of locations this feature acts on.
- Mirror the existing runestone override behavior (scouting, assignment caching, art preloading,
  trap-item substitution) so the two paths stay consistent and maintainable.

## 3. Non-Goals

- Sending the Archipelago location check when a Gargoyle key location is collected (future story).
- Applying or granting the item the player receives from Archipelago.
- Changing which Gargoyle key locations exist, or adding new ones.
- Changing how Gargoyle keys gate in-game progression (the gargoyle gates and their golden-icon
  requirements are unchanged).
- Randomizing other location kinds (chests, runestones, barrels, legends, crystals) or altering
  their existing behavior.
- Defining how a seed/world decides which Gargoyle key locations are valid; this feature only
  honors the valid-location set the run provides.

- Gargoyle mini-bosses that carry no pickup also leave a Gargoyle key when slain. They are covered by `Doc/12-10-2026_gargoyle-key-randomization-feature/Spec.md` (locations named `... - Gargoyle {n}`), not by this spec.
## 4. Users and Personas

- **Archipelago player:** Starts a run with a seed. Experiences the feature as the item that
  appears at Gargoyle key locations. Has no direct control beyond the slot setting chosen at seed
  generation time.
- **Seed / world author (indirect):** Decides, outside this project, whether a seed turns on
  `gargoyle_key_randomization` and which Gargoyle key locations are listed as valid. This feature
  consumes those decisions; it does not make them.

## 5. User Experience

### 5.1 Primary journey — eligible Gargoyle key location

- **Starting condition:** A run is active in Archipelago mode; the seed has
  `gargoyle_key_randomization` on; a specific Gargoyle key location is in the run's valid-location
  set; the server has reported (via scouting) the item placed at that location and it belongs to
  this player's slot.
- **System response:** On entering the level, the Gargoyle key floor pickup is shown as the
  seed-assigned item's figure instead of the vanilla Gargoyle key.
- **Result:** The player sees the seed-assigned item standing where the Gargoyle key would be.
- **Alternative paths:** If the assigned item is a floor-incompatible trap (Time Bomb), it is
  shown as the same stand-in the runestone path uses (Rotten Apple / `GAPPLE`).

### 5.2 Setting off

- **Starting condition:** The seed has `gargoyle_key_randomization` off, or provides no value for
  it, regardless of valid locations.
- **System response:** No Gargoyle key location is scouted or replaced.
- **Result:** Every Gargoyle key location shows the vanilla Gargoyle key, exactly as today.

### 5.3 Setting on, location not valid

- **Starting condition:** The seed has `gargoyle_key_randomization` on, but this specific Gargoyle
  key location is not in the valid-location set.
- **System response:** That location is not scouted or replaced.
- **Result:** That Gargoyle key location shows the vanilla Gargoyle key, while other eligible
  Gargoyle key locations in the same run may be replaced.

### 5.4 Setting on, no usable assignment

- **Starting condition:** The setting is on and the location is valid, but no assignment has been
  cached yet, the assigned item name is unrecognized, the item belongs to another player's slot,
  or the player's own slot is unknown.
- **System response:** The location is left vanilla (same skip rules as chests and runestones).
- **Result:** The vanilla Gargoyle key is shown; the outcome is logged at the existing log levels.

### 5.5 Setting on, replacement art unavailable

- **Starting condition:** The setting is on, the location is valid and assigned, but the assigned
  item's figure/art cannot be resolved or loaded for this level.
- **System response:** The location is left vanilla, mirroring the runestone "stays vanilla; art
  unavailable" behavior, with a warning logged.
- **Result:** The vanilla Gargoyle key is shown.

## 6. Functional Requirements

- **FR-001:** The system shall recognize a per-run slot setting identified by the slot-data key
  `gargoyle_key_randomization`, interpreted as a toggle consistent with the existing randomization
  toggles (JSON boolean, or integer where non-zero is on).
- **FR-002:** When the `gargoyle_key_randomization` slot data is absent or not interpretable as a
  toggle, the system shall treat the setting as off.
- **FR-003:** The system shall act only on the Gargoyle key locations already defined in the
  location mapping (type = Gargoyle key), using them as the authoritative set.
- **FR-004:** When the setting is on, the system shall include the run's valid Gargoyle key
  locations in the set of locations it scouts, so the server reports the item placed at each.
- **FR-005:** When the setting is off, the system shall not scout any Gargoyle key location.
- **FR-006:** For a given Gargoyle key location, the system shall replace the in-level item with
  the seed-assigned item only when all of the following hold: Archipelago mode is selected; the
  setting is on; the location is in the run's valid-location set; a cached assignment exists for
  the location; the assigned item belongs to the player's own slot; the item name resolves to a
  known mapping; and the player's own slot is known.
- **FR-007:** When any condition in FR-006 is not met, the system shall leave the Gargoyle key
  location vanilla and keep the vanilla Gargoyle key figure and contents unchanged.
- **FR-008:** The system shall preload the art/figures for seed-assigned items placed at eligible
  Gargoyle key locations in a level, so the replacement item renders, mirroring the chest and
  runestone art-preload path.
- **FR-009:** When a seed-assigned item cannot be shown as a floor pickup because it is a
  floor-incompatible trap (Time Bomb), the system shall substitute the same stand-in used by the
  runestone path (Rotten Apple / `GAPPLE`).
- **FR-010:** Evaluation shall be per location, so within one run some Gargoyle key locations may
  be replaced while others remain vanilla, according to the valid-location set.
- **FR-011:** The feature shall not send a location check when a Gargoyle key is collected, and
  shall not change how collecting a Gargoyle key grants in-game progression.
- **FR-012:** The feature shall not change the behavior of any non-Gargoyle-key location kind.

## 7. Product Behavior

- **Eligibility rule (per location):** replaced ⇔ (Archipelago mode selected) ∧
  (`gargoyle_key_randomization` on) ∧ (location in valid set) ∧ (usable own-slot assignment with a
  known item mapping). Otherwise vanilla.
- **Toggle parsing:** Identical to existing toggles — boolean `true`/`false`, or integer where
  non-zero is on; anything else or missing is off.
- **Defaults:** Setting defaults to off. All Gargoyle key locations are vanilla by default.
- **Ordering / idempotency:** Replacement is applied once at level load during the Archipelago
  override pass, and the result does not depend on the order locations are processed, consistent
  with the existing apply passes.
- **Logging:** Applied/vanilla outcomes are logged using the same log levels and summary style as
  the chest and runestone passes (per-location trace for skips, one info summary per pass).
- **Trap substitution:** Floor-incompatible trap items follow the runestone substitution rule.
- **Vanilla preservation:** When replacement does not apply, the Gargoyle key figure, contents,
  and in-game gating behavior are byte-for-byte the current behavior.

## 8. Data Model

No new persistent entities. The feature reuses existing in-memory structures:

- **Location mapping (`LocationInfo`):** Gargoyle key locations already exist with type = Gargoyle
  key (type value 7), real `localGameInstanceId`s, level, and Archipelago id. This is the
  authoritative location set (FR-003).
- **Valid-location set:** The run's set of location ids reported valid via the `valid_locations`
  slot data. Gargoyle key ids participate in the same set used for runestones.
- **Cached location assignments:** Item name + owning player per location id, populated from
  scouting. Gargoyle key ids populate this cache the same way chest/runestone ids do, once they
  are scouted (FR-004).
- **Progression/options state:** Gains one additional toggle for `gargoyle_key_randomization`
  alongside the existing level-unlock, realm-unlock, and shard toggles.
- **Item mapping (`ItemMapping`):** Unchanged; used to resolve an assigned item name to its
  in-game record/figure.

No change to save data, scenario data, or character profiles.

## 9. Integrations and Dependencies

- **Archipelago server (via APCpp):**
  - *Slot data:* Reads `gargoyle_key_randomization` (new) and the existing `valid_locations`.
    Direction: server → client, at connection time. Failure/absence of the new key → setting off.
  - *Scouting:* Sends location scouts (non-hint) for valid Gargoyle key locations when the setting
    is on; receives the placed-item info asynchronously. Direction: client ↔ server. The server
    rejects scouts for unknown location ids, so only valid ids are scouted.
  - *Authentication:* Scouting and own-slot resolution require the authenticated state, as today.
- **Level loading / world layout:** The in-level replacement plugs into the existing Archipelago
  override pass run during level load, reusing item-info appending, instance retargeting, and art
  loading used by chests and runestones.

No new external services, storage, or network endpoints.

## 10. Technical Architecture

- **Slot setting:** A new toggle key `gargoyle_key_randomization` is registered as a slot-data raw
  callback alongside the existing toggles and stored in the options/progression state. It is read
  on the game thread and written on the network thread, as the existing toggles are.
- **Scoutable set:** The set of location ids scouted is extended to include valid Gargoyle key
  locations when the setting is on. When the setting is off, Gargoyle key ids are excluded, so a
  run with the setting off scouts exactly what it does today.
- **Override resolution:** A Gargoyle-key apply pass resolves each Gargoyle key location of the
  level through the same resolution used for runestones: valid-location gate, cached own-slot
  assignment, known item mapping. An unresolved location yields no change (vanilla). The new pass
  is additionally gated on the `gargoyle_key_randomization` toggle.
- **In-level replacement:** The resolved item replaces the Gargoyle key floor pickup for the
  matching item instance, mirroring the runestone replacement (instance retargeting + figure
  placement), including validating that the vanilla instance is actually a Gargoyle key pickup
  before replacing it, and the Time-Bomb → Rotten Apple substitution.
- **Art preloading:** The set of record names preloaded for a level is extended to include the
  items assigned to eligible Gargoyle key locations, so their figures are reachable at placement
  time; an unreachable figure leaves the location vanilla.
- **Threading:** No new threading model. Slot data and scouts are handled on the APCpp network
  thread; resolution, replacement, and art loading happen on the game thread at level load, as
  today.

No implementation code is prescribed here; the architecture intentionally parallels the runestone
path so the implementation plan can reuse the shared `forEachLevelLocation` / apply-pass
machinery.

## 11. Technology Recommendations

- **Required:** C++ consistent with the existing engine; the APCpp client library for Archipelago
  communication; the existing slot-data, scouting, and level-loading mechanisms. No new
  dependencies.
- **Preferred:** Reuse the existing shared apply-pass and resolution helpers (the same ones chests
  and runestones use) rather than introducing a parallel mechanism, so the gating logic stays in
  one place.
- **Recommended alternatives:** None. Introducing a separate code path for Gargoyle keys is
  explicitly discouraged because it would duplicate the valid-location/own-slot/assignment gating.

## 12. Security and Privacy

Not security-sensitive. No authentication, authorization, user data, secrets, or PII are
introduced or changed. The only new external input is one boolean-like slot-data field, parsed
defensively (absent/invalid → off), consistent with the existing toggles.

## 13. Performance and Scalability

- The number of Gargoyle key locations is small (roughly one per level that has one; on the order
  of a dozen across the game), so the added scouting and per-location resolution are negligible.
- Replacement and art preloading run once per level load, on the same pass as chests and
  runestones, adding at most a handful of locations. No measurable performance impact is expected.
- **Assumption:** The added art for Gargoyle key replacements overlaps heavily with the art
  already loaded for chest/runestone replacements, so additional memory/load cost is minor. If a
  seed assigns many distinct, art-heavy items specifically to Gargoyle keys, per-level art load
  could grow modestly; this is bounded by the small number of Gargoyle key locations per level.

## 14. Reliability and Failure Handling

- **Missing/invalid slot data:** Setting treated as off; all Gargoyle keys vanilla.
- **No valid Gargoyle key locations in the seed:** Nothing scouted or replaced for Gargoyle keys.
- **Assignment not yet cached / unknown item / other player's item / unknown own slot:** Location
  left vanilla, logged at existing levels.
- **Art unavailable for an assigned item:** Location left vanilla with a warning, mirroring the
  runestone art-unavailable path.
- **Reconnect:** On reconnect, slot data and scouts are re-applied by the existing mechanism; the
  Gargoyle key toggle and scout set are refreshed the same way the other toggles and scouts are.
- No partial or corrupt in-level state results from any failure mode; the fallback is always the
  vanilla Gargoyle key.

## 15. Observability

- Reuse the existing Archipelago logging: per-location trace logs for skips ("kept vanilla"
  reasons) and one info summary per apply pass (applied/vanilla counts) for the Gargoyle key pass,
  matching the chest and runestone passes.
- The existing "own slot unknown" one-time info log continues to cover the Gargoyle key pass.
- No new metrics, traces, or alerting are required.

## 16. Configuration and Environment

- The only configuration is the per-run `gargoyle_key_randomization` slot setting supplied by the
  seed. There are no new local config files, environment variables, or feature flags in the port
  itself.
- No environment-specific behavior; the feature behaves identically wherever the game runs.

## 17. Implementation Considerations

- **Ordering:** Register the new slot-data toggle wherever the existing toggles are registered so
  it is applied before the level-load override pass runs.
- **Scout gating:** Ensure the scout-set construction consults the toggle, so turning the setting
  off restores the exact current scout behavior (regression-sensitive).
- **Shared machinery:** Extend the shared per-level location visitor / apply-pass to handle the
  Gargoyle key type with its toggle gate, rather than copying the runestone pass, to keep the
  gating rules single-sourced.
- **Vanilla validation:** Before replacing, validate the target instance is genuinely a Gargoyle
  key pickup (as the runestone path validates the runestone subtype), so a mapping error cannot
  silently replace the wrong item.
- **Future story seam:** Leave the collection path untouched; sending the location check on
  pickup is a separate, later change. The in-level replacement must not accidentally mark the
  location as checked.
- **Backward compatibility:** Seeds generated before this setting existed, or that omit the key,
  must behave exactly as today (setting off).

## 18. Acceptance Criteria

- **AC-001:** With `gargoyle_key_randomization` off (or absent/invalid), every Gargoyle key
  location shows the vanilla Gargoyle key, regardless of the valid-location set, and no Gargoyle
  key location is scouted.
- **AC-002:** With the setting on and a Gargoyle key location in the valid-location set and
  assigned an own-slot item with a known mapping, that location shows the seed-assigned item's
  figure in the level.
- **AC-003:** With the setting on and a Gargoyle key location not in the valid-location set, that
  location shows the vanilla Gargoyle key.
- **AC-004:** Within a single run with the setting on, Gargoyle key locations that are valid and
  assigned show the seed-assigned item while those that are not remain vanilla.
- **AC-005:** With the setting on, a valid Gargoyle key location whose assignment is missing,
  unrecognized, owned by another player, or whose own slot is unknown, shows the vanilla Gargoyle
  key.
- **AC-006:** With the setting on, a valid Gargoyle key location assigned a Time Bomb shows the
  Rotten Apple (`GAPPLE`) stand-in, matching the runestone substitution.
- **AC-007:** With the setting on, a valid Gargoyle key location assigned an item whose art cannot
  be loaded for the level shows the vanilla Gargoyle key, with a warning logged.
- **AC-008:** Collecting a Gargoyle key does not send a location check, and the in-game gargoyle
  gate progression behavior is unchanged in all of the above cases.
- **AC-009:** Chest, runestone, and all other location-kind behavior is unchanged relative to
  before this feature, including the scout set when the Gargoyle key setting is off.

## 19. Requirements Traceability

| Requirement | Origin |
| --- | --- |
| FR-001, FR-002 | Intent constraint: slot-data key `gargoyle_key_randomization`; confirmed default-off decision |
| FR-003 | Intent: reuse Gargoyle key locations already in the mapping |
| FR-004, FR-005 | Confirmed decision: gate Gargoyle key scouting on the toggle |
| FR-006, FR-007, FR-010 | Intent behavior rules (per-location eligibility) |
| FR-008 | Confirmed decision: preload replacement art, mirroring runestones |
| FR-009 | Confirmed decision: follow the runestone trap-substitution pattern |
| FR-011 | Intent non-goal: no location check / no item grant (future story) |
| FR-012, AC-009 | Intent non-goal: do not alter other location kinds |

## 20. Decisions and Assumptions

### Confirmed Decisions

- The slot-data key is exactly `gargoyle_key_randomization`, parsed as a toggle like the existing
  options; absent/invalid means off.
- Gargoyle key scouting is gated on the toggle: scouted only when the setting is on.
- The seed-assigned item's art is preloaded for the level so the replacement renders, mirroring
  the runestone/chest art path.
- Floor-incompatible trap items (Time Bomb) use the same Rotten Apple (`GAPPLE`) stand-in as the
  runestone path.
- Default behavior is off; all Gargoyle keys vanilla by default.
- Sending the location check on collection and granting received items are out of scope (future
  story).

### Recommendations (adopted)

- Extend the shared per-level apply-pass/resolution machinery rather than duplicating the
  runestone pass, to keep the eligibility gating single-sourced.

### Assumptions

- Gargoyle key locations already carry correct `localGameInstanceId`s pointing at genuine Gargoyle
  key floor pickups in each level. If an id were wrong, that location would be validated and left
  vanilla rather than replacing the wrong item (see FR/Implementation validation).
- The population of valid Gargoyle key ids is supplied by the seed/world via `valid_locations`;
  this port does not compute it. If a seed lists no Gargoyle key ids, nothing is replaced.

## 21. Open Questions

There are no known open questions. All previously identified decisions have been confirmed.
