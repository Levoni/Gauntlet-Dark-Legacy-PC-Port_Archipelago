# Spec: Generic Archipelago Item Model

Source intent: `intent.md` in this folder. Scope: one bounded feature, so a single spec.

## 1. Overview

In Archipelago mode, locations that can hold swapped contents (chests, barrels, runestone spots, legend item spots, gargoyle key spots) show the original game's item when the item has an in-game equivalent. Today an item with no equivalent has no art:

- Another player's item leaves the location with its vanilla contents.
- The player's own level unlocks, realm unlocks and mirror shards stand in as Apples. Picking one up heals the character, and the unlock itself arrives separately from the server.

This feature adds one Archipelago-branded model, supplied as an OBJ mesh with a PNG texture, that represents every such item. Collecting it only reports the location check. Nothing is granted locally.

Delivering this needs three things:
1. The general model loader can read OBJ models.
2. Archipelago-specific code loads the model and wires it into the item and art tables.
3. A pickup kind that is taken but grants nothing.

## 2. Goals

- G1. Every swap-capable location holding an item with no in-game equivalent displays the Archipelago model.
- G2. Collecting such a location reports its check to the server and grants nothing locally.
- G3. The general model loader accepts OBJ models, and native model loading is unchanged.
- G4. The Archipelago code owns loading the model and registering it in the item and art tables.
- G5. The model ships with the game.
- G6. Existing behavior for items with an in-game equivalent is unchanged.

## 3. Non-Goals

- Different looks per classification (progression, useful, filler, trap). A later effort will add them.
- Event-triggered checks with no physical spot (beat-level, crystal-type, mirror-shard checks).
- New announcements or messages beyond what the game shows today.
- Changing how items that have an in-game equivalent look, behave or are granted.
- Per-game or per-item art for other games' items.
- Changing the Archipelago item ids, the received-items ledger, or how unlocks are delivered by the server.

## 4. Users and Personas

| User | Relationship |
|---|---|
| Player in an Archipelago seed | Sees the model at checks and collects it to send the check. |
| Co-op party members | See the same model. A pickup follows the same sharing rules as other pickups. |
| Maintainer | Owns the model assets and later adds per-classification looks. |

## 5. User Experience

### J1. Foreign item in a swap-capable location
- **Start:** A level loads in Archipelago mode. A location's assigned item belongs to another player.
- **Action:** The player approaches, opens (chest), breaks (barrel) or walks into (floor spots) the location.
- **Response:** The location shows the Archipelago model, spinning like other pickups, instead of its vanilla contents. Collecting it plays a short pickup sound and the model disappears.
- **Result:** The check is sent. Nothing changes in the character's inventory, health, runes, keys or HUD.

### J2. Own level unlock, realm unlock or mirror shard
- **Start:** The location's assigned item is one of the player's own 69 progression items.
- **Response:** Same model and same collection feedback as J1. It no longer looks like an Apple and no longer heals.
- **Result:** The check is sent. The unlock or shard is granted when the server delivers it, as for any item received from another source.

### J3. Item with an in-game equivalent
- Looks and behaves exactly as before.

### J4. Art unavailable
- If the model or texture cannot be loaded, affected locations keep their vanilla contents and a warning is logged.
- The game continues normally.

### J5. Assignment arrives late
- A location whose assignment is not known when the level loads stays vanilla for that visit, as today. Revisiting the level after the assignment is known shows the model.

### Edge cases
- Co-op: any living participant who collects the model sends the check once. No participant receives anything locally.
- Gargoyle key spots: the model replaces the key piece. Gargoyle piece counts and statue progress are unaffected.
- Legend item and runestone spots: the model replaces the item. Rune and legend progress are unaffected.
- A location already checked in an earlier session follows the existing rules for already-taken pickups. This feature adds no new behavior there.

## 6. Functional Requirements

| ID | Requirement |
|---|---|
| FR-001 | An item with no in-game equivalent is: an item whose owner is another player, or one of the player's own level unlocks, realm unlocks or mirror shards. |
| FR-002 | For each such item at a chest, barrel, runestone, legend or gargoyle key location that is otherwise eligible for swapping, the location shows the Archipelago model. |
| FR-003 | Eligibility for swapping is unchanged: the type's randomization setting must be on, the location must be in the seed's valid locations, the mode must be Archipelago, and the player's slot must be known. |
| FR-004 | Items with an in-game equivalent keep their existing art, pickup behavior and checks. |
| FR-005 | Collecting the model plays one short existing pickup sound and removes the model. No HUD card, help message, narration or character voice plays beyond the container's own feedback. |
| FR-006 | Collecting the model reports the location check. The report marks the item as not granted locally, so the server's echo is applied normally. |
| FR-007 | Collecting the model grants nothing locally: no health, gold, keys, potions, powerups, runes, legend items, gargoyle pieces or scroll pages. |
| FR-008 | Own level unlocks, realm unlocks and mirror shards continue to be granted from the server's delivery. Collecting the model must not grant, double-grant or revoke them. |
| FR-009 | An own-slot item whose name matches neither the item tables nor the progression items keeps its vanilla contents, as today. |
| FR-010 | If the model, texture or animation cannot be loaded, every location that would show it keeps its vanilla contents and one warning is logged per level load. |
| FR-011 | The general model loader loads OBJ models in addition to native models. When a directory has no native model archive but has an `objects.json` manifest, the manifest's object entries are loaded from the OBJ files they name. |
| FR-012 | The OBJ path produces the same mesh data the renderer already consumes: positions, normals, texture coordinates, per-part texture index and triangle indices. A model may use several textures, one part each, chosen by `usemtl tex<N>`. Missing normals are generated. |
| FR-013 | Loading an OBJ model validates its content and rejects malformed input without crashing. |
| FR-014 | Native model loading, and every existing user of it, behaves exactly as before. |
| FR-015 | The Archipelago-specific code decides which model represents these items, loads the Archipelago art archive (model, texture, animation), and registers the record in the item table and art lookup. General game code does not hard-code the model. |
| FR-016 | The art ships with release builds and is found at run time without the retail asset directory. |
| FR-017 | The model is a single shared look. Selecting by classification is not implemented. |

## 7. Product Behavior

### Eligibility and display
- **Eligibility:** The decision to display the model is made per location, using the same gates as other swaps (FR-003).
- **Late assignment:** An assignment that arrives after the level loaded does not retroactively change that level (J5).
- **Time Bomb and Death:** These still follow their existing handling and are not affected.

### Collection
- The pickup is consumed, a short sound plays, and the check is reported (FR-005 to FR-007).
- It counts as taken for all purposes the game already has for taken pickups. A location cannot be collected twice.
- The pickup is accepted regardless of the character's state: full health, full keys, full potions and held runes do not block it, because it grants nothing.

### Check reporting
- The check is reported under the same rules and toggles as today.
- Reporting uses "not granted locally" (FR-006). For another player's item nothing comes back to the player. For own progression items the delivery already bypasses the echo count.

### Chests and barrels
- A chest opens as normal and the model comes out of it. A barrel breaks as normal and releases the model.
- The chest container type is the ordinary one. Only explosive-chest handling for the Time Bomb is special and is not used here.

### Animation
- The model spins in place at the height of other floor pickups, looping.

## 8. Data Model

| Entity | Description | Ownership / lifecycle |
|---|---|---|
| Generic Archipelago art archive | One model (`ARCHIPELAGO`), one texture (`ARCHIPELAGO_ICON`), one animation tree (`ARCHIPELAGO`), each described by a manifest. | Authored in `assets/archipelago/Items`. Read only. Loaded per level that needs it and released with the level. |
| Generic item record | A pickup record in the Archipelago item table: item type, a new "no effect" pickup subtype, collision radius and height like other pickups. Named after the animation tree. | Generated into the item table by the existing generation tool. |
| Art lookup entry | Maps the record name to the Archipelago art archive and its root. | Owned by Archipelago code. |
| Pickup kind "no effect" | A new pickup subtype that is taken, consumed and grants nothing. | Game-wide enumeration. |
| Item resolution result | For a location: a known item mapping, the generic record, or vanilla. | Computed per level load. Not persisted. |

No persisted save data, ledger or server data changes.

## 9. Integrations and Dependencies

| Dependency | Purpose | Failure behavior |
|---|---|---|
| Archipelago client (assignments, own slot, valid locations, randomization settings) | Determines each location's item and owner. | Unknown slot or missing assignment keeps vanilla (existing). |
| Archipelago server | Receives the check. Delivers the player's own unlocks. | Unchanged. |
| General model/texture/animation loaders | Load the archive. | Failure keeps vanilla (FR-010). |
| Packaging and release | Ships the art. | A missing art directory is the FR-010 case. |
| Pickup system | Consumes the pickup, plays the sound, reports the check. | A pickup that cannot report still disappears and logs. |
| Netplay asset digest (if it covers item art) | Keeps peers' assets identical. | See Section 17. |

## 10. Technical Architecture

Components and boundaries:

1. **Model loader (general, engine level).**
   - Adds an OBJ path to the existing model set. When there is no native archive, it reads the `objects.json` manifest in the directory and loads each named OBJ file into a mesh.
   - A model may use several textures: `usemtl tex<N>` in the OBJ picks texture N of the folder's texture manifest, giving one mesh part per texture. Faces that name no `tex` material use the manifest's first sub-object texture (0 if none). Lightmap materials are rejected.
   - The loader knows nothing about Archipelago.

2. **Archipelago art (Archipelago-specific, game level).**
   - Owns the art root (`assets/archipelago/Items` as shipped), the generic record name and its archive.
   - The existing art lookup, which today maps record names to retail archives, is extended so a record can name an archive under the Archipelago art root as well as under the retail asset root.
   - The generic record is registered in the item table through the generation tool, not by hand-editing the generated table.

3. **Item resolution (Archipelago-specific).**
   - A location's item resolves to its normal mapping when it has an in-game equivalent, to the generic record when it has none (FR-001), and to vanilla otherwise.
   - Existing resolver behavior, and the existing tests that assert it (another player's item, unknown name, progression items), stay as they are. The generic record is selected by a new additive path that the level-side swap code opts into. Progression mappings keep their current records and ids.

4. **Level swap code.** The five swap paths (chest, barrel, runestone, legend, gargoyle key) use the resolution above and keep their existing checks of the vanilla instance's type, art availability and fallback.

5. **Pickup system.**
   - A new pickup kind "no effect" is taken by `takeItem` without changing the save and counts as taken.
   - Collecting it plays the short sound, reports the check as not granted locally, and shows no card or message.

6. **Packaging.** The release package includes `assets/archipelago/Items`, and the runtime resolves the Archipelago art root independently of the retail asset root.

Configuration and deployment: no new user settings. No new server interaction.

## 11. Technology Recommendations

- **Required:** The existing C++ engine, JSON manifests and PNG textures, matching the loaders already in the project. The art stays in `assets/archipelago/Items` (user decision).
- **Preferred:** Manifest-driven OBJ loading, mirroring the existing JSON fallbacks for textures and animations (user decision).
- **Alternatives considered:** A loader that takes a single OBJ file directly, and converting the OBJ to the native archive. Both were rejected: the first leaves manifests unused and the second needs a new tool.
- **Conflicts with project standards:** None known. See Section 17 for the existing-tests rule.

## 12. Security and Privacy

- Art and manifests are local, read-only files. The OBJ and JSON parsers must treat input as untrusted: bounded sizes, validated indices, and no crash on malformed input (FR-013).
- File paths named in manifests are resolved inside the manifest's directory. A path that escapes it is rejected.
- No new data is sent to the server beyond the existing location check.

## 13. Performance and Scalability

- One small mesh (about 92 vertices and 160 triangles) and one 512x512 texture, loaded at most once per level that needs them.
- Many locations can share the one model. No per-location load.
- No performance target is set. Added load time must not be noticeable. This is an assumption (Section 20).

## 14. Reliability and Failure Handling

| Failure | Behavior |
|---|---|
| Missing or malformed manifest, OBJ, texture or animation | Locations stay vanilla. One warning per level load. |
| Art root missing in a release | Same. |
| Slot unknown or assignment missing | Vanilla (existing). |
| Pickup collected while the server is disconnected | Handled by the existing check queue behavior. This feature adds no new path. |
| Loader error in one OBJ entry | The whole archive is treated as unavailable. No partially loaded art. |

## 15. Observability

- Log one warning when the art cannot be loaded, naming the archive and reason.
- Log at the existing info level when a location is replaced, matching the current "replaced X with Y" lines, with the generic record name.
- Log a warning when the OBJ loader rejects a model, with the file and reason.

## 16. Configuration and Environment

- No user-facing settings.
- The Archipelago art root is the shipped `assets/archipelago/Items` directory relative to the game's installation.
- Developer builds find it in the repository. Release builds find it in the package.

## 17. Implementation Considerations

- **Existing tests are the API contract (`AGENTS.md`).** Existing tests assert, for example, that another player's item and unknown names are not applied, and that progression items map to the Apple record. The design must be additive so those tests pass untouched. If an existing test must change, the developer must reply "I UNDERSTAND — this is a breaking change." first, and the PR must flag it.
- **New pickup kind.** `takeItem` currently treats unknown kinds as not carried, and the pickup system only reports a location when the item was taken. The new kind must count as taken, or the check would never be sent.
- **Item table generation.** The table is generated from the original game's data. The generator needs a way to add the generic record. Also, its output path is wrong (`src/game/world/` instead of `src/game/level/`) and must be fixed before regenerating.
- **Packaging.** The release scripts ship only tracked files under `data/` and the build does not reference `assets/archipelago`. Packaging and runtime lookup both need updating. This was not verified in detail.
- **Netplay.** A netplay asset digest exists. If it covers item art, the Archipelago art must be included so peers agree. This was not verified.
- **Rollback and checkpoints.** The model is a normal placed item, so existing checkpoint and rollback handling should apply. This was not verified.
- **Manifests.** The files `objects.json`, `textures.json` and `animations.json` in `assets/archipelago/Items` already exist. The texture manifest and animation manifest match the loaders that exist today. The object manifest has no consumer until the OBJ path is added.
- **Orientation, scale and material name.** The OBJ is a flat plane about 2 units wide facing +Z, with material `tex0`, which is texture 0 (`ARCHIPELAGO_ICON`) in `textures.json`.
- **Ordering.** Loader first, then art registration and item record, then the pickup kind, then the level swap paths, then packaging.

## 18. Acceptance Criteria

| ID | Criterion |
|---|---|
| AC-001 | With another player's item assigned, a chest, a barrel, a runestone spot, a legend item spot and a gargoyle key spot each display the Archipelago model. |
| AC-002 | The same five location types display the model for an own level unlock, realm unlock and mirror shard. |
| AC-003 | None of these locations show an Apple or their vanilla contents. |
| AC-004 | Locations holding items with an in-game equivalent look and behave exactly as before. |
| AC-005 | Collecting the model plays one short sound, removes it, and shows no HUD card or message. |
| AC-006 | Collecting the model sends the location check exactly once, marked not granted locally. |
| AC-007 | After collecting the model, health, gold, keys, potions, powerups, runes, legend items and gargoyle pieces are unchanged, including at full health and full inventory. |
| AC-008 | An own unlock or shard is granted when the server delivers it, exactly once, whether or not the player collected the model. |
| AC-009 | Collecting the model at a gargoyle key, legend or runestone spot does not change rune, legend or statue progress. |
| AC-010 | An own-slot item with an unrecognized name keeps its vanilla contents. |
| AC-011 | A location with randomization off, not in the valid locations, or with an unknown slot stays vanilla. |
| AC-012 | If the model, texture or animation file is missing or malformed, affected locations stay vanilla, a warning is logged, and the game runs normally. |
| AC-013 | The OBJ loader loads the supplied model with the right vertex, triangle and texture-part data, and rejects malformed OBJ input (bad indices, missing vertices, non-finite values) without crashing. |
| AC-014 | Existing native model loading tests pass unchanged. |
| AC-015 | In co-op, one collection sends one check and no participant receives anything locally. |
| AC-016 | A release package contains the Archipelago art and shows the model when run without the repository. |
| AC-017 | All existing tests pass without modification. |

## 19. Requirements Traceability

| Requirement | Origin |
|---|---|
| FR-001, FR-002, G1 | Intent Goal; user answers 1 and 2 |
| FR-005, FR-006, FR-007, FR-008 | Intent: collecting only sends the check; user answers 3 and Q2 |
| FR-011, FR-012, FR-014 | Intent constraint: OBJ support in the general loader; user choice of manifest fallback |
| FR-015 | Intent constraint: Archipelago-specific code owns loading and table use |
| FR-016 | Agent finding: release packaging ships only `data/`; user choice to keep art in `assets/archipelago/Items` |
| FR-017 | Intent non-goal: no per-classification looks |
| FR-009, FR-010 | Intent: fall back to vanilla; existing behavior for unknown names |
| Section 17 existing tests | `AGENTS.md` |

## 20. Decisions and Assumptions

### Confirmed decisions
- All swap-capable location types show the model.
- One shared look. Per-classification looks come later.
- Collecting sends the check only and grants nothing. The user accepts changes to how unlocks, realm unlocks and shards behave today.
- The art stays in `assets/archipelago/Items`.
- Collecting gives a short pickup sound and removes the model.
- OBJ loading is a fallback in the general model loader, driven by the `objects.json` manifest.
- Archipelago code owns loading the art and registering it.

### Recommendations
- Make the resolution additive so existing tests are untouched.
- Report the check as "not granted locally" so the server echo applies normally.

### Assumptions (what changes if wrong)
- The pickup sound is an existing common-bank sound. If none fits, a new sound is outside this scope and the sound would be omitted.
- The model's current size (about 2 units wide) reads acceptably next to other pickups. If not, the OBJ is rescaled, with no code change.
- The spin animation as authored is acceptable. A flat plane goes edge-on during the spin. If that looks wrong, only the animation manifest changes.
- Collision radius and height match other floor pickups. If not, the item record values change.
- Load time impact is negligible, so no performance target is needed.
- Rollback, checkpoint and netplay handling work without special cases (Section 17). If not, this adds work to the plan.

## 21. Open Questions

No known open questions that change scope, behavior or architecture. Items in Section 17 marked as not verified (packaging details, netplay digest, rollback) are for the implementation plan to check, with the stated consequence if they turn out otherwise.
