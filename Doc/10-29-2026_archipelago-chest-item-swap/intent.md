# Intent: Archipelago Randomizer Replaces Chest Contents on Level Load

## 1. Goal

When a player starts the game in Archipelago mode, the items found inside chests should be the items the Archipelago randomizer assigned to those locations, rather than the game's original (vanilla) chest contents. This lets the game participate in an Archipelago multiworld, where each chest acts as a location whose reward is decided by the randomizer.

The change should keep the Archipelago logic self-contained in the Archipelago client. The surrounding engine and game code should only make simple calls to ask the client for the data and apply it, so game systems stay unaware of Archipelago internals.

## 2. User Tasks & Experience

- **Trigger:** The player selects Archipelago as the game mode from the start menu, and a level loads.
- **Feedback:** Chests that correspond to an Archipelago location present the randomizer-assigned item — both when previewed (for example, X-Ray) and when opened — instead of the original item. Chests that do not correspond to an Archipelago location look and behave exactly as they do in the normal game.
- **Action:** The player opens chests during normal play.
- **Completion:** Opening a mapped chest yields the Archipelago-assigned item for that location; opening an unmapped chest yields its original contents.

## 3. Scope Boundaries

### In-Scope
- Persisting Archipelago mode selection so it survives switching between menus and scenes, exposed to the rest of the game through a single long-lived Archipelago client (a singleton or otherwise globally reachable instance) with a public indicator that Archipelago was chosen as the game mode at startup.
- On level load, replacing the contents of each chest that maps to a known Archipelago location with the Archipelago-assigned item for that location.
- Leaving chests that have no mapped Archipelago location with their original authored contents, unchanged.
- Performing a full swap of both the item the chest grants and how the item appears (data and visual), since every possible Archipelago chest reward is an item that already exists in the game.
- Expanding the item mapping so it covers every item that can appear in a chest, including sub-items represented as separate entries in the mapping.
- Keeping the Archipelago decision logic inside the Archipelago client, so the engine and game code only invoke the client to obtain the replacement data and apply it.

### Out-of-Scope
- Sending location checks to the Archipelago server when a chest is opened. This is a separate, later feature.
- Handling Archipelago items that do not already exist in the game.
- Receiving items sent to this player by other worlds, granting them, or any other Archipelago interaction beyond replacing chest contents on level load.
- Any change to behavior when the game is not started in Archipelago mode.

## 4. Constraints

- When Archipelago mode is not active, chest behavior must remain identical to the current game.
- The Archipelago client must remain the owner of the replacement logic; game and engine code integrating with it should be limited to simple, single-purpose calls.
- Chests are matched to Archipelago locations by their local game instance identifier, which the client already associates with Archipelago location IDs.

## 5. Verification & Acceptance Criteria

- [ ] Selecting Archipelago mode at the start menu establishes a persistent client that remains available after leaving the start menu and moving into gameplay scenes.
- [ ] The client exposes a public indicator that reports whether Archipelago was selected as the game mode at startup.
- [ ] When a level loads in Archipelago mode, every chest whose instance maps to an Archipelago location has its contents replaced with the Archipelago-assigned item for that location.
- [ ] A replaced chest both grants and visually presents the Archipelago-assigned item (full data and visual swap).
- [ ] A chest with no mapped Archipelago location retains its original contents and appearance.
- [ ] The item mapping includes an entry for every item that can appear in a chest, with sub-items represented as separate entries.
- [ ] When the game is not in Archipelago mode, chest contents and appearance are unchanged from the current game.
- [ ] Replacement is driven by the game/engine making simple calls into the client, with the decision logic residing in the client.
