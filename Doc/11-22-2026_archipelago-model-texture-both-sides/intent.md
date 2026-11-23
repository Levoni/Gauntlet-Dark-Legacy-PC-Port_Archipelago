# Intent: Generic Archipelago Item Model Texture Renders on Only One Side

## 1. Goal
The generic Archipelago item model should display its texture across all of its faces, so it looks correct and complete from every viewing angle when a location shows it.

Today the model shows texture on only one side, and the opposite side appears untextured. That makes a deliberate, recognisable Archipelago-check marker read as broken or unfinished art depending on where the player is standing. Once fixed, the model is a clean, consistent visual marker that a spot is an Archipelago check from wherever the player views it.

## 2. Problem Context & User Experience
- **Current Behavior:** When a location (chest, barrel, runestone spot, legend item spot or gargoyle key spot) shows the generic Archipelago item model, the model's texture appears on only one side/face-set. Viewed from the other direction, that side shows no texture and looks blank or flat. The model therefore reads as incomplete depending on the viewing angle.
- **Expected Behavior:** The same model and texture render fully, with the texture visible on all faces of the model, so it looks correct and complete from every viewing angle.

## 3. Scope Boundaries
### In-Scope
- Making the generic Archipelago item model (the supplied ARCHIPELAGO model and its texture) display its texture on all faces so it looks correct from all angles.
- Applying the fix everywhere that model is currently displayed: chests, barrels, runestone spots, legend item spots and gargoyle key spots.

### Out-of-Scope
- Any Archipelago model other than the generic item model.
- Changing the model's shape, scale, spin, or placement.
- Changing location collect/check behavior, item identity, or item mappings.
- Items that have an in-game equivalent (they keep their existing art).
- Native model loading for the rest of the game.

## 4. Constraints
- **Same assets:** The fix uses the project's own existing model and texture; no new art is introduced. Only art the project has the right to ship is used.
- **No behavior change:** Collecting/opening these locations and sending their checks to the server behaves exactly as before.
- **Existing tests are the contract:** Existing behavior and tests must keep passing, and the change must not alter how other models render.

## 5. Verification & Acceptance Criteria
- [ ] A location showing the generic Archipelago model displays the model with its texture visible on all faces.
- [ ] The model looks correct and complete when viewed from multiple directions (front, back and sides), with no untextured or blank faces.
- [ ] The fix applies at each location type that shows the generic model (chest, barrel, runestone spot, legend item spot and gargoyle key spot).
- [ ] Locations and items with an in-game equivalent look and behave exactly as before.
- [ ] Collecting/opening a location that shows the model still sends its check and grants nothing locally.
- [ ] Other native/game models are unaffected by the change.
