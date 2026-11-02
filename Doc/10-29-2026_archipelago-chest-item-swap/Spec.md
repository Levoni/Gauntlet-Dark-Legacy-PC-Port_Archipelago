# Spec: Archipelago Randomizer Replaces Chest Contents on Level Load

> **Update 2026-10-31:** Test, Secret and Tower levels no longer have Archipelago locations. Two location kinds were added: beat level (type 5) and crystal type complete (type 6), plus 69 progression items (IDs 1084 to 1152). See `Doc/10-31-2026_archipelago-progression-items-locations/Spec.md`. The exported item and location lists are now in `assets/archipelago/` and the generators in `tools/archipelago/`.

## 1. Overview

When a player starts Gauntlet Dark Legacy in Archipelago mode, the item inside each chest should be the item the Archipelago randomizer assigned to that chest's location, rather than the game's original (vanilla) contents. This lets the game act as a participant in an Archipelago multiworld, where each supported chest is a "location" whose reward is decided by the randomizer and may be an item that belongs to another world or another level.

This feature covers only the replacement of chest contents on level load. Reporting that a chest was opened back to the Archipelago server (a "location check") is a separate, later feature and is explicitly out of scope here.

The work is intended to keep all Archipelago decision logic inside the `ArchipelagoClient`. The engine and game code should interact with it through a small number of simple calls: ask whether Archipelago mode is active, and ask the client to apply its chest overrides to a freshly loaded level.

## 2. Goals

- When Archipelago mode is active, each chest that maps to a known Archipelago location presents and grants the Archipelago-assigned item for that location, as a full data and visual swap.
- Chests that do not map to an Archipelago location keep their original authored contents and appearance.
- The Archipelago client persists across menu and scene changes for the whole play session, and exposes a public indicator that Archipelago was chosen as the game mode at startup.
- The client owns the logic that decides what each chest should contain; the game and engine only make simple calls to obtain and apply that result.
- When the game is not in Archipelago mode, chest behavior is byte-for-byte unchanged from current behavior.

## 3. Non-Goals

- Sending location checks to the Archipelago server when a chest is opened.
- Receiving items sent to this player by other worlds, granting them, death-link, hints, or any other Archipelago interaction beyond replacing chest contents on level load.
- Supporting Archipelago items that have no corresponding in-game item representation. All items the randomizer can place in a chest for this slot are assumed to exist as in-game items.
- Changing chest behavior, appearance, or contents when the game is not in Archipelago mode.
- Persisting Archipelago state to disk, or restoring Archipelago overrides across application restarts.
- Randomizing or replacing any non-chest item source (barrels, floor pickups, enemy drops, generators).

## 4. Users and Personas

- **Archipelago player:** A player who selects Archipelago at the start menu and plays through levels. They expect chests to contain the randomizer's assigned items, consistently between the X-Ray preview and the opened chest.
- **Non-Archipelago player:** A player who does not select Archipelago mode. They must see no change whatsoever.
- **Developer (maintainer):** Integrates the client with the level-load path. They expect the Archipelago logic to live in the client and to be invoked through a small, well-defined surface.

## 5. User Experience

### Journey A — Archipelago chest with assignment available

- **Starting condition:** Player selected Archipelago at the start menu; the client has connected and received the item assignments for its chest locations; a level loads.
- **System response:** For each chest whose local instance maps to a known Archipelago location that has an available assignment, the chest's contents and on-chest visual are replaced with the Archipelago-assigned item.
- **Result:** When the player previews the chest (for example with X-Ray) the assigned item is shown, and when the player opens the chest the assigned item is produced and can be collected.
- **Edge cases:** A mapped chest whose assigned item is not naturally present in this level still shows and grants the assigned item, using the item's own model/record loaded from the shared item assets.

### Journey B — Archipelago chest without assignment at load time

- **Starting condition:** Player is in Archipelago mode but, at the moment the level's chests are built, the client does not yet have an assignment for a given mapped chest (for example, scouting/authentication has not completed).
- **System response:** That chest keeps its original authored contents and appearance for this load. No replacement is applied retroactively for that load.
- **Result:** The chest behaves exactly as a vanilla chest.

### Journey C — Unmapped chest in Archipelago mode

- **Starting condition:** Player is in Archipelago mode; a chest's local instance does not correspond to any known Archipelago location.
- **System response:** No override is applied.
- **Result:** The chest keeps its original authored contents and appearance.

### Journey D — Non-Archipelago play

- **Starting condition:** Player did not select Archipelago mode.
- **System response:** No Archipelago logic runs during level load.
- **Result:** Every chest behaves identically to current game behavior.

## 6. Functional Requirements

- **FR-001:** The Archipelago client shall persist for the duration of the play session and remain reachable from gameplay code after the start menu is left, rather than being tied to the lifetime of the title screen.
- **FR-002:** The client shall expose a public, read-only indicator reporting whether Archipelago was selected as the game mode at startup.
- **FR-003:** After connecting, the client shall request the Archipelago item assignments for the chest locations it knows about, and cache the assigned item per location.
- **FR-004:** The client shall maintain a mapping from each supported chest location to the local chest instance it corresponds to.
- **FR-005:** The client shall maintain a mapping from each Archipelago item it can place in a chest to the concrete in-game item identity required to both grant and visually represent that item.
- **FR-006:** The game shall, immediately after a level's chests are built and before play begins, give the client the opportunity to apply its chest overrides for that level, through a single call.
- **FR-007:** When Archipelago mode is active, for each chest whose local instance maps to a known Archipelago location that has a cached assignment, the client's apply step shall replace that chest's contents and on-chest visual with the assigned item (full data and visual swap).
- **FR-008:** When Archipelago mode is active and a mapped chest has no cached assignment at apply time, that chest shall retain its original authored contents and appearance for that load.
- **FR-009:** When Archipelago mode is active and a chest's local instance does not map to any known Archipelago location, that chest shall retain its original authored contents and appearance.
- **FR-010:** When Archipelago mode is not active, the apply step shall make no changes to any chest.
- **FR-011:** The item mapping shall include an entry for every item that can appear in a chest, with sub-items represented as separate entries, extended as needed so that each Archipelago chest item resolves to a usable in-game item identity.
- **FR-012:** A replaced chest shall present a preview (for example under X-Ray) consistent with the item it will grant when opened.
- **FR-013:** The replacement decision logic shall reside in the client; the engine and game code shall limit their involvement to invoking the client and applying the client-provided result.

## 7. Product Behavior

- **Mode gate:** All replacement behavior is conditional on the startup Archipelago-mode indicator (FR-002). If the indicator is false, the apply step is a no-op.
- **Replacement timing:** Replacement is applied once per level load, after chests are built (so each chest's local instance identity exists) and before the player can interact with them (while every chest is still closed). Replacement is not applied to an already-opened chest.
- **Idempotency:** Applying overrides to a freshly built set of chests yields the same result regardless of how many times a level has been loaded before, because each load rebuilds the chest roster from the level layout and then applies current assignments.
- **Assignment availability:** Assignments are produced asynchronously after connection. The apply step uses whatever assignments are cached at that moment. Missing assignments result in vanilla contents for the affected chests for that load (FR-008); the feature does not block level load waiting for assignments and does not retroactively alter chests already placed during that load.
- **Resolution of the assigned item to an in-game record:** For a chest being replaced, the client resolves the assigned Archipelago item to an in-game item identity (the record used to grant the item and the model/record name used to show it). Because the assigned item may not naturally occur in the current level, resolution does not depend on the item already being authored in this level.
- **Ordering:** When multiple chests are mapped in a level, the order in which overrides are applied across chests does not affect the final per-chest result.
- **No reversibility requirement:** Once replaced for a load, a chest is not expected to revert to vanilla within that same load.

## 8. Data Model

Conceptual entities owned by the client:

- **Chest location mapping:** For each supported chest location — a stable location name, the Archipelago location identifier, and the local chest instance identifier it corresponds to. The local chest instance identifier is the per-level instance index that identifies a specific chest.
- **Item mapping:** For each Archipelago item that can appear in a chest — the item's Archipelago identity and the concrete in-game item identity needed to grant it and to display its model. Sub-items are distinct entries. This mapping is extended as needed so every chest-placeable Archipelago item resolves to a usable in-game item identity, including a record/model name usable to load the item's visual.
- **Location assignment cache:** For each known chest location, the Archipelago item currently assigned to it, populated from the server's scouted location information after connection. A location may have no cached assignment until the server data arrives.

Lifecycle and ownership:

- All three live inside the client. The chest location mapping and item mapping are fixed, authored data. The location assignment cache is populated at runtime after connection and lives in memory for the session only. None of this is persisted to disk.
- Sensitivity: none. No personal or sensitive data is involved.

## 9. Integrations and Dependencies

- **Archipelago server (via the APCpp library):**
  - **Purpose:** Provide the item assigned to each chest location in the multiworld.
  - **Information exchanged:** The client requests scouted information for its known chest locations and receives, per location, the assigned item's identity and name.
  - **Direction:** Client requests after connecting; server responds asynchronously through a callback.
  - **Constraints:** Responses arrive asynchronously and may not be present by the time a level loads.
  - **Failure behavior:** If assignments are unavailable (not connected, not yet scouted, or missing for a location), affected chests fall back to vanilla contents for that load. Connection or scouting failures must not crash or block level load.
  - **Authentication:** Governed by the existing client connection flow; this feature does not change authentication.
- **Level layout and item assets:**
  - **Purpose:** Provide the chest roster for a level and the item records/models used to show and grant items.
  - **Constraints:** The visual swap requires the assigned item's model to be loadable from the item asset scope available during level load.
  - **Failure behavior:** If the assigned item's visual cannot be resolved for a chest, that chest falls back to vanilla contents rather than showing an incorrect or missing model.

## 10. Technical Architecture

- **Client lifetime and reachability:** The `ArchipelagoClient` must outlive the title screen and be reachable from the level-load path for the whole session. The recommended approach is to formalize the client's existing file-static self-pointer into a globally reachable accessor for the active client, consistent with the pattern the client's own callbacks already rely on, rather than introducing a new, unrelated singleton idiom. Ownership of the single long-lived instance should move to an application- or session-level owner instead of the title screen.
- **Startup-mode indicator:** A public, read-only flag on the client indicating Archipelago was selected at startup. Set when the player chooses Archipelago at the start menu. Consulted by the apply step and by any gameplay code that must know the mode.
- **Assignment acquisition:** On successful connection, the client requests scouts for its known chest locations and stores the returned per-location assignment in its cache via the existing location-info callback. The callback, which currently only logs, is extended to record assignments.
- **Apply surface (single-call integration):** The game exposes one call, made right after the level's chests are built and before play, that hands the client what it needs to apply overrides for that level (the chest roster and the level's item data/asset scope). The client iterates its chest location mapping, and for each location that maps to a chest instance present in this level and has a cached assignment, it resolves the assigned item to an in-game record and replaces that chest's contents and visual. The engine/game side is limited to this invocation plus applying the client-provided change through the existing chest content-change capability.
- **Content + visual swap mechanism:** The swap reuses the existing runtime chest content-change capability, which sets a chest's contents record and re-places its on-chest figure from a named model in the asset scope. The feature adds the ability to target a chest by its local instance identifier (the mapping key), since the existing capability targets chests by their position in the per-level roster.
- **Preview consistency:** Because the preview (X-Ray) derives from the chest's contents record, replacing the contents record keeps the preview consistent with what the opened chest grants.

## 11. Technology Recommendations

- **Required:** Continue using the existing APCpp library and the existing `ArchipelagoClient` wrapper for all server interaction. No new networking technology is introduced.
- **Preferred:** Reuse the existing chest content-change capability for the data+visual swap. Reuse the client's existing static-pointer pattern (formalized into an accessor) for global reachability, consistent with the codebase's current conventions. The codebase has no classic `instance()` singleton idiom; a new one should not be introduced.
- **Recommended alternatives:** None required. If, during planning, moving client ownership to an application/session scope proves simpler than a global accessor, that is an acceptable equivalent as long as the client remains reachable from the level-load path and the decision logic stays in the client.

## 12. Security and Privacy

- No authentication or authorization changes.
- No sensitive or personal data is processed or stored.
- Item and location names received from the server are untrusted input used only to look up in-game items; unrecognized names must be handled gracefully (treated as "no usable assignment" for that chest) rather than trusted blindly.

## 13. Performance and Scalability

- The apply step runs once per level load over a small number of chests (on the order of tens) and performs simple lookups and at most one figure re-placement per replaced chest. The expected cost is negligible relative to overall level loading.
- The location assignment cache is small (bounded by the number of supported chest locations) and lives in memory only.
- No new per-frame work is introduced by this feature beyond the existing client polling.

## 14. Reliability and Failure Handling

- If the client is not connected, has not received assignments, or lacks an assignment for a specific chest at apply time, the affected chests use vanilla contents. Level load always completes.
- If an assigned item cannot be resolved to a usable in-game record or its model cannot be loaded, the affected chest falls back to vanilla contents rather than displaying or granting an incorrect item.
- Archipelago connection or scouting errors must not crash the game or interrupt level loading.
- Non-Archipelago play is unaffected under all conditions.

## 15. Observability

- Log (at an appropriate, non-spammy level) when Archipelago chest overrides are applied for a level, including how many mapped chests were overridden and how many fell back to vanilla.
- Log when a mapped chest falls back to vanilla because its assignment was missing or its assigned item could not be resolved, to aid diagnosis.
- Existing Archipelago connection and location-info logging is retained; the location-info handler additionally records assignments rather than only logging them.

## 16. Configuration and Environment

- No new configuration files. The chest location mapping and item mapping are authored data within the client, consistent with the existing in-code mapping tables.
- Server connection details continue to come from the existing connection flow; this feature introduces no new settings.

## 17. Implementation Considerations

- The local chest instance identifier used as the mapping key must correspond to the per-level chest instance index that the chest roster exposes. Planning should confirm this join explicitly, since it is currently only implied by the data, and verify it against at least one real level.
- The existing chest content-change capability targets a chest by its roster position; the feature needs to target a chest by its local instance identifier, which requires a thin lookup from instance identifier to roster position (or an equivalent new entry point).
- The item mapping currently stores a game type/subtype but not a record/model name sufficient for a reliable visual swap of an item that does not occur in the current level. Planning should extend the item mapping so each chest-placeable item resolves to a model/record identity usable to load its figure, and define how the granted item is produced from that identity.
- The scout request for the client's known chest locations is not currently issued; it must be added to the post-connection flow. The location-info callback must be extended from logging to caching assignments.
- Client ownership must move off the title screen to a longer-lived owner, and a reachable accessor must be provided, without regressing the existing title-screen connection and debug-polling behavior.
- This feature must leave the non-Archipelago code path untouched; the mode gate should short-circuit before any chest is inspected.

## 18. Acceptance Criteria

- **AC-001:** Selecting Archipelago at the start menu produces a client that remains available after leaving the start menu and entering a gameplay scene.
- **AC-002:** The client exposes a public indicator that reports whether Archipelago was selected as the game mode at startup, and it reads true only when Archipelago was chosen.
- **AC-003:** In Archipelago mode, after a level loads with assignments available, every chest whose instance maps to a known Archipelago location shows (in preview) and grants (on open) the Archipelago-assigned item for that location.
- **AC-004:** A replaced chest's preview and its opened contents are the same item (preview matches grant).
- **AC-005:** A mapped chest whose assigned item does not naturally occur in the current level still shows and grants the assigned item using that item's own model.
- **AC-006:** In Archipelago mode, a mapped chest with no cached assignment at load time keeps its vanilla contents and appearance for that load.
- **AC-007:** In Archipelago mode, a chest whose instance maps to no known Archipelago location keeps its vanilla contents and appearance.
- **AC-008:** When Archipelago mode is not active, chest contents, previews, and appearance are identical to current behavior for every chest.
- **AC-009:** The item mapping contains an entry for every item that can appear in a chest, with sub-items as separate entries, and each entry resolves to a usable in-game item identity.
- **AC-010:** The engine/game integration consists of a mode check plus a single apply call per level load, with the replacement decision logic residing in the client.
- **AC-011:** Connection, scouting, or item-resolution failures cause affected chests to fall back to vanilla contents and never crash or block level loading.

## 19. Requirements Traceability

| Requirement | Origin |
|-------------|--------|
| FR-001, FR-002 | Intent: client must persist across scenes and expose a startup-mode flag (user decision: singleton/static, public flag) |
| FR-003, FR-004, FR-005, FR-011 | Intent: full data+visual swap; user decision: client scouts its own locations (approach a); item may be from another level, extend mapping as needed |
| FR-006, FR-013 | Intent/coder requirement: engine makes single-line calls, client holds the logic |
| FR-007, FR-012 | Intent: replace mapped chest contents and visuals on level load; preview must match |
| FR-008 | User decision: if data is unavailable when chests load, use vanilla contents |
| FR-009, FR-010 | Intent: unmapped chests and non-Archipelago play keep vanilla behavior |
| AC-005 | User decision: assigned item may be an item not present in the current level |

## 20. Decisions and Assumptions

### Confirmed Decisions
- The client persists as a session-long, globally reachable instance (singleton/static style) rather than being owned by the title screen.
- The client exposes a public flag indicating Archipelago was selected at startup.
- Chests are overridden only when their local instance maps to a known Archipelago location; unmapped chests keep vanilla contents.
- The swap is a full data and visual swap.
- The item mapping is expanded to cover every chest-placeable item, with sub-items as separate entries.
- The client requests scouts for its own chest locations and caches the per-location assignment (approach a).
- An assigned chest item may be an item that does not occur in the current level; the mapping is extended as needed to resolve such items.
- If assignment data is unavailable when a level's chests are built, those chests use vanilla contents for that load.
- Sending location checks on chest open is out of scope for this feature.

### Decisions made during implementation (supersede the recommendations above)
- **Session client:** `ArchipelagoClient::session()` is a process-wide instance that is never destroyed. It is shut down explicitly on app exit, including the error-exit path. `current()` is the global accessor.
- **Item mapping:** keys are human-readable item names. Every entry was verified against the chest contents in `assets/unpacked/LEVELS/*/world.json`. There are 72 entries: 58 chest items, Key Ring, Death and 13 runestones. IDs are sequential from 1000, append-only.
- **Item table:** a baked Archipelago item table is generated from LEVELT2 by `tools/archipelago/gen_archipelago_items.py`. It is appended to the level's item table at load when Archipelago mode is on, so existing record indices never change. When a name appears more than once, the first record wins.
- **Chest type:** follows contents. A Time Bomb makes it a trapped chest (CHESTEXP). Anything else makes it a normal chest (CHEST). Gold, silver and trapped chests are converted to match.
- **Locations:** each location names its level. The current 10 locations are LEVELG1, the only level where all 10 instance ids are chests. This is an assumption to confirm.
- **Matching:** items are matched by exact record name, never by type/subtype. Only items owned by this player's slot are applied, and slot 0 or an unknown slot counts as not ours.
- **Scouting:** sent once the connection is Authenticated, polled every frame from the app loop. If assignments haven't arrived before a level loads, that load uses vanilla contents.
- **Art:** 57 items use POWERUPS art. Death is released as the Death enemy. Time Bomb lives in trapped chests. Rune art is loaded on demand from the realm archive that holds it, and only for runes assigned to the current level. If an item's art is unavailable, its chest stays vanilla.
- **Reloading:** worlds are reloaded whenever Archipelago mode is active, or when a world was built under a different mode. Local and Netplay clear the mode flag.
- **Contents:** a Scroll opens at page 1. Death is the standard tier.

### Assumptions
- The `localGameInstanceId` in the chest location mapping is intended to equal the per-level chest instance index exposed by the chest roster. If this is wrong, the location-to-chest join will not match and planning must redefine the key.
- The model/asset for any assigned chest item is loadable from the item asset scope available during level load (items are shared across levels via the shared item assets). If an item's model is not available in that scope, the affected chest falls back to vanilla for that load.
- The number of supported chest locations and chests per level is small enough that applying overrides at load time has negligible performance impact.

## 21. Open Questions

There are no known open questions that would change product scope, behavior, data, security, or architecture. The items listed under Recommendations and Assumptions are implementation details to be settled during planning and do not change the intended product behavior.
