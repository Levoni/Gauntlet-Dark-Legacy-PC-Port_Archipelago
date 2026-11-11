# Intent: Generic Archipelago Item Model for Items With No In-Game Equivalent

## 1. Goal
When an Archipelago item that has no matching Gauntlet item is placed at a location that can hold swapped contents, the player should see a dedicated Archipelago-branded model in the world instead of the location's vanilla contents.

Today these locations keep their vanilla contents because there is nothing to show. That hides the fact that the location holds a randomized item, and it makes the world look the same whether or not a check there matters to the multiworld. A single recognisable model fixes this: players can tell at a glance that a spot is an Archipelago check.

Items with no in-game equivalent are:
- items belonging to another player, including items from other games
- the player's own level unlocks
- the player's own realm unlocks
- the player's own mirror shards

## 2. User Tasks & Experience
- **Trigger:** The player enters a level containing a location (chest, barrel, runestone spot, legend item spot or gargoyle key spot) whose assigned item has no in-game equivalent.
- **Feedback:** The location shows the Archipelago model, spinning like other pickups, instead of its vanilla contents. Items that already have an in-game equivalent keep their existing look.
- **Action:** The player opens, breaks or collects the location as they would with any other.
- **Completion:** The location check is sent to the Archipelago server. Nothing is granted locally by collecting it.

## 3. Scope Boundaries
### In-Scope
- Displaying the Archipelago model at every location type that can currently swap its contents: chests, barrels, runestone spots, legend item spots and gargoyle key spots.
- Using the supplied Archipelago model and texture, kept with the Archipelago assets, as the single look for all items listed in the Goal.
- Collecting such a location only sends its check to the server and grants nothing locally.
- Own level unlocks, realm unlocks and mirror shards reaching the player through normal receipt of items from the server rather than through collecting the location. The user accepts that this may change how these items behave today.
- Teaching the engine's model loading to read OBJ models as well as the game's native models.
- Keeping the loading of the Archipelago model, and its use in the item and art tables, within Archipelago-specific code rather than in general game code.
- Falling back to the location's vanilla contents if the Archipelago model or texture cannot be loaded, as already happens for other missing art.

### Out-of-Scope
- Different looks for different item classifications (progression, useful, filler, trap). A later effort will add these.
- Changing how items that already have an in-game equivalent look or behave.
- Locations that are not physical spots in a level (beat-level, crystal-type and mirror-shard checks that are triggered by events rather than collected).
- New announcements or messages beyond what the game already shows when a check is sent.
- Importing models from other games, or art for specific other games' items.

## 4. Constraints
- **Model support:** OBJ loading is added to the general model loader so any OBJ model can be used. It does not replace support for native models, and existing native model loading must behave as before.
- **Ownership of Archipelago art:** The Archipelago-specific code, not the general loader, decides which model represents these items and is responsible for loading it and registering it in the Archipelago tables.
- **Item identity:** Existing Archipelago item ids and existing mappings must not change.
- **Existing behavior:** Items with an in-game equivalent keep their current art, pickup behavior and location checks. Existing tests are the contract.
- **Rights:** Only art the project has the right to ship is used. The supplied model and texture are the project's own.

## 5. Verification & Acceptance Criteria
- [ ] A chest, barrel, runestone spot, legend item spot and gargoyle key spot holding another player's item each show the Archipelago model.
- [ ] The same locations show the Archipelago model when they hold the player's own level unlock, realm unlock or mirror shard.
- [ ] Locations holding items with an in-game equivalent look and behave exactly as before.
- [ ] Collecting or opening a location that shows the Archipelago model sends its check and grants no item locally.
- [ ] Own level unlocks, realm unlocks and mirror shards are still granted when the server delivers them.
- [ ] The model loader loads an OBJ model with its texture, and native models load as before.
- [ ] If the Archipelago model or texture is missing, affected locations keep their vanilla contents and a warning is logged.
