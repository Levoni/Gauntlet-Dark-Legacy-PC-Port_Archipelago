# Intent: Gate Chest Randomization Behind a Slot Flag

## 1. Goal
Chest item randomization in Archipelago mode should only happen when the seed explicitly turns it on. A player who has not enabled chest randomization for their slot should keep the game's original (vanilla) chest contents. This gives players and seed generators direct control over whether chests participate in the randomizer, and makes chest behavior consistent with the other randomizable location types (barrels, legend items, gargoyle keys), which already honor their own per-slot flags.

## 2. User Tasks & Experience
- **Trigger:** A player connects to an Archipelago multiworld with a seed generated for their slot. The seed either includes a `chest_randomization` flag or does not.
- **Feedback:** Behavior is observable in-game and in the logs: when the flag is on, chests at valid locations present randomized contents; when it is off (or absent), chests show their original contents. Log output reflects whether chest randomization was enabled for the slot.
- **Action:** No in-game action is required of the player. The flag is a property of their slot's configuration, read from the server on connect.
- **Completion:** When a level loads, each chest either holds a randomized item (flag on and the chest is a valid location) or its vanilla item (flag off, flag absent/unreadable, or the chest is not a valid location).

## 3. Scope Boundaries
### In-Scope
- Introducing a per-slot `chest_randomization` flag that controls whether chests participate in randomization, read from slot data on connect.
- Gating the **placement** decision for chests on this flag: deciding whether a randomized item should be assigned to a chest location.
- Requiring, explicitly, that a chest is a valid location for that slot in addition to the flag being on before it is randomized. This makes the existing valid-location requirement explicit for chests; it does not add new valid-location behavior.
- Excluding chest locations from server scouting when the flag is off, so the client does not request randomized chest assignments it will not use.
- Defaulting the flag to **off** when the seed does not send it or sends an unreadable value, consistent with the existing randomization flags.

### Out-of-Scope
- **Applying** the randomized item to a chest (writing the item into the chest, swapping the chest model, rendering contents). This is handled separately and will be done later.
- Changing randomization behavior for barrels, legend items, gargoyle keys, runestones, or any location type other than chests.
- Changing how valid locations themselves are determined or reported by the seed.
- Any change to the game's vanilla chest contents, choice-list resolution, or chest opening behavior.
- Adding an in-game UI or player-facing control for the flag.

## 4. Constraints
- **Behavioral consistency:** The flag must follow the same conventions as the existing randomization flags (barrel, legend, gargoyle key): read from slot data on connect, default off when missing or unreadable, and reset appropriately on reconnect.
- **Behavior change on existing seeds:** Because chests are randomized unconditionally today, defaulting the flag to off means seeds that do not specify `chest_randomization` will stop randomizing chests. This change in default behavior is intended and accepted.
- **No new valid-location logic:** The valid-location check for chests must reuse the existing notion of valid locations; it is being made explicit, not extended.

## 5. Verification & Acceptance Criteria
- [ ] When the seed sends `chest_randomization` as on, chests at valid locations for the player's slot have randomized items placed; chests that are not valid locations keep vanilla contents.
- [ ] When the seed sends `chest_randomization` as off, no chest has a randomized item placed, regardless of valid-location status.
- [ ] When the seed does not send `chest_randomization`, or sends a value that cannot be read as a flag, chest randomization is treated as off.
- [ ] When the flag is off, chest locations are not requested from the server during scouting.
- [ ] Barrel, legend, gargoyle key, runestone, and all other location types behave exactly as they did before this change.
- [ ] Vanilla chest contents, choice-list resolution, and chest opening behavior are unchanged.
