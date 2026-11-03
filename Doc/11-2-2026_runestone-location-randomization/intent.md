# Intent: Runestone Location Randomization

## 1. Goal
Standing runestones in the levels should take part in the Archipelago randomizer. When a runestone location is part of the player's seed, the runestone in the world is replaced by the Archipelago item assigned to that location. This makes runestone locations randomized in-game in the same way chest contents already are.

In this effort only the in-game replacement is delivered. Sending the location check to the multiworld when a randomized runestone is picked up is deferred to a later effort.

## 2. User Tasks & Experience
- **Trigger:** The player starts or continues an Archipelago run and enters a level that has a runestone.
- **Feedback:** If the runestone location is in the seed, the standing pickup shows the Archipelago item assigned to it, not a vanilla runestone. If the location is not in the seed, the vanilla runestone appears as it does today.
- **Action:** The player walks up to and picks up the standing item.
- **Completion:**
  - For a randomized runestone, the player does not receive the vanilla runestone from that pickup. The pickup behaves as the replacement item would in-game.
  - For a non-randomized runestone, the player receives the vanilla runestone as usual.

## 3. Scope Boundaries
### In-Scope
- Standing runestone pickups in levels.
- Using the runestone locations already defined in the Archipelago location mapping (type 3) as the source of truth for which runestones exist and what their location IDs are.
- Using the seed's valid-locations slot data to decide which runestone locations are randomized.
- Leaving a runestone vanilla when its location is not in the seed's valid locations.

### Out-of-Scope
- Sending the location check to the multiworld when a randomized runestone is picked up (deferred).
- Randomizing any other standing item category (food, treasure, keys, potions, power-ups, gargoyle keys, legends).
- Adding new runestone locations to the location mapping or changing existing location IDs.
- Changes to how chests and barrels are randomized.
- Changes to the Archipelago world definition or seed generation outside this game client.

## 4. Constraints
- **Location source:** Every randomized runestone must correspond to an existing runestone entry in the Archipelago location mapping. A runestone with no mapping entry is never randomized.
- **Seed authority:** The seed's valid-locations slot data alone decides whether a given runestone location is randomized. If the seed reports no valid runestone locations, or no usable valid-location data at all, all runestones stay vanilla.
- **Non-Archipelago play:** Runs that are not connected to Archipelago keep the existing vanilla runestone behavior.
- **Security / Privacy:** No new security or privacy constraints.

## 5. Verification & Acceptance Criteria
- [ ] In an Archipelago run, a runestone whose location is in the seed's valid locations appears as its assigned Archipelago item, not a vanilla runestone.
- [ ] Picking up a randomized runestone does not grant the vanilla runestone.
- [ ] A runestone whose location is not in the seed's valid locations stays vanilla and grants the normal runestone.
- [ ] If the seed reports no usable valid-location data, all runestones stay vanilla.
- [ ] Runs not connected to Archipelago behave as before.
- [ ] Chest and barrel randomization behaves as before.
