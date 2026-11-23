# Spec: Render the Generic Archipelago Item Model on All Faces

Source intent: `intent.md` in this folder. Scope: one bounded rendering fix, so a single spec.

## 1. Overview

The generic Archipelago item model (the `ARCHIPELAGO` figure that stands in for any swapped location's item with no in-game equivalent — see `Doc/11-10-2026_archipelago-generic-item-model/Spec.md`) is a single flat plane carrying the Archipelago texture. The renderer culls a model's back faces by default, so this plane shows its texture only from one side: from the other side it is blank, and while it spins it goes edge-on and vanishes at those angles. That makes a deliberately recognisable Archipelago-check marker read as broken or unfinished art depending on where the player is standing.

This fix turns on both-face rendering for that one figure so the texture reads on every face from every angle. It is a scoped change: only the generic figure becomes double-sided; every other model in the game keeps default backface culling. No shape, scale, spin, placement, art or collect behavior changes.

## 2. Goals

- G1. The generic Archipelago item model shows its texture on all of its faces, complete from every viewing angle.
- G2. The change is scoped to the generic figure only; every other placed item and model keeps default backface culling.
- G3. No behavior change: collect/open, check reporting and the "grants nothing" pickup behave exactly as before.
- G4. All existing tests pass unchanged.

## 3. Non-Goals

- Changing the model's shape, scale, spin, placement or orientation.
- Any Archipelago model other than the generic item model.
- New or different art. The existing texture is used as-is, shown on both faces.
- Changing location collect/check behavior, item identity, or item mappings.
- Changing how items with an in-game equivalent look, behave or are granted.
- Changing native model loading or rendering for the rest of the game.
- Re-authoring the generic model as a real three-dimensional mesh (out of scope; the single-plane art is what ships).

## 4. Users and Personas

| User | Relationship |
|---|---|
| Player in an Archipelago seed | Sees the model from every angle at checks; it no longer reads as blank on one side. |
| Co-op party members | See the same, now consistent, marker from their own viewpoints. |
| Maintainer | Keeps the figure consistent without touching the renderer or other models. |

## 5. User Experience

### J1. Generic model at any swap location
- **Start:** A chest, barrel, runestone, legend item or gargoyle key spot shows the generic Archipelago model.
- **Action:** The player walks around the location (or watches the model spin in place).
- **Response:** The texture is visible on all faces from every direction — front, back and sides. It no longer looks blank or flat from one side, and it stays visible through the spin instead of vanishing edge-on.
- **Result:** The marker reads as a complete, recognisable Archipelago check from wherever the player is standing.

### J2. In-game-equivalent item
- Looks and behaves exactly as before, including which faces render.

### Edge cases
- Missing generic art: the location keeps its vanilla contents as today; this fix does not run, because the generic figure is never created.
- Co-op: both players see the same double-sided marker. No change to who may collect or how the check is reported.
- Chest contents: the item that comes out of a chest shows the same double-sided texture from every angle as the floor pickups.

## 6. Functional Requirements

| ID | Requirement |
|---|---|
| FR-001 | The generic Archipelago item model renders its texture on all of its faces, so it looks complete from every viewing angle. |
| FR-002 | Both-face rendering is applied to the generic figure and to the generic figure only. Every other placed item and model keeps its default backface culling. |
| FR-003 | The figure is made double-sided at the moment its model is created for the level (its single bind point), so every display of it — chest contents as well as floor pickups — inherits the same setting. |
| FR-004 | The change covers all five location types that show the generic model: chest, barrel, runestone spot, legend item spot and gargoyle key spot. |
| FR-005 | Making the figure double-sided changes nothing about how the location is collected or opened: the same short sound plays, the model is removed, the check is reported once, and nothing is granted locally. |
| FR-006 | The model's shape, scale, spin, placement, texture and collision are unchanged. Only which faces are drawn changes. |
| FR-007 | Locations whose generic art is missing or unreadable still fall back to their vanilla contents, as today. |
| FR-008 | The setting is safe to apply more than once to the same figure and has no adverse effect on the one shared figure that many locations reuse. |
| FR-009 | Items with an in-game equivalent keep their existing art, behavior and checks. |
| FR-010 | All existing tests pass without modification. |

## 7. Product Behavior

- **Rendering:** The figure draws its front and back faces. A flat single-plane model therefore shows the same texture from both directions and stays visible at the angles where it currently goes edge-on.
- **Scope:** The double-sided flag belongs to the generic figure's model instance. It is not a global rendering change and does not touch other models' draw state.
- **Collection:** Unchanged (FR-005). The pickup is still consumed, the short sound plays, the check is sent once, and nothing is granted locally.
- **Co-op:** Both participants see the same marker; sharing and reporting rules are unchanged.

## 8. Data Model

| Entity | Description | Ownership / lifecycle |
|---|---|---|
| Generic figure model | The single model bound for the `ARCHIPELAGO` figure, now drawn with both faces. | Created once per level in which the figure is shown; shared by every location that uses it; released with the level. |
| Backface-culling flag | The figure's existing per-model flag that the renderer already reads when drawing. | Default is "cull back faces"; set to "draw both faces" for the generic figure only. |

No persisted save data, ledger, network or server data changes.

## 9. Integrations and Dependencies

| Dependency | Purpose | Failure behavior |
|---|---|---|
| Renderer backface-culling path | Decides, per draw, whether back faces are culled, from the flag the model sets. | Unchanged. |
| Figure cache (per tree / archive / device) | Creates the generic figure's model once and shares it across locations. | The flag is applied at creation; re-applying is a no-op. |
| Generic item record (`ARCHIPELAGO`) | Identifies the one figure that must be double-sided. | Unchanged. |
| Generic art (model + texture) | Supplied once; used on both faces. | Missing art keeps vanilla (FR-007); the flag is never reached. |

## 10. Technical Architecture

The model already carries a per-model flag that the renderer reads when it draws, and already exposes a setter whose stated purpose is exactly this case — "draws both faces of every part: a flat decal seen from either side" (`TreeModel::setDoubleSided`, `src/engine/world/TreeModel.h`). It defaults to culling back faces, and the renderer enables or disables culling from that flag on each draw (`src/engine/render/opengl/OpenGlRenderDevice.cpp`). An in-project effect already uses the same setter for a flat quad that must read from either side (`BlobShadow`, `src/game/effects/BlobShadow.cpp`).

The generic figure's model is bound exactly once per level, at its single creation point in the placed-items figure builder (`PlacedItems::makeFigure`, `src/game/level/PlacedItems.cpp`), and can be scoped so it applies only when the item is the generic record (`kGenericItemRecord`, `src/game/level/ArchipelagoGenericItem.h`). Both display paths flow through this one bind:

- Floor pickups (barrel, runestone, legend item, gargoyle key) render the item's model directly.
- Chest contents reuse the same bound model — the chest path attaches the placed item rather than building a second model (`LevelFixtures::syncChestContents`, `src/game/level/LevelFixtures.cpp`).

Applying the flag once at creation, scoped to the generic record, therefore covers every location type. This is a small, additive, behavior-preserving change; the implementation plan pins the exact call site and guard predicate.

## 11. Technology Recommendations

- **Required:** the existing C++ engine and its per-model backface flag; no new dependency, art, setting or server behavior.
- **Preferred:** set the existing flag on the generic figure's model at its single creation point, scoped to the generic record.
- **Alternatives considered:** re-authoring a real double-sided/three-dimensional mesh (rejected: new art and tooling, out of scope) and changing the renderer's global default (rejected: it would affect every model and break "others unchanged").

## 12. Security and Privacy

- No new input, network or data path. The change only affects which faces of an existing local model are drawn.
- No new data is sent to the server; the location check is unchanged.

## 13. Performance and Scalability

- Disabling backface culling on one small flat figure draws its back triangles as well. The figure is small (a single plane) and shared across all locations that use it, so the added cost is negligible.
- No other model's draw cost changes, because the flag is per-model and set only on the generic figure.

## 14. Reliability and Failure Handling

| Failure | Behavior |
|---|---|
| Generic art missing or unreadable | Location keeps vanilla contents (FR-007); the generic figure is never created, so no flag is set. |
| The generic figure's model already created or cached | Re-applying the flag is a no-op; one shared figure stays consistent (FR-008). |
| Any other model in the level | Unchanged: it keeps its default backface culling (FR-002). |

## 15. Observability

- No new logs are required. The existing "replaced X with the generic item" lines still describe the swap; this fix does not change them.

## 16. Configuration and Environment

- No user-facing settings. No new configuration or environment entries.

## 17. Implementation Considerations

- **Existing tests are the API contract (`AGENTS.md`).** The generic-item fixtures (`tests/game/scenes/ArchipelagoGenericFixturesTests.cpp`) and the engine-level flag test (`tests/engine/world/TreeModelTests.cpp`) must pass unchanged. The change is additive (a setter call scoped to one figure) and must not alter any existing assertion. If an existing test must change, the developer must reply "I UNDERSTAND — this is a breaking change." first, and the PR must flag it.
- **Scope to the generic record.** Guard the change to the generic figure (identified by `kGenericItemRecord`) so no other placed item becomes double-sided. Verify a non-generic pickup in the same level still culls back faces.
- **Idempotent under the figure cache.** The model is created once per (tree, archive, device) and shared. Set the flag at creation; do not rely on it being set per location, and confirm re-applying is harmless.
- **Verification step (both paths).** Confirm the double-sided result in-game for a floor pickup and for chest contents, from front, back and side angles. Add a test asserting the generic figure's model is drawn with backface culling disabled while a non-generic figure's stays enabled.
- **Ordering.** One change at the figure-creation point; no loader, packaging or server work.

## 18. Acceptance Criteria

| ID | Criterion |
|---|---|
| AC-001 | A location showing the generic Archipelago model displays it with its texture visible on all faces. |
| AC-002 | The model looks correct and complete when viewed from the front, the back and the sides, with no untextured or blank faces, including while it spins. |
| AC-003 | The double-sided result holds at each location type that shows the generic model: chest, barrel, runestone spot, legend item spot and gargoyle key spot (chest contents included). |
| AC-004 | Locations and items with an in-game equivalent look and behave exactly as before. |
| AC-005 | Collecting/opening a location that shows the model still sends its check exactly once and grants nothing locally. |
| AC-006 | Other native/game models are unaffected: a non-generic pickup and other figures in the same level still cull their back faces. |
| AC-007 | If the generic art is missing or unreadable, the location keeps its vanilla contents and the game runs normally. |
| AC-008 | All existing tests pass without modification. |

## 19. Requirements Traceability

| Requirement | Origin |
|---|---|
| FR-001, FR-004, G1 | Intent goal and in-scope ("texture on all faces", "all location types") |
| FR-002, FR-006, G2 | Intent out-of-scope ("other models", "shape/scale/spin/placement") and constraint "no behavior change" |
| FR-003, FR-008 | Agent finding: single bind in `PlacedItems::makeFigure`; figure cached and shared |
| FR-005, FR-009 | Intent constraint "no behavior change"; existing "grants nothing" pickup |
| FR-007 | Intent constraint (keep vanilla fallback); existing fixtures test for missing art |
| FR-010, G4 | Intent constraint "existing tests are the contract" |
| Section 17 existing-tests rule | `AGENTS.md` |

## 20. Decisions and Assumptions

### Confirmed decisions
- The generic figure is made double-sided by the model's existing both-faces flag, not by new art or a renderer change.
- The change is scoped to the generic figure (the `ARCHIPELAGO` record) and applied at its single creation point, so both the floor-pickup and chest-contents paths inherit it.
- All other models keep default backface culling.

### Recommendations
- Guard the setter to the generic record and add a test contrasting the generic figure (culling disabled) against a non-generic figure (culling enabled).

### Assumptions (what changes if wrong)
- The generic model is a single flat plane. If it is actually a closed three-dimensional mesh, "all faces" is already satisfied and the change is a no-op; the acceptance criteria still hold.

## 21. Open Questions

No known open questions that change scope, behavior or architecture. The only thing the plan should confirm is the exact bind site and the guard predicate (both identified above).