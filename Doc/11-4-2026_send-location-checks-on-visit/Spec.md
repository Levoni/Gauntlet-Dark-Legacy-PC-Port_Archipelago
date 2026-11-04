# Spec: Send Archipelago Location Checks When a Randomized Location Is Visited

## 1. Overview

In Archipelago mode, the game should report a "location check" to the Archipelago
server the moment a player reaches a randomized location through normal play — opening
a chest, triggering a trapped chest, taking a randomized floor pickup, waking a
randomized floor Death, defeating a level, completing a crystal type, or earning a
realm's mirror shard by beating its boss.

Today the randomizer already places and swaps items at these locations and scouts them,
and it already *detects* two of these events (level beaten and crystal type complete)
for logging only. It does not tell the server any location was found. As a result the
multiworld never releases the items assigned to those locations and never advances.
This feature closes that gap: visiting a randomized location sends its check exactly
once, honoring the per-type randomization slot settings, with a persisted record of
which locations have already been checked so a check is never sent twice across the
life of a run. The already-checked record is scoped to the Archipelago session (the
multiworld seed/slot).

This is intended to be a comprehensive change covering every randomized location type,
so that no reachable location is left unreportable.

Receiving items back from the server is explicitly out of scope and handled in a future
story.

## 2. Goals

- Send a location check to the Archipelago server at the in-game moment each kind of
  randomized location is visited, comprehensively across every location type: chests,
  trapped chests/bombs, barrels, runestones, legend items, gargoyle keys, floor Deaths,
  beat-level, crystal-type, and mirror-shard locations.
- Honor each location type's randomization slot toggle: send a check only for a
  location whose type is enabled in the seed and that the seed actually contains.
- Convert the existing level-beaten and crystal-type notifications from detect-and-log
  into actual sends.
- Wire the mirror-shard locations (which exist in the table but are currently
  table-only) so a realm's shard location is checked when its boss is defeated.
- Guarantee each location's check is sent at most once per run, surviving save/reload
  and in-level checkpoint rewinds, with the record scoped to the Archipelago session
  (seed/slot).
- Allow any member of a local co-op party to trigger a location's check, sending one
  check per location regardless of who reached it.
- Change nothing about local gameplay outcomes or behavior outside Archipelago mode.

## 3. Non-Goals

- Receiving items from the server and granting them to the player (future story).
- Changing which in-game objects are randomized locations, or editing the location or
  item tables and their ids.
- Changing how locations are scouted, how items are swapped, or how items are placed
  into a level.
- Adding any new on-screen UI, HUD, or player-facing notification for a sent check
  beyond the multiworld's own reactions.
- Changing the vanilla behavior of a floor Death (frozen statue that wakes on touch).
  This story only adds a location-check send at its wake; it does not alter how the Death
  spawns, wakes, fights, or is killed.
- Reacting to the server's `onLocationChecked` confirmation callback beyond what is
  needed for the already-checked record (no gameplay reaction is built on it here).

## 4. Users and Personas

- **Randomizer player (primary):** A player running the game in Archipelago mode as part
  of a multiworld. They expect that reaching a location in the game releases its item to
  whoever owns it in the multiworld, the same as any other Archipelago game.
- **Co-op party members (primary):** Two to four local players sharing one run. Any of
  them reaching a location must release its check; the location belongs to the run, not
  to an individual player.
- **Other multiworld players (secondary):** Players in other worlds who receive the
  items placed at this game's locations. They are affected only indirectly: a sent check
  is what releases their item.

## 5. User Experience

The player's local experience of each event is identical to today. The only observable
difference is in the multiworld: the item at a visited location is released to its owner
and the server reflects the check. No new prompt, sound, or HUD element is introduced in
this story.

### 5.1 Opening a randomized chest

- **Starting condition:** A randomized chest stands shut in a level, chest randomization
  on in the seed.
- **User action:** A party member opens the chest.
- **System response:** When the chest finishes opening, its location check is sent (once).
  The chest's contents behave exactly as they do today.
- **Result:** The multiworld releases the item assigned to that chest.
- **Edge cases:** A chest whose assigned contents is a Death still sends the chest's check
  on open; the live Death spawns as it does today.

### 5.2 Triggering a trapped chest (bomb)

- **Starting condition:** A randomized chest assigned a Time Bomb (rendered as a trapped
  chest), chest randomization on.
- **User action:** A party member opens the trapped chest.
- **System response:** At the moment the trap triggers on opening, the chest's location
  check is sent (once), whether or not the triggering player survives the blast.
- **Result:** The multiworld releases the item assigned to that chest.
- **Alternative path:** A trapped chest set off indirectly by another blast (chain
  reaction) with no opening player does **not** send a check (see Section 7.2).

### 5.3 Taking a randomized floor pickup (barrel, runestone, legend, gargoyle key)

- **Starting condition:** A floor location (barrel contents, runestone, legend item, or
  gargoyle key) has been randomized and its type's toggle is on.
- **User action:** A party member touches/takes the pickup.
- **System response:** The location check is sent (once) at the moment the pickup is
  taken.
- **Result:** The multiworld releases the item assigned to that location.
- **Edge cases:** A Time Bomb assigned to a floor location is substituted with a Rotten
  Apple pickup by the randomizer; taking that pickup sends the location's check like any
  other floor pickup. A Death assigned to a floor location is handled separately (see
  Section 5.4) because it spawns as an enemy rather than a pickup.

### 5.4 Waking a randomized floor Death

- **Starting condition:** A floor location (runestone, legend item, or gargoyle key) was
  assigned a Death by the multiworld and its type's toggle is on. The Death stands at the
  location's position as a frozen statue, exactly as a vanilla frozen Death placement does.
- **User action:** A party member touches/approaches the frozen Death, waking it.
- **System response:** At the moment the floor Death is first woken, the location's check
  is sent (once). The Death then wakes, rises, and fights exactly as it does today.
- **Result:** The multiworld releases the item assigned to that location.
- **Edge cases:** The check is tied to the Death being woken, not killed — the Death may
  never be killed, so the wake is the "visited" moment. If the party flees and the Death
  is never woken, the location is not checked (it has not been reached).

### 5.5 Beating a level

- **Starting condition:** A randomizable level is in progress in Archipelago mode.
- **User action:** The party beats the level.
- **System response:** The level's beat-level location check is sent (once). The existing
  beat-level detection now sends rather than only logging.
- **Result:** The multiworld releases the item assigned to the beat-level location.

### 5.6 Completing a crystal type

- **Starting condition:** The party is collecting crystals of a given type (gates 2–8).
- **User action:** The party's crystal count for that type first reaches its threshold.
- **System response:** The crystal-type location check is sent (once). The existing
  crystal-type detection now sends rather than only logging.
- **Result:** The multiworld releases the item assigned to the crystal-type location.

### 5.7 Earning a realm's mirror shard (boss defeat)

- **Starting condition:** A realm's boss is being fought, shard randomization on.
- **User action:** The party defeats the boss, at the moment the shard would be granted
  in vanilla.
- **System response:** The realm's mirror-shard location check is sent (once), for the
  boss event as a whole (not once per standing player).
- **Result:** The multiworld releases the item assigned to that realm's mirror-shard
  location.

### 5.8 Outside Archipelago mode

- No checks are sent for any of the above, and gameplay is unchanged.

## 6. Functional Requirements

| ID | Requirement |
|----|-------------|
| FR-001 | When a randomized chest finishes opening, the game sends that chest's location check, provided chest randomization is on and the chest is a valid location in the seed. |
| FR-002 | When a trapped chest is triggered by a party member opening it, the game sends that chest's location check at the moment the trap triggers, regardless of whether the triggering player survives. |
| FR-003 | A trapped chest detonated indirectly by a blast chain (no opening player) does not send a location check. |
| FR-004 | When a party member takes a randomized barrel pickup, the game sends that barrel's location check, provided barrel randomization is on and it is a valid location in the seed. |
| FR-005 | When a party member takes a randomized runestone, the game sends that runestone's location check, provided it is a valid location in the seed. |
| FR-006 | When a party member takes a randomized legend item, the game sends that legend item's location check, provided legend randomization is on and it is a valid location in the seed. |
| FR-007 | When a party member takes a randomized gargoyle key, the game sends that gargoyle key's location check, provided gargoyle key randomization is on and it is a valid location in the seed. |
| FR-007a | When a floor location (runestone, legend, or gargoyle key) was assigned a Death and that frozen floor Death is first woken, the game sends that location's check, provided the location's type toggle is on and it is a valid location in the seed. The check is tied to the wake, not the kill. |
| FR-007b | The originating layout instance id of a randomized floor Death is propagated from placement through to the wake event so the location id can be resolved; waking the Death does not otherwise change its vanilla spawn/wake/combat behavior. |
| FR-008 | When a randomizable level is beaten, the game sends that level's beat-level location check, provided the level has a location row and it is valid in the seed. The existing `notifyLevelBeaten` path now sends. |
| FR-009 | When a crystal type (gate 2–8) first reaches its completion threshold, the game sends that crystal-type location check, provided it is valid in the seed. The existing `notifyCrystalTypeComplete` path now sends. |
| FR-010 | When a realm's boss is defeated at the moment its shard would be granted in vanilla, the game sends that realm's mirror-shard location check, provided shard randomization is on and the shard location is valid in the seed. |
| FR-011 | A location check is sent only while Archipelago mode is selected and the client is connected. |
| FR-012 | A location check for a given location id is sent at most once per run; a location already recorded as checked is never re-sent. |
| FR-013 | The already-checked record is scoped to the Archipelago session (seed/slot), persisted with the save, and restored on load, so previously checked locations are not re-sent after a save/reload. |
| FR-014 | A location check is not sent during a speculative (non-committed) simulation pass used for checkpoint rewind; it is sent only on the committed pass. |
| FR-015 | Any member of a local co-op party can trigger a location's check; the location is checked once for the run regardless of which member reached it. |
| FR-016 | A location check is not sent for a location type whose randomization toggle is off, nor for a location the seed did not report as valid. |
| FR-017 | Mirror-shard location ids are resolved from the boss's tower order via a shard-location lookup; the mirror-shard location block is contiguous and ordered by tower order 1–10. |
| FR-018 | Reporting a location visit does not alter the local gameplay outcome of that visit. |

## 7. Product Behavior

### 7.1 Trigger seams per location type

Each randomized location type has one in-game trigger. The location id is resolved at
that seam, gated by the type's toggle and the seed's valid-location set, then a send is
attempted (subject to the once-only guard).

| Type | Trigger moment | Location id resolution | Gate |
|------|----------------|------------------------|------|
| Chest | Chest finishes opening | level name + chest's layout instance id | chest randomization + valid |
| Bomb (trapped chest) | Trap triggers on opening | same as chest | chest randomization + valid |
| Barrel | Barrel's randomized pickup taken | level name + barrel instance id | barrel randomization + valid |
| Runestone | Floor pickup taken | level name + pickup's layout instance id | valid (runestones have no separate toggle) |
| Legend | Floor pickup taken | level name + pickup's layout instance id | legend randomization + valid |
| Gargoyle key | Floor pickup taken | level name + pickup's layout instance id | gargoyle key randomization + valid |
| Floor Death | Frozen floor Death first woken | level name + Death's originating layout instance id | the host location's toggle (runestone/legend/gargoyle key) + valid |
| Beat level | Level beaten | level's row beat-location id | mode selected + level has a row + valid |
| Crystal type | Gate threshold first met | crystal-type id for the gate (2–8) | mode selected + valid |
| Mirror shard | Boss defeated / shard granted | shard-location id from tower order (1–10) | shard randomization + valid |

### 7.2 Death handling

Death can appear at two kinds of randomized location, and each has a distinct trigger:

- **Death as chest contents:** Opening the chest sends the chest's location check (FR-001)
  on the chest's open event, exactly like any other chest; the live Death then spawns as
  today. No separate Death handling is needed for the chest case.
- **Death at a floor location (runestone, legend, gargoyle key):** The randomizer places a
  floor-location item by repointing the layout instance to the assigned item's record.
  Unlike a Time Bomb (which cannot lie on the floor and is substituted with a Rotten Apple
  pickup), a Death is placed as its real placed-enemy record: it spawns at the location as a
  **frozen Death statue that wakes on player touch**, exactly as a vanilla frozen Death does.
  Its "visited" moment is therefore the wake, not a pickup and not a kill. The location check
  is sent when the frozen floor Death is first woken (FR-007a), gated by the host location
  type's toggle and the seed's valid-location set.

Because a floor Death is an enemy rather than a pickup, its originating layout instance id is
not carried to the wake event in the current code. This story must propagate that instance id
from placement through to the wake seam so the location id can be resolved (FR-007b), without
otherwise changing the Death's vanilla spawn, wake, combat, or death behavior.

### 7.3 Once-only guard and idempotency

- A persisted set of already-checked location ids backs FR-012/FR-013. Before sending a
  check for a location id, the game consults this set; if present, it does not send.
- A send is recorded as checked when `sendLocationCheck` is invoked for a connected
  client. The in-game seams are also naturally once-only (a chest opens then is gone, a
  pickup is taken then gone, a boss falls once), but the persisted set is the authoritative
  guard against re-sends across checkpoint rewinds and save/reload.
- The Archipelago server also treats checks as a set and ignores a re-sent id, so a
  re-send is harmless on the server; the local guard exists to prevent re-sends and the
  associated log noise.

### 7.4 Co-op and simulation re-execution

- All trigger seams run inside the shared level simulation and fire for whichever party
  member reached the location; the check is per-location, not per-player (FR-015). Shard
  and crystal events fire once for the party even though they may grant to multiple
  members.
- The level simulation supports checkpoint rewind and runs a speculative, no-side-effects
  pass. Sends must occur only on the committed pass (FR-014). Combined with the persisted
  already-checked set, a rewind that replays an open or pickup does not produce a second
  send.

### 7.5 Not connected / mode off

- When Archipelago mode is not selected, or the client is not connected, no send is
  attempted and the already-checked set is not consulted or modified (FR-011). Existing
  behavior and gameplay are unchanged.

## 8. Data Model

### 8.1 Already-checked locations (new)

- **Entity:** A set of Archipelago location ids that have been successfully sent for the
  current run.
- **Ownership:** Belongs to the Archipelago session — the multiworld seed/slot the player
  is connected to — because a location check is global to the run rather than to a single
  co-op character. (Confirmed decision.) It is persisted alongside the save so it survives
  save/reload.
- **Attributes:** The location ids checked, plus enough session identity (seed/slot) to
  associate the set with its multiworld so it is applied only to the matching session.
- **Lifecycle:** Starts empty for a new session. An id is added when its check is sent. It is
  serialized on save and restored on load for the same session. It is not cleared by normal
  play. A different seed/slot has its own set and does not inherit another session's checks.
- **Sensitivity:** None; contains only location ids.

### 8.2 Existing tables (unchanged, referenced)

- The location table (`ArchipelagoLocations.inc`) already contains all location types,
  including the mirror-shard rows (ids 25508–25517, tower order 1–10) that this story
  wires up. These are referenced, not modified.
- `LevelUnlockRow` provides the beat-level location id per level; `crystalLocationId(gate)`
  provides crystal-type ids. A new shard-location lookup (`shardLocationId(order)`) resolves
  the contiguous mirror-shard block from tower order, mirroring the existing
  `crystalLocationId` helper.

## 9. Integrations and Dependencies

- **Archipelago server (via APCpp):**
  - **Purpose:** Receive location checks and release items to their owners.
  - **Information exchanged:** Outbound location check (a location id) via the existing
    `sendLocationCheck` path. Inbound: the server's confirmation callback
    (`onLocationChecked`) may be used to populate/confirm the already-checked set.
  - **Direction:** Primarily outbound for this story.
  - **Failure behavior:** If the client is not connected, no send occurs (FR-011). A failed
    send is logged and does not crash the game; such a location is not recorded as checked,
    so it can be retried on a later visit or session.
  - **Authentication:** Uses the already-established authenticated connection; this story
    adds no new auth.

## 10. Technical Architecture

- **Client boundary (engine):** `ArchipelagoClient` owns the send path, the location
  lookups, the toggle/validity queries, and the already-checked set. It exposes a single
  guarded entry point that resolves + gates + dedupes + sends, so game-side seams do not
  each reimplement the gating logic. The existing `notifyLevelBeaten` and
  `notifyCrystalTypeComplete` are changed to send (via the guarded path) rather than only
  detect/log.
- **New lookup:** A `shardLocationId(order)` helper (alongside `crystalLocationId`) maps
  tower order 1–10 to the contiguous mirror-shard location block.
- **Game-side seams:** The game calls the client at the trigger points identified in
  Section 7.1:
  - Chest/bomb: the chest-opened dispatch (where the trapped-chest detonation is already
    dispatched), resolving the location from the chest's layout instance id.
  - Floor pickups (barrel, runestone, legend, gargoyle key): the pickup-taken seam, which
    already has access to the pickup's layout instance id and the level name.
  - Floor Death (runestone/legend/gargoyle-key location assigned a Death): the frozen-Death
    wake seam. The originating layout instance id must be threaded from placement (where the
    layout instance is read) through the statue representation to the wake event so the
    location can be resolved; the check is sent when the statue is first woken.
  - Beat level / crystal type: the already-wired notify calls.
  - Mirror shard: the boss-defeat shard-grant seam, resolving the location from the boss's
    tower order.
- **Floor-Death instance-id propagation:** A floor Death currently loses its layout instance
  id at placement (the enemy/statue representation and its runtime events carry only their own
  ids, not the layout index). This story adds a path to carry the layout instance id to the
  wake seam. This is the one part of the feature that reaches into the enemy/statue subsystem
  rather than the Archipelago seams, and it must not alter vanilla Death behavior.
- **Level name:** Resolved at each seam from the level reference's directory name (the
  "LEVELxx" code), as existing Archipelago apply passes already do.
- **Persistence:** The already-checked set is serialized with the save data and restored on
  load, associated with its Archipelago session (seed/slot). Because it is session-global, it
  is stored once rather than duplicated per co-op character.
- **Speculative-pass safety:** Sends are issued only on the committed simulation pass, not
  the speculative rewind pass.

## 11. Technology Recommendations

- **Required (by project conventions / existing code):** C++20; `ArchipelagoClient` and
  APCpp for all server communication; the existing location/item tables and
  `ProgressionItems` helpers; nlohmann::json for save serialization (matching existing save
  code); Catch2 for C++ tests.
- **Preferred:** Keep all gating (mode, connection, toggle, validity, dedupe) inside
  `ArchipelagoClient` behind one entry point, consistent with how `applyChestOverrides`,
  `notifyLevelBeaten`, and the toggle queries already centralize Archipelago logic.
- **Recommended alternatives:** None. No new library or technology is warranted.

## 12. Security and Privacy

- No new authentication, authorization, secrets, or sensitive data. The already-checked set
  contains only location ids. Outbound traffic is limited to location checks over the
  existing authenticated Archipelago connection; no project code, secrets, or user data is
  transmitted beyond the location id.

## 13. Performance and Scalability

- The number of locations per run is bounded by the location table (low thousands at most),
  and sends occur at discrete, infrequent player events. Membership checks against the
  already-checked set occur at the moment of a visit, not per frame. Performance impact is
  negligible.
- **Assumption:** Per-visit checks and a per-run id set are well within budget; no batching
  or throttling is required.

## 14. Reliability and Failure Handling

- **Not connected:** No send; no state change (FR-011). The location can be checked on a
  later visit or session.
- **Send failure:** Logged; the location is not recorded as checked, allowing a retry.
- **Checkpoint rewind:** The speculative pass never sends; the persisted set prevents a
  re-send when the committed pass replays an already-checked visit (FR-012, FR-014).
- **Save/reload:** The persisted set restores prior checks so they are not re-sent (FR-013).
- **Server duplicate protection:** The server ignores a re-sent id, so even an unexpected
  re-send does not double-grant.

## 15. Observability

- Each send is logged (the existing `sendLocationCheck` trace, plus the existing
  detect/location logs for named locations). A skipped send (toggle off, not valid, already
  checked, not connected) should be logged at a low level with the reason, consistent with
  the existing `detectLocation` "not in this seed" trace. No metrics or alerts are required
  for this story.

## 16. Configuration and Environment

- No new configuration files or environment variables. Behavior is governed by the existing
  Archipelago slot-data toggles (`chest_randomization`, `barrel_randomization`,
  `legend_randomization`, `gargoyle_key_randomization`, shard randomization) and the seed's
  valid-locations list, all already received from the server.

## 17. Implementation Considerations

- Builds on the existing progression-items/locations work (prior plan in
  `Doc/10-31-2026_archipelago-progression-items-locations/`); the mirror-shard rows and the
  `notify*` detection scaffolding already exist and are extended here.
- The save-format change (adding the already-checked set) must load older saves gracefully
  by defaulting to an empty set, consistent with how existing save fields default.
- Order of work: add the `shardLocationId` helper and the guarded send/dedupe entry point in
  `ArchipelagoClient`; add session-scoped save persistence for the already-checked set; convert
  the two `notify*` methods to send; wire the chest/bomb, floor-pickup, and boss-shard seams;
  then do the floor-Death instance-id propagation and wake-seam send.
- Care is required at the chest and floor-pickup seams to send only on the committed pass and
  to map the in-game index to the correct layout instance id before resolving the location.
- The floor-Death path is the highest-risk sub-task because it touches the enemy/statue
  subsystem. It should preserve vanilla spawn/wake/combat/death behavior exactly; the only
  added behavior is one location-check send on first wake. The implementation plan should
  confirm a reusable wake seam exists rather than inventing new wake logic, consistent with
  the runestone spec's constraint on reusing vanilla Death behavior.

## 18. Acceptance Criteria

- [ ] AC-01: Opening a randomized chest (chest randomization on, chest valid) sends that
      chest's location check exactly once.
- [ ] AC-02: Opening a randomized trapped chest sends its check at the moment the trap
      triggers, even when the triggering player dies in the blast.
- [ ] AC-03: A trapped chest detonated by a blast chain (no opener) sends no check.
- [ ] AC-04: Taking a randomized barrel, runestone, legend, or gargoyle-key pickup sends that
      location's check once when its type's toggle is on and it is valid.
- [ ] AC-05: Opening a chest whose contents is a Death sends the chest's check on open; no
      additional check is produced by the spawned Death.
- [ ] AC-06: A floor location assigned a Time Bomb presents a Rotten Apple pickup; taking it
      sends the location's check like any floor pickup.
- [ ] AC-06a: A floor location (runestone/legend/gargoyle key) assigned a Death spawns a frozen
      Death at the location and sends the location's check once when the Death is first woken
      (not on kill), with its type toggle on and the location valid.
- [ ] AC-06b: A floor Death that is never woken (party does not approach it) sends no check.
- [ ] AC-06c: Waking the floor Death does not change its vanilla spawn, wake, combat, or death
      behavior apart from the single location-check send.
- [ ] AC-07: Beating a randomizable level sends its beat-level check once (the notify path now
      sends).
- [ ] AC-08: Completing a crystal type (gate 2–8) sends its crystal-type check once (the notify
      path now sends).
- [ ] AC-09: Defeating a realm's boss sends that realm's mirror-shard check once, at the vanilla
      shard-grant moment, when shard randomization is on.
- [ ] AC-10: With a location type's toggle off, visiting a location of that type sends no check.
- [ ] AC-11: A location that is not valid in the seed sends no check.
- [ ] AC-12: Any co-op party member can trigger a location's check; the location is checked once
      regardless of which member reached it.
- [ ] AC-13: A location already checked is never re-sent — including after a checkpoint rewind,
      after a save/reload, and for the floor-Death wake (re-entering the room does not re-send).
- [ ] AC-14: No check is sent on the speculative (non-committed) simulation pass.
- [ ] AC-15: Outside Archipelago mode (or when disconnected), none of the above sends occur and
      gameplay is unchanged.
- [ ] AC-16: An older save with no already-checked record loads as an empty set and does not
      re-send previously found locations incorrectly (it starts fresh).

## 19. Requirements Traceability

| Requirement | Origin |
|-------------|--------|
| FR-001, FR-002 | Intent: send on chest open / bomb trigger regardless of survival |
| FR-003 | Code reality: blast-chain detonation has no opener (confirmed) |
| FR-004–FR-007 | Intent: all randomized location types, honoring per-type toggles |
| FR-005 (no legend/gargoyle-style toggle for runestones) | Code: runestones are scouted/validated without a separate toggle |
| FR-007a, FR-007b | Intent (Death as floor pickup = send on touch) + code reality that a floor Death is a frozen wake-on-touch enemy whose layout instance id is not currently propagated |
| FR-008, FR-009 | Intent + code: convert existing detect-only notify calls to sends |
| FR-010, FR-017 | Intent: mirror shards granted at boss defeat; user decision to add shard-location helper |
| FR-011 | Intent constraint: only in Archipelago mode / connected |
| FR-012–FR-014 | User decision: persisted already-checked object scoped to the session/seed and tied to the save; speculative-pass safety from code reality |
| FR-015 | User decision: any co-op member can trigger a send |
| FR-016 | Intent: honor slot toggles; code: valid-locations set |
| FR-018 | Intent constraint: do not change local gameplay outcome |

## 20. Decisions and Assumptions

### Confirmed Decisions

- This is a comprehensive change covering every randomized location type, including floor
  Deaths, so no reachable location is left unreportable. (User-confirmed.)
- Death as chest contents is checked on chest open (like any chest). (User-confirmed.)
- Death at a floor location (runestone/legend/gargoyle key) is a real frozen wake-on-touch
  Death — not substituted with a Rotten Apple (only Time Bomb is substituted). Its check is
  sent when the frozen floor Death is first woken, and this requires propagating the Death's
  originating layout instance id to the wake seam. (User-confirmed, corrected from an earlier
  draft after verifying the runestone-randomization behavior in code.)
- The two existing detect-and-log notifications (level beaten, crystal type complete) are
  changed to actually send the check. (Intent + user-confirmed.)
- Mirror-shard checks are sent at the vanilla shard-grant moment on boss defeat, once per
  boss event, gated by the shard randomization toggle, using a new `shardLocationId(order)`
  helper over the contiguous mirror-shard block (ids 25508–25517). (User-confirmed.)
- Idempotency is provided by a persisted "already-checked" data object, updated when a
  location is successfully sent, scoped to the Archipelago session (seed/slot) and serialized
  with the save. (User-confirmed.)
- Any local co-op party member can trigger a location's check; one check per location.
  (User-confirmed.)
- Trapped chests set off by a blast chain (no opener) do not send a check. (Recommendation
  grounded in code; adopted.)

### Assumptions

- The floor-Death wake is the correct "visited" moment (not the kill), matching the vanilla
  "stays frozen until touched" behavior and the runestone spec. *If incorrect* (e.g. a
  preference to check on kill), the send seam would move to the Death kill event, which is
  less reliable because a Death may never be killed.
- A reusable vanilla wake seam exists to hang the floor-Death send on and to carry the layout
  instance id to. *If incorrect* (no reusable seam without new wake logic), that is raised with
  the developer during planning rather than inventing new wake logic (per the runestone spec's
  constraint).
- Older saves without the already-checked record load as an empty set and begin tracking
  fresh. *If incorrect* (e.g. a desire to backfill from server state on first connect), an
  additional reconciliation step using the server's checked-locations would be added.
- Per-visit sends and a per-session id set have negligible performance cost; no batching is
  needed. *If incorrect*, a batched or throttled send could be introduced without changing
  observable behavior.

## 21. Open Questions

There are no known open questions. The scope (comprehensive, all location types including
floor Deaths), trigger moments, gating, idempotency model, and session/seed-scoped
persistence have been confirmed. The Death floor-location question was resolved by verifying
the runestone-randomization behavior in code: a floor Death is a real frozen wake-on-touch
enemy, so its check is sent on wake, and the one implementation risk (propagating the layout
instance id to the wake seam without reusable wake logic) is captured as an assumption to
confirm during planning rather than an open question.

## 22. Verification Status (implementation complete 2026-11-04)

Implemented on branch `feat/archipelago` as 13 commits (`9fd7b455` … `bbcd0991`). Build and the
relevant test tags are green: `[archipelago]` (271 cases), `[checked]`, `[check]`, `[shard]`,
`[death]`/`[death-statue]`, `[level-opponents]`, `[opponent-placements]`, `[pickups]`, and the
native-state regression tags `[native-state-digest]` (81), `[native-equality]` (48),
`[local-rewind]` (172). The only failing case in the suite is the pre-existing, unrelated
`PlaySceneLocalRewindTests.cpp` `level := "G2"` stack-overflow documented in
`Doc/verification-reference.md`.

How each acceptance criterion is verified:

| AC | Status | How verified |
|----|--------|--------------|
| AC-01 chest open sends once | ✅ | Unit: `checkLevelLocation` chest on-case (`[check]`); seam wired in the committed `ChestEvent::Opened` dispatch |
| AC-02 bomb on trigger, survive-independent | ✅ (by construction) | Same `Opened` seam fires for a trapped chest before/at detonation, independent of player survival |
| AC-03 blast-chain (no opener) sends nothing | ✅ (by construction) | The chain path never reaches `dispatchChestEvent`; confirmed in code |
| AC-04 barrel/runestone/legend/gargoyle pickup | ✅ (by construction) | `PartyPickups::take` grant-site seam → type-aware resolver; resolver toggle gating unit-tested |
| AC-05 in-chest Death on open | ✅ (by construction) | In-chest Death is a normal chest open; covered by the chest seam |
| AC-06 Time Bomb floor → Rotten Apple pickup | ✅ (by construction) | Vanilla substitution unchanged; pickup seam sends like any floor pickup |
| AC-06a floor Death on first wake | ✅ | Unit: approach-wake test (`[death-statue]`) sends once + dedupes |
| AC-06b un-woken floor Death sends nothing | ✅ (by construction) | Send only fires on the woken false→true transition |
| AC-06c vanilla Death behavior preserved | ✅ | Native-state/rewind suites green; only additive send |
| AC-07 beat-level | ✅ | Unit: `notifyLevelBeaten(7,0)` sends id 63 (`[check]`) |
| AC-08 crystal type | ✅ | Unit: `notifyCrystalTypeComplete(2)` sends 25501 (`[check]`) |
| AC-09 mirror shard on boss defeat (shard rando on) | ✅ | Unit: `notifyShardEarned(1)` on/off cases (`[check]`); wired in `BossSequence::fallen` |
| AC-10 toggle off → no send | ✅ | Unit: chest off-case; resolver `typeRandomizationOn` per type |
| AC-11 not-valid-in-seed → no send | ✅ | Unit: `checkLocation` not-valid case |
| AC-12 any co-op member triggers; once per location | ✅ (by construction) | Seams run in the shared simulation for any visitor; dedupe gives once-per-location |
| AC-13 never re-sent (rewind, reload, re-wake) | ✅ | Unit: dedupe + persistence round-trip (`[check]`); floor-Death re-wake dedupe test. Persistence is production-wired in `Gauntlet` (save on every party save + shutdown flush; load once per connection) — see below |
| AC-14 no send on speculative pass | ✅ (by construction) | Seams on committed paths only (`events != nullptr`); confirmed in code |
| AC-15 outside AP mode / disconnected → no send, unchanged | ✅ | Unit: mode-off and not-authenticated cases (`[check]`) |
| AC-16 older save → empty set, no spurious re-send | ✅ | Unit: `CheckedLocations` defaults empty; load rejects foreign/absent payloads (`[checked]`) |

"By construction" rows are single-line seam calls into already-unit-tested logic (the resolver,
`checkLocation`, and the `notify*` helpers), verified by static review in the two-stage per-task
review plus a clean build and green regression tags; they are not driven by a dedicated
end-to-end gameplay test because standing up a full level/party/connected-server harness would be
disproportionate for one-line wiring. No known acceptance criterion is unmet.

### Persistence wiring (FR-013/AC-13/AC-16)

The session-scoped already-checked set (`CheckedLocations`, seed+slot tagged) is persisted and
restored in the game layer (`src/game/app/Gauntlet.cpp`), keeping the engine client free of
filesystem knowledge:

- **Save:** `Gauntlet::persistArchipelagoChecks()` writes `<saveDirectory>/archipelago-checked.json`
  via the atomic `replaceTextFile`, called after every party save (`saveLocalParty`) and as a final
  flush in `onShutdown()` immediately before `shutdownSession()`.
- **Load:** once per connection, in `onUpdate()`, gated on `connectState() == Ready` (authenticated,
  so the session is already bound by `pollScouts` earlier the same frame) with a latch reset on
  disconnect so a reconnect reloads. A missing file (first run) or a payload whose seed/slot does
  not match the bound session is ignored and the run starts fresh (AC-16).

A final whole-implementation review confirmed this closes the persistence requirement end-to-end
(not merely in unit tests), that `checkLocation` is the sole send choke point for all ten location
types, and that no native-state/rewind regression was introduced.
