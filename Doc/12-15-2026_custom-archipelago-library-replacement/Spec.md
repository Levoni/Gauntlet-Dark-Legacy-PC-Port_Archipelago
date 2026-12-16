# Spec: Custom Archipelago Library (APCpp Replacement)

Source intent: `intent.md` (same folder). Tracking ticket: GAUNTLETDA-12 (Plane).

## 1. Overview

The game talks to an Archipelago multiworld server through APCpp, a third-party library included as the `external/APCpp` git submodule. APCpp keeps much of what the server sends in private internal state. `ArchipelagoClient` can only reach the small part APCpp chooses to expose, and APCpp's code cannot be changed from this project.

This work replaces APCpp with an in-house library that implements the Archipelago protocol for the functionality the game uses today. It stores everything the server sends in project-owned data structures that `ArchipelagoClient` and the game can read. It also records, for every item transfer, which player sent the item and which player received it. Generic protocol and connection logic moves out of `ArchipelagoClient` into this library. `ArchipelagoClient` keeps the game-specific logic and talks to the library through a small interface. APCpp and every reference to it are removed.

Players see no change in behavior. The beneficiary is the developer, who gets full control over, and visibility into, the Archipelago integration.

## 2. Goals

- G1. Own the Archipelago protocol and connection code in this repository.
- G2. Store all server-provided information the game uses (and the further information listed in FR-020 to FR-029) where the client and game can read it.
- G3. Let any item transfer be attributed to its sender and its receiver.
- G4. Separate generic protocol and connection logic from game-specific logic in `ArchipelagoClient`.
- G5. Remove APCpp and all of its transitive bundled dependencies (jsoncpp, bundled mbedTLS tarball, bundled zlib, bundled IXWebSocket copy) from the build.
- G6. Keep observable game behavior unchanged, and keep the existing `ArchipelagoClient` tests passing (only the approved `AP_NetworkItem` substitution, FR-039).

## 3. Non-Goals

- Archipelago features the game does not use today: DeathLink, chat and server messages for display, `Say`, data storage (Get/Set/SetNotify), Bounce, gifting, tag updates, hint creation. They will be added later.
- Gameplay, UI, save-file or randomizer (world) changes.
- Implementing a WebSocket or TLS stack from scratch.
- Persisting session data between runs. The library keeps session data in memory. The only data written to disk is the data package cache (FR-025), which APCpp already writes. The existing ledger and checked-location persistence in `ArchipelagoClient` is unchanged.
- Changes to the existing public behavior of `ArchipelagoClient`.

## 4. Users and Personas

| User | Relationship | Needs |
|-|-|-|
| Developer | Primary. Maintains the Archipelago integration. | Read and change server-provided data and connection behavior in project code; add protocol features later. |
| Player | Indirect. Uses Archipelago mode. | Connection, item receipt, and location checks keep working exactly as before. |

## 5. User Experience

### Journey 1: Player connects and plays (unchanged)
- **Start:** Player enters server URL, slot name, and optional password on the connection screen.
- **System response:** The client connects, authenticates, and receives slot data, items, and location info. The title screen stays held until the session is ready, as today.
- **Result:** Items arrive, location checks are sent, and the story completion is reported, as before.
- **Alternative paths:** Wrong password, unknown slot, or incompatible version produces a refused connection that the existing connection screen already handles.
- **Error and recovery:** Network loss moves the status to Disconnected. On reconnect, state is reset and rebuilt from the server's replay (see FR-016 to FR-018).

### Journey 2: Developer reads server data
- **Start:** The developer needs a piece of server data (for example, the list of players in the room).
- **Action:** The developer reads it from the library's session data through `ArchipelagoClient`.
- **Result:** The data is available without modifying a third-party dependency.

### Journey 3: Developer attributes an item
- **Start:** An item is received from, or sent to, another player.
- **Action:** The developer reads the item's transfer record.
- **Result:** The record names the sending player and the receiving player (slot, name, game).

## 6. Functional Requirements

### Library boundary and structure
- **FR-001.** The library lives in `src/engine/archipelago/`, in its own namespace, with no dependency on game code or on `ArchipelagoClient`.
- **FR-002.** The library contains no game-specific knowledge (item mappings, levels, locations, ledger, progression).
- **FR-003.** `ArchipelagoClient` uses the library through a small interface. The interface can be replaced by a fake in tests so tests need no network.
- **FR-004.** Generic and connection logic currently in `ArchipelagoClient` (connection lifecycle, status, packet handling, scout requests, slot-data dispatch) moves into the library. Game-specific logic stays in `ArchipelagoClient`.

### Connection
- **FR-005.** The library connects to a server given an address, game name, slot name, and optional password. An empty address means `archipelago.gg:38281`. An address without a port gets port 38281. An address without a scheme tries `wss://` first and falls back to `ws://` after three failed attempts, unless a `wss://` connection has already succeeded in this session (this is APCpp's behavior today). An address with an explicit `ws://` or `wss://` scheme uses exactly that scheme with no fallback.
- **FR-006.** The library performs the Archipelago handshake: receive `RoomInfo`, send `Connect` (client version 0.5.1, full-remote items handling, no tags, a fresh random UUID, as APCpp sends today), handle `Connected` or `ConnectionRefused`. After `Connected`, it loads each game's data package from the disk cache when the cached checksum matches the room's checksum, requests the rest from the server (`GetDataPackage`, at most 3 games per request), then sends `Sync`.
- **FR-007.** The library exposes the connection status with four states: Disconnected, Connected (socket open), Authenticated (the `Connected` packet was processed including slot data, all data packages are loaded so names resolve, and `Sync` was sent), ConnectionRefused. This matches when APCpp reports Authenticated, and `ArchipelagoClient` relies on it.
- **FR-008.** When the connection is refused, the library stores the server's refusal reasons and exposes them.
- **FR-009.** The library runs network I/O off the game thread. All stored data is safe to read from the game thread while the network thread writes.
- **FR-010.** `start()` begins connecting without blocking the game thread. `shutdown()` stops all network activity, joins any thread it started, and resets the library to its pre-initialization state. Both are safe to call repeatedly and when never initialized.
- **FR-011.** The library reconnects automatically after an unexpected disconnect, as APCpp does today.
- **FR-012.** The library sends a keep-alive or responds to pings as the transport and protocol require.

### Sending
- **FR-013.** The library sends location checks (single or set).
- **FR-014.** The library sends location scouts with the "do not create hints" setting.
- **FR-015.** The library sends the story-complete status update (goal reached).

### Callbacks and ordering
- **FR-016.** On each `Connected` packet, before slot data is delivered, the library calls the item-clear handler so the client can forget previously received state.
- **FR-017.** The library calls the item-received handler once per item the player owns, in the server's order, including the replay of all items after a reconnect. Each item is delivered at most once per connection, keyed by its position in the server's item list, so a repeated replay (for example the reply to `Sync`) does not deliver an item twice. A packet that starts beyond the next expected position makes the library send `Sync` and wait for the replay. The notify flag is false for items delivered by a packet that starts at position 0 and true for items from a later packet.
- **FR-018.** The library calls the location-checked handler for each location the server reports as already checked.
- **FR-019.** The library calls registered slot-data handlers for each registered key present in slot data, before the status becomes Authenticated. The handler receives the raw JSON text of the value. The library also stores the complete slot data (FR-024).

### Stored server data
All stored data is readable by `ArchipelagoClient` and the game, is reset when the session is reset, and is never exposed as a pointer into library internals that can dangle (callers receive copies or immutable snapshots).

- **FR-020.** Room info: server version, generator version, tags, password-required flag, permissions, hint cost, location-check points, data package checksums, seed name, server time, and the list of games.
- **FR-021.** Connected-packet data: team, own slot, players (slot, team, name, alias, game), checked locations, missing locations.
- **FR-022.** Received items with their index in the server's item list: item id, location id, sender slot, flags.
- **FR-023.** Scouted location info: location id, item id, receiving slot, flags.
- **FR-024.** The complete slot data as received.
- **FR-025.** The data package: item and location names per game, used to resolve ids to names. Data packages are cached on disk in `.datapkg-cache` under the current working directory, one file per game and checksum, in the same file layout APCpp uses, so existing cache files remain valid.
- **FR-026.** Item and location names are resolved from the data package for any game in the room. When a name is not available, the numeric id is available and the name is empty. A missing name never blocks processing.
- **FR-027.** The current connection status and, when refused, the refusal reasons.
- **FR-028.** The player's own slot ID: valid (as APCpp's `GetPlayerID`) only after the `Connected` packet. Before that it returns the same "not connected" value `ArchipelagoClient` expects today.
- **FR-029.** Data from a previous connection is not mixed with data from a new connection to the same or a different server.

### Item sender and receiver attribution
- **FR-030.** Every item transfer is represented as a record containing: item (id, name), location (id, name), sending player (slot, name, game), receiving player (slot, name, game), item flags (classification), and direction relative to the local player (Received, Sent, or Own).
- **FR-031.** Items received from the server (`ReceivedItems`): receiver is the local player, sender is the slot that owns the location where the item was found. The item flags and location come from the packet.
- **FR-032.** Items the local player sends to others: the library builds the record from the server's item-send announcement (`ItemSend` print message) identifying the item, the sending player, and the receiving player. The record is stored when announced.
- **FR-033.** Items found in the local player's own world are marked direction Own (sender and receiver both the local player).
- **FR-034.** Scouted location info (FR-023) carries the receiving player (slot, name, game) taken from the scout data, and the owning (sending) player, which is the local player for local locations. A scout is not a transfer, so scouted locations are not added to the transfer records.
- **FR-035.** Player names resolve from the player list. If a slot is not in the player list (for example an unknown slot id), the record carries the slot number and an empty name.
- **FR-036.** Transfer records are retained for the session in arrival order and can be queried: all records, records received, records sent. Retention is bounded by session length. A reset (new connection) clears them.

### Logging
- **FR-037.** The library reports diagnostic messages through a logging hook that `ArchipelagoClient` routes to the engine logger at the same levels used today.
- **FR-038.** Malformed or unexpected packets are logged and skipped. They never crash the game or stop the connection.

### Removal of APCpp
- **FR-039.** The `external/APCpp` submodule, the `.gitmodules` entry, the `add_subdirectory` call, and all `APCpp` link references (root, engine, and game build files) are removed, and the engine source no longer includes `Archipelago.h` from APCpp. The existing test file `ArchipelagoClientTests.cpp` includes `<Archipelago.h>` and uses APCpp's `AP_NetworkItem` type. The developer approved changing those tests ("I UNDERSTAND — this is a breaking change."), so `AP_NetworkItem` is replaced by the library type `ap::ScoutedLocation` in the client's location-info hooks and tests, and no compatibility header is kept. Only the listed edits are authorized.

### Compatibility
- **FR-040.** The behavior `ArchipelagoClient` exposes today (`init`, `start`, `shutdown`, `isConnected`, `connectState`, `getPlayerId`, `sendLocationCheck`, `checkLocation`, `completeStory`, `updateDebugInfo`, location assignments, pending items, ledger, checked locations) is unchanged. The only API change is that the location-info test hooks take `ap::ScoutedLocation` instead of `AP_NetworkItem`. Existing tests pass after that approved substitution, with no change to any assertion or expected value.

## 7. Product Behavior

### Connection state transitions
| From | Event | To |
|-|-|-|
| Disconnected | socket opens | Connected |
| Connected | `Connected` packet processed (items cleared, slot data delivered), then data packages loaded and `Sync` sent | Authenticated |
| Connected | `ConnectionRefused` | ConnectionRefused |
| Connected / Authenticated | socket drops | Disconnected (then reconnect) |
| any | `shutdown()` | pre-initialized state |

### Rules
- Item-clear, then checked locations, then slot data, then data packages, then `Sync`, then Authenticated. Items arrive after `Sync`. This order matches APCpp and `ArchipelagoClient` relies on it for the title-screen hold.
- Item transfers received on reconnect are replays. The client's ledger decides what is new, as today.
- `ArchipelagoClient` treats library data as read-only. Only the library writes it.

## 8. Data Model

| Entity | Key attributes | Lifetime |
|-|-|-|
| Session info | seed name, team, own slot, status, refusal reasons | Reset on connection/shutdown |
| Room info | version, tags, permissions, hint cost, checksums, games | Reset on connection |
| Player | slot, team, name, alias, game | Reset on connection |
| Slot data | raw JSON object | Reset on connection |
| Data package | per game: item id→name, location id→name | Session (in memory) |
| Location sets | checked, missing | Reset on connection |
| Received item | index, item, location, sender slot, flags | Reset on connection |
| Scouted location | location, item, receiver slot, flags | Reset on connection |
| Item transfer record | item, location, sender, receiver, flags, direction | Reset on connection |

Sensitivity: the password and slot name are credentials. They are held in memory only, never logged and never stored in the data above after use for the connect packet.

## 9. Integrations and Dependencies

| Dependency | Purpose | Direction | Failure behavior |
|-|-|-|-|
| Archipelago server | Protocol endpoint | Bidirectional | Disconnect, reconnect, refusal handling (see section 14) |
| WebSocket client library (transport) | Open the socket, TLS, framing, ping/pong | Library uses it | Connect failure reported as Disconnected and retried |
| `nlohmann_json` (already a project dependency) | Build and parse protocol JSON | Library uses it | Parse error: packet logged and skipped |
| `ArchipelagoClient` | Only consumer of the library | Client → library calls; library → client callbacks | n/a |

## 10. Technical Architecture

- **Two layers inside `src/engine/archipelago/`:**
  1. A generic Archipelago library (own namespace). It owns the transport adapter, packet encoding and decoding, handshake, session data store, name resolution, and transfer records. It has no knowledge of the game.
  2. `ArchipelagoClient`. It owns game logic and calls the library through an interface.
- **Transport adapter:** a thin class that wraps the chosen WebSocket library, so the library can swap transports and tests can substitute a fake transport that replays packets.
- **Threading:** one network thread (owned by the transport) delivers packets. A store guarded for concurrent access holds the data. Callbacks run on the network thread, as with APCpp, and `ArchipelagoClient` already handles that (existing mutex and receipt queue).
- **Lifetime:** `ArchipelagoClient` currently deliberately leaks its session client so network callbacks never touch a destroyed object. The new design must preserve safe teardown: `shutdown()` stops and joins the network thread before the client's state is destroyed.
- **Build:** the library sources are added to the existing engine target. No new bundled dependency tree is added.

## 11. Technology Recommendations

| Item | Status | Detail |
|-|-|-|
| WebSocket transport via an established library, added through vcpkg (`vcpkg.json`) | Required (confirmed) | Protocol logic is custom; the transport is not. |
| IXWebSocket as the transport | Recommended | APCpp already uses it and it supports `ws://` and `wss://`. Final selection is made in planning. Alternatives: Boost.Beast, libwebsockets. |
| `nlohmann_json` for JSON | Preferred | Already a project dependency; replaces jsoncpp. |
| TLS backend | Recommended | Use whichever backend the chosen transport package supports through vcpkg, instead of the bundled mbedTLS tarball. |
| Language standard | Required | Project standard (C++26 per `vcpkg.json` description). |

## 12. Security and Privacy

- Password and slot name are never written to logs.
- `wss://` verifies server certificates by default. Disabling verification is not offered.
- Incoming packets are untrusted: all fields are validated for type and range before use, and oversized or malformed packets are rejected without crashing.
- No new secrets are stored on disk.

## 13. Performance and Scalability

- Expected volume: tens to thousands of received items and location ids per session, and data packages for a handful of games. No numeric performance targets are specified.
- Parsing and store updates must not stall the game thread. Heavy work (data package parsing) runs on the network thread.
- Assumption: a data package for a typical multiworld is a few MB at most and held in memory for the session.

## 14. Reliability and Failure Handling

| Failure | Behavior |
|-|-|
| Socket cannot open / drops | Status Disconnected, automatic retry with backoff. |
| `ConnectionRefused` | Status ConnectionRefused, reasons stored, no automatic retry loop. |
| Malformed packet | Logged and skipped. |
| Data package unavailable or incomplete | Names empty, ids still available (FR-026). |
| Unknown slot in a packet | Record keeps the slot number with empty name (FR-035). |
| Reconnect | Full reset, then server replay of items and checked locations (FR-016 to FR-018, FR-029). |
| `shutdown()` during connect | Network thread stops and joins; no callbacks fire afterward. |

## 15. Observability

- Library diagnostics go through the logging hook, routed to the engine logger (trace for protocol traffic, info for lifecycle, warn/error for failures), matching what `ArchipelagoClient` logs today.
- The existing debug-info output of `ArchipelagoClient` continues to work.

## 16. Configuration and Environment

- No new user-facing settings. Server URL, game, slot, and password still come from the connection screen.
- The client version reported to the server and the item-handling flags needed for the existing behavior are set by the library with the same values APCpp sent today.
- Build configuration drops the APCpp-specific options.

## 17. Implementation Considerations

- APCpp's observable behavior is the compatibility reference. Planning should capture APCpp's exact Connect packet contents (version, tags, items-handling flags, UUID) and its URL handling and reconnect timing before replacing it.
- Order of work: library and fake transport with tests first, then rewire `ArchipelagoClient` behind the interface, then remove APCpp from the build.
- `ArchipelagoClient` types currently taken from the APCpp header (`AP_NetworkItem`, `AP_ConnectionStatus`) and used in the test hooks are replaced by library types. The existing tests that used `AP_NetworkItem` are updated to `ap::ScoutedLocation` with the developer's approval; no other test changes.
- `.gitmodules` and the git submodule entry removal change repository history and checkouts. CI and contributors need a fresh submodule state.
- After implementation, Plane ticket GAUNTLETDA-12 is updated with a short paragraph (a few sentences) and up to 5 bullet points describing the changes.

## 18. Acceptance Criteria

| ID | Criterion | Verification |
|-|-|-|
| AC-1 | Build and tests succeed with `external/APCpp`, its `.gitmodules` entry, and all build and link references removed. | Build + repository search for "APCpp" in source, CMake and `.gitmodules` finds none. |
| AC-2 | Against a fake server, the library completes the handshake, reaches Authenticated only after data packages are loaded, and delivers item-clear, checked locations, then slot data, in that order. | Automated test |
| AC-3 | A refused connection ends in ConnectionRefused with the server's reasons stored and readable. | Automated test |
| AC-4 | A socket drop moves to Disconnected, reconnects, resets stored data, and replays items and checked locations without duplicates in the stored data. | Automated test |
| AC-5 | All data listed in FR-020 to FR-027 is readable from `ArchipelagoClient` after connection. | Automated test |
| AC-6 | A received item's record names the sender and the receiver (slot, name, game). | Automated test |
| AC-7 | An item sent to another player produces a record naming both sender and receiver, with direction Sent. | Automated test |
| AC-8 | An own-world item produces a record with direction Own. | Automated test |
| AC-9 | An unknown slot or missing data package entry yields empty names and valid ids, without errors. | Automated test |
| AC-10 | Malformed packets are skipped, and the connection stays up. | Automated test |
| AC-11 | `shutdown()` and `start()` are safe when repeated or called on a never-initialized client. | Automated test |
| AC-12 | Sent location checks, scouts, and story-complete reach the server in the correct packet form. | Automated test |
| AC-13 | All existing `ArchipelagoClient` and Archipelago-related tests pass. The only edits to them are the approved `AP_NetworkItem` to `ap::ScoutedLocation` substitution and comment updates. | Test run + diff review |
| AC-14 | In a manual session against a real Archipelago server (`ws://` and `wss://`), connect, receive items, check locations, and complete the story behave as before. | Manual verification |
| AC-15 | Generic code lives in new files in `src/engine/archipelago/`, separate from `ArchipelagoClient`, with no game types included by the library. | Review |
| AC-16 | GAUNTLETDA-12 is updated with a short paragraph and up to 5 bullets. | Manual |

## 19. Requirements Traceability

| Requirement | Origin |
|-|-|
| FR-001 to FR-004, AC-15 | Intent: separate helper in `engine/archipelago` |
| FR-020 to FR-029 | Intent: data from the server stored and readily available; confirmed decision 1 |
| FR-030 to FR-036 | Confirmed decision: know who sent and who received each item |
| FR-005 to FR-019, FR-037, FR-038 | Intent: replace APCpp, only what the game uses today |
| FR-039 | Confirmed decision: fully remove APCpp |
| FR-040 | Intent: existing behavior preserved; developer approval for the listed test changes |
| Section 11 transport | Confirmed decision: transport via library, custom library for Archipelago logic |
| AC-16 | Intent: ticket update |

## 20. Decisions and Assumptions

### Confirmed decisions
1. Server information the game uses, plus room info, players, slot data, location lists, and the data package, must be stored and usable.
2. Each item that is sent or received must identify who sent it and who received it.
3. Only functionality the game uses today is implemented.
4. APCpp is fully removed with all references.
5. Transport uses an established library. The custom library implements Archipelago logic.
6. Files go in `src/engine/archipelago/`, as a generic library plus `ArchipelagoClient` behind a small interface.

### Recommendations (not yet binding)
- IXWebSocket via vcpkg as the transport, nlohmann_json for JSON, and the transport package's TLS backend.

### Assumptions
| Assumption | If wrong |
|-|-|
| The Archipelago protocol packets the game needs are `RoomInfo`, `GetDataPackage`/`DataPackage`, `Connect`/`Connected`/`ConnectionRefused`, `Sync`, `ReceivedItems`, `RoomUpdate`, `LocationInfo`, `LocationChecks`, `LocationScouts`, `StatusUpdate`, `PrintJSON` (`ItemSend`), and ping handling. | Packet list grows. |
| "Sent" item attribution comes from `ItemSend` print messages. APCpp already receives them with its current Connect settings (it filters them today), so no Connect change is needed. | If a server stops sending them, sent records are missing. |
| The connect values APCpp sends today (version 0.5.1, items handling 7, no tags) were read from the APCpp source and are reused. | n/a (confirmed from source) |
| Reconnect and retry timing can match APCpp's rough behavior; exact timing is not player-visible. | Adjust to taste later. |

## 21. Open Questions

No known open questions.
