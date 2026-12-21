# Intent: Always Honor Server-Placed Level Unlocks, Realm Unlocks, and Legend Items

Plane ticket: GAUNTLETDA-11

## 1. Goal
In Archipelago game mode, the game treats level unlock items, realm unlock items, and legend items as server-placed locations whenever the server lists them, without checking whether the matching randomization option is on. The server now always places these locations. When an option is off, it fills the location with the vanilla item. The game no longer needs to know which options are on, because the server's location list already says what is placed where.

## 2. User Tasks & Experience
- **Trigger:** A player connects to an Archipelago server and plays levels, realms, and legend pickups.
- **Feedback:** Every level unlock, realm unlock, and legend item location the server lists behaves as a randomized location. Picking one up sends the check and shows the item the server placed there. When randomization was off for that category, the server placed the vanilla item, so the player sees the vanilla item.
- **Action:** The player enters level portals and realm doors and collects legend items as usual.
- **Completion:** The player gets progress only from the items the server placed. Level portals and realm doors stay closed until the player owns the matching unlock item.

## 3. Scope Boundaries
### In-Scope
- Archipelago game mode only.
- Level unlock locations, realm unlock locations, and legend item locations are treated as server-placed whenever the server lists them, whatever the state of the level unlock, realm unlock, and legend randomization options.
- Level portals and realm doors always require their unlock items, whatever the state of the level unlock and realm unlock options.
- The game stops reading those three options to decide behavior.

### Out-of-Scope
- Non-Archipelago game modes, whose behavior does not change.
- Mirror shards. They already follow the server's location list.
- Gargoyle keys, barrels, and chests. Their current handling stays as it is.
- Changes to the server. It already places these locations.

## 4. Constraints
- **Security:** None specific to this change.
- **Privacy:** None specific to this change.
- **Compatibility:** The game must work with the updated server, which always places level unlocks, realm unlocks, and legend items.
- **Existing behavior:** Locations the server does not list stay vanilla, as they do today.

## 5. Verification & Acceptance Criteria
- [ ] With the level unlock, realm unlock, and legend randomization options off, the locations the server lists for these categories behave as server-placed locations.
- [ ] With those options on, the same locations behave the same way.
- [ ] Level portals and realm doors stay closed until the matching unlock item is owned, with the options on or off.
- [ ] Outside Archipelago mode, level portals, realm doors, and legend items behave as before.
- [ ] Mirror shards, gargoyle keys, barrels, and chests behave as before.
