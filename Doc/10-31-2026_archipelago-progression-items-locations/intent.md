# Intent: Randomized Progression Items and Level/Crystal Completion Locations

## 1. Goal

In Archipelago mode, the things that normally gate the player's progress through the game should become randomized items, and finishing parts of the game should become randomized locations. The randomizer can then hide a portal, a realm door, or a mirror shard anywhere in the multiworld, and reward the player for beating levels and fully collecting crystal types.

Three kinds of progression become Archipelago items:

- **Mirror shards**: the window glass pieces (called "shards" in the game).
- **Level unlocks**: the portal to each individual level, including the first level of every realm.
- **Realm unlocks**: the crystal-gated realm doors.

Two kinds of achievements become Archipelago locations:

- **Beating a level.**
- **Collecting every crystal of one crystal type.**

## 2. User Tasks & Experience

- **Trigger:** The player plays in Archipelago mode, and the player's slot information from the Archipelago server says the randomized progression option is turned on.
- **Feedback:** Mirror shards, level portals, and realm doors no longer open from the game's own conditions. They open only when the player owns the matching Archipelago item. Each of the new items has its own Archipelago identity and name and is shown with a placeholder apple appearance for now. A dedicated image and model will replace it later.
- **Action:** The player plays normally: they beat levels and gather crystals in levels.
- **Completion:** Beating a level, or collecting the full count of a crystal type, completes the matching Archipelago location. The item received for unlocking a portal, a realm, or a shard is what actually opens the way.

When the option is not turned on in the slot information, shards, portals, and realm doors behave exactly as they do in the normal game.

## 3. Scope Boundaries

### In-Scope

- Defining Archipelago items for every mirror shard, every level portal (including the first level in each realm), and every crystal-gated realm door, each with a unique Archipelago item ID and name.
- Showing these items with a placeholder apple appearance wherever an item's appearance is needed.
- Replacing the game's own shard, portal, and realm-gate conditions with ownership of the matching Archipelago item, only when the slot information turns the option on.
- Defining a "beat level" location for every randomizable level, placed in the level it belongs to. Its ID follows the existing per-level block pattern, added after the last existing entry for that level.
- Defining one "collect all crystals" location per crystal type. The check belongs to the realm where the most crystals of that type can be gathered in levels. The tower is excluded from that determination. The first crystal gate (the smallest, about 15 to 25 crystals) is not a location.
- Giving the crystal completion locations IDs starting 500 above the first ID of the last randomizable level in the existing location records, one per crystal type in a consistent order.
- Removing the Test realm levels from the set of possible locations. Test levels are not randomized.

### Out-of-Scope

- Actually sending location checks to the Archipelago server.
- A final Archipelago image and model for the new items (a placeholder apple is used for now).
- Receiving items sent from other worlds and granting them to the player beyond what is needed for these unlock items to take effect.
- Any change to game behavior when the slot information does not turn the option on, or when not in Archipelago mode.

## 4. Constraints

- When the option is off, or Archipelago mode is not active, shards, portals, realm doors, and level completion behave identically to the current game.
- Whether the new behavior is active is decided only by the player's slot information from the Archipelago server.
- Test levels must never appear as Archipelago locations.
- Existing location and item IDs must not change. New IDs are added without renumbering existing ones.
- The Archipelago client remains the owner of Archipelago-specific decisions, as established by the earlier chest item swap work. Game code integrates through simple calls.

## 5. Verification & Acceptance Criteria

- [ ] With the option on, a mirror shard counts toward the game's shard requirements only when its Archipelago item is owned.
- [ ] With the option on, every level's portal, including the first level of each realm, opens only when its Archipelago item is owned.
- [ ] With the option on, every crystal-gated realm door opens only when its Archipelago item is owned.
- [ ] With the option off, shards, portals, and realm doors behave exactly as in the current game.
- [ ] Each new item has a unique ID and name, and appears as a placeholder apple.
- [ ] Every randomizable level has a "beat level" location, placed in its own level, with an ID following the existing block pattern after that level's last existing entry.
- [ ] There is exactly one "collect all crystals" location per crystal type, excluding the smallest first-gate type, placed in the realm with the most crystals of that type (tower excluded).
- [ ] Crystal completion location IDs start 500 above the first ID of the last randomizable level in the existing records.
- [ ] No Test realm level appears among the locations.
- [ ] No existing item or location ID changes.
- [ ] No location checks are sent to the Archipelago server.
