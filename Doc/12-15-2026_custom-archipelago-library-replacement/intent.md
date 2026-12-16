# Intent: Replace APCpp with a Custom Archipelago Library

Tracking ticket: GAUNTLETDA-12 (Plane)

## 1. Goal
Replace the third-party APCpp library with an in-house Archipelago library, so the project owns the code that talks to the Archipelago server. Information the server sends must be stored where the game can read it, instead of being held privately inside a library the project cannot change. This gives the team full control over future Archipelago changes.

## 2. User Tasks & Experience
The primary user is the developer working on the Archipelago integration.

- **Trigger:** The developer needs data the Archipelago server has sent (or needs to change how the connection behaves) and today cannot reach it, because APCpp keeps it internal.
- **Feedback:** All server-provided information the game uses is stored in project-owned code and is available to `ArchipelagoClient` and the rest of the game.
- **Action:** The developer reads, uses, or changes that data and the connection behavior directly in project code, without modifying an external dependency.
- **Completion:** The game connects to and plays against an Archipelago server with no APCpp dependency, and behaves the same as before for players.

## 3. Scope Boundaries
### In-Scope
- A custom Archipelago library that covers only the server functionality the game uses today.
- Storing information received from the server in project-owned code so the client can access it readily.
- Moving generic and connection logic out of `ArchipelagoClient` into a separate helper that `ArchipelagoClient` integrates with. Game-specific logic stays in `ArchipelagoClient`.
- Keeping all new files in the `engine/archipelago` folder.
- Fully removing APCpp: the `external/APCpp` submodule and every build and code reference to it.
- Updating Plane ticket GAUNTLETDA-12 after the changes are made, with a short paragraph (a few sentences) describing the changes and up to 5 bullet points.

### Out-of-Scope
- Archipelago protocol features the game does not use today. These will be added later.
- Changes to player-visible Archipelago gameplay behavior.
- Any other change to the game.

## 4. Constraints
- **Location:** The new library and helper files live in the `engine/archipelago` folder.
- **Separation:** Generic and connection logic is kept separate from `ArchipelagoClient`, which integrates with it.
- **Compatibility:** Existing observable behavior of `ArchipelagoClient`, and its existing tests, remain valid. Any change to an existing test needs explicit developer approval; the developer approved replacing the APCpp `AP_NetworkItem` type in those tests.
- **Dependency removal:** No part of the project may reference or depend on APCpp once the work is complete.

## 5. Verification & Acceptance Criteria
- [ ] The project builds and runs with the `external/APCpp` submodule and all references to it removed.
- [ ] The game connects to an Archipelago server, authenticates, receives items, and sends location checks as it did before.
- [ ] Information sent by the server that the game uses is stored in project-owned code and is accessible to `ArchipelagoClient`.
- [ ] Generic and connection logic lives in a helper separate from `ArchipelagoClient`, with all files in `engine/archipelago`.
- [ ] Existing `ArchipelagoClient` tests pass. The only changes to them are the developer-approved substitution of the old `AP_NetworkItem` type and comment updates.
- [ ] Plane ticket GAUNTLETDA-12 is updated with a short change paragraph and up to 5 bullet points.
