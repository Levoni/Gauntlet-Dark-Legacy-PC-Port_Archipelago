# Intent: Barrel Item Randomization

## 1. Goal

When a player starts an Archipelago run with the `barrel_randomization` setting on,
the items found inside eligible barrels should be replaced with the items the
Archipelago server assigned to those barrel locations, instead of their vanilla
contents. This extends the existing in-level item randomization (which already
covers chests, runestones, legends, and gargoyle keys) to barrels, so that a
seed that randomizes barrels actually delivers randomized items when the player
breaks them.

This story covers only the local item replacement inside barrels. It makes barrel
locations behave like the other already-randomized location types from the
player's point of view.

## 2. User Tasks & Experience

- **Trigger:** The player starts an Archipelago run whose slot data turns
  `barrel_randomization` on, and the seed lists one or more barrel locations as
  valid, then enters a level containing eligible barrels.
- **Feedback:** When the player breaks an eligible, randomized barrel, it yields
  the item the server placed at that barrel location rather than the barrel's
  vanilla contents. Barrels whose location was not randomized continue to yield
  their vanilla contents.
- **Action:** The player breaks barrels during normal play as they always have;
  no new input or interaction is introduced.
- **Completion:** Each eligible barrel the player breaks delivers the correct
  item for its location, consistent with how chests and other randomized
  locations already behave in the same run.

## 3. Scope Boundaries

### In-Scope

- Replacing the contents of eligible barrels with the server-assigned item when
  `barrel_randomization` is on and the barrel's location is valid for the seed.
- Eligibility limited to ordinary item-holding barrels only. Exploding and poison
  barrels are never randomized and keep their vanilla behavior.
- Confirming the location data already represents only eligible barrels: the
  existing Archipelago location mapping and item/location JSON already enumerate
  only item-holding container barrels and exclude exploding and poison barrels, so
  no data change is required. Data correctness is in scope as a verification that
  this holds, not as an edit to the data.
- Honoring the same fallback behavior already used for floor pickups when an
  assigned item cannot be delivered as barrel contents (for example, the item
  that cannot be placed is substituted the same way floor pickups substitute it,
  and an unreachable/unknown item leaves the barrel's contents vanilla).
- Applying the existing seed-validity rule: a barrel is only randomized when the
  toggle is on and the barrel's location id is among the seed's valid locations.

### Out-of-Scope

- Sending or reporting the barrel location check to the Archipelago server when a
  barrel is broken. Delivering the location check for barrels is handled by a
  later story.
- Randomizing exploding or poison barrels, or converting any barrel type into a
  different type.
- Changing how chests, runestones, legends, or gargoyle keys are randomized.
- Any new UI, settings screen, or player-facing configuration for the barrel
  toggle (the setting arrives from the server slot data).
- Changing barrel breaking mechanics, drop animation, or the physical item-drop
  path beyond what is needed to deliver the replaced contents.

## 4. Constraints

- The slot data key is exactly `barrel_randomization`, as sent by the server. A
  value that is absent or not a recognized on/off value is treated as off.
- A barrel is randomized only when both conditions hold: `barrel_randomization`
  is on, and the barrel's location id is in the seed's valid locations. No
  additional gating beyond toggle plus valid-location membership is required.
- Only the item assigned to the player's own slot is applied; an assignment that
  belongs to another slot or names an item the game does not recognize leaves the
  barrel vanilla, consistent with existing location randomization.
- Barrel locations already exist in the Archipelago location mapping and already
  enumerate only eligible item-holding barrels; no change to the mapping or JSON
  data is required.
- Behavior must stay consistent with the existing randomized location types so a
  single run treats all randomized locations coherently.

## 5. Verification & Acceptance Criteria

- [ ] With `barrel_randomization` on and a barrel location listed as valid,
      breaking that eligible plain barrel yields the server-assigned item for that
      location instead of the vanilla contents.
- [ ] With `barrel_randomization` off, every barrel yields its vanilla contents,
      regardless of what valid locations the seed reports.
- [ ] A barrel whose location id is not among the seed's valid locations yields
      its vanilla contents even when `barrel_randomization` is on.
- [ ] Exploding and poison barrels are never randomized and retain their vanilla
      behavior in all cases.
- [ ] The Archipelago location mapping and item/location JSON data are confirmed to
      enumerate only eligible item-holding barrels, with no data edits required.
- [ ] When the assigned item cannot be delivered as barrel contents, the barrel
      applies the same fallback behavior as floor pickups (equivalent
      substitution, or vanilla contents when the item is unreachable/unknown).
- [ ] An assignment owned by another player's slot, or naming an unrecognized
      item, leaves the barrel's contents vanilla.
- [ ] No barrel location check is sent to the server when a barrel is broken
      (deferred to a later story).
