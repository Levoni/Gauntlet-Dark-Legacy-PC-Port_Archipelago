# Intent: Send Archipelago Location Checks When a Randomized Location Is Visited

## 1. Goal

In Archipelago mode, the game should tell the Archipelago server that a randomized
location has been "checked" the moment a player reaches it in play — picks up the
item, opens the chest, triggers the trap, beats the level, completes a crystal type,
or earns a mirror shard. Today the randomizer places and swaps items at these
locations and even detects some of these events, but it does not report the visit to
the server, so the multiworld never learns the location was found and the items
assigned to other players are never released. This change closes that gap: visiting a
randomized location releases its check.

## 2. User Tasks & Experience

- **Trigger:** A player in the current run reaches a randomized location through
  normal play — opens or detonates a chest, picks up a randomized floor item
  (including a loose Death), opens a container holding a Death, defeats a level,
  completes a crystal type, or earns a realm's mirror shard by beating its boss.
- **Feedback:** The multiworld reacts as it does for any location check (the item at
  that location is released to its owner, and the server/other clients reflect the
  check). The visiting player's local experience is unchanged from vanilla for that
  event.
- **Action:** No extra action is required of the player beyond playing the game; the
  check is sent automatically as a side effect of the in-game event.
- **Completion:** The location is recorded as checked on the server exactly once, and
  repeating or revisiting the same location does not send it again.

## 3. Scope Boundaries

### In-Scope

- Sending a location check when any randomized location is visited, for every
  location type the randomizer supports and the seed has enabled:
  - Chests (opened).
  - Trapped chests / bombs — sent at the moment the trap triggers on opening,
    whether or not the triggering player survives.
  - Barrels.
  - Runestones.
  - Legend items.
  - Gargoyle keys.
  - Loose floor items, including a Death placed in the level — sent when the item is
    touched/activated.
  - A Death inside a chest — sent when the chest is opened (not when touched).
  - Beat-level locations — the existing level-beaten notification sends the check.
  - Crystal-type-complete locations — the existing crystal-type notification sends the
    check.
  - Mirror-shard locations — sent at the moment a realm's mirror shard would be
    granted in vanilla (on defeating that realm's boss).
- Honoring the per-type randomization slot settings: a location check is sent only for
  location types whose randomization toggle is on in the seed. When a type's toggle is
  off, visiting that location sends nothing.
- Converting the existing level-beaten and crystal-type notifications from
  detect-and-log into actual sends.
- Allowing any player in a local co-op party to trigger the send for a location; one
  check is sent per location regardless of which party member reached it.
- Sending each location's check at most once per location for the run.

### Out-of-Scope

- Receiving items from the Archipelago server (granting the player the item the server
  sends back). This is handled in a future story.
- Adding, removing, or re-balancing which in-game objects are randomized locations, or
  changing the location/item tables and their ids.
- Changing how items are scouted, swapped, or placed into the level.
- Any new UI, notification, or on-screen feedback for a sent check beyond the
  multiworld's own reactions.

## 4. Constraints

- A location check must be sent at most once per location for the run; revisiting or
  re-triggering the same location must not resend it.
- A check must only be sent while Archipelago mode is selected and the client is
  connected; outside Archipelago mode the game behaves exactly as vanilla.
- A check must only be sent for a location the seed actually contains and whose
  location-type toggle is enabled; the game must not send checks for locations the
  seed did not include or for types the seed turned off.
- The trigger moments must match vanilla event timing: the mirror-shard check fires
  when the shard would be granted in vanilla, the bomb check fires when the trap
  triggers on opening, the in-chest Death check fires on chest open, and the loose
  Death check fires on touch/activation.
- Reporting a location visit must not change the local gameplay outcome of that visit
  (what the opening or touching player experiences in the level stays as it is today).

## 5. Verification & Acceptance Criteria

- [ ] Opening a randomized chest (chest randomization on) sends that chest's location
      check.
- [ ] Opening a randomized trapped chest / bomb sends its check at the moment the trap
      triggers, even when the triggering player does not survive.
- [ ] Visiting a randomized barrel, runestone, legend item, or gargoyle key sends that
      location's check when its type's toggle is on.
- [ ] Touching a randomized loose floor item, including a loose Death, sends that
      location's check.
- [ ] Opening a chest whose randomized contents is a Death sends the chest's location
      check on open.
- [ ] Beating a randomized level sends that level's beat-level location check (the
      existing notification now sends rather than only logs).
- [ ] Completing a crystal type sends that crystal-type location check (the existing
      notification now sends rather than only logs).
- [ ] Defeating a realm's boss sends that realm's mirror-shard location check at the
      moment the shard would be granted in vanilla.
- [ ] When a location type's randomization toggle is off in the seed, visiting a
      location of that type sends no check.
- [ ] Any player in a local co-op party can trigger a location's check; the location
      is reported checked once regardless of which party member reached it.
- [ ] A given location's check is sent at most once; revisiting or re-triggering it
      sends nothing further.
- [ ] Outside Archipelago mode, none of the above sends occur and gameplay is
      unchanged.
