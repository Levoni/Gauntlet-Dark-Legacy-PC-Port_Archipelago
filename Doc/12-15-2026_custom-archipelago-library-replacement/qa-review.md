# QA Review Findings

**Reviewer:** Independent QA Agent
**Feature:** Replace APCpp with the in-house `ap::Session` library (`src/engine/archipelago/Ap*`)
**Diff reviewed:** `83044073..HEAD` on `feat/custom-archipelago-library` (Doc/ excluded from code reading)
**Method:** read every `Ap*` source file, the `ArchipelagoClient` diff, the new tests, and the original APCpp `Archipelago.cpp`. Re-ran `tests.exe "[ap]"` (45 cases, all pass). No files other than this report were changed. Nothing was run against a real server or a real `IxTransport`.

## Summary

| Severity | Count |
|----------|-------|
| Critical | 0     |
| High     | 1     |
| Medium   | 5     |
| Low      | 7     |
| **Total**| 13    |

## Findings

### [HIGH] F-1: AC-5 is not met: no stored library data is readable from `ArchipelagoClient`

- **Type:** acceptance-criteria
- **What:** AC-5 says all data in FR-020 to FR-027 (room info, players, slot data, checked/missing locations, names, transfers) is "readable from `ArchipelagoClient` after connection". `ArchipelagoClient` keeps the session in `private: std::unique_ptr<ap::Session> m_session` (`ArchipelagoClient.h:601`) and has no accessor for it. The only values it passes on are status, slot and seed name.
- **Where:** `src/engine/archipelago/ArchipelagoClient.h:601`; `tests/engine/archipelago/ArchipelagoClientSessionTests.cpp` (no test reads room info, players, transfers or slot data through the client). The data is only tested directly on `ap::Session` in `ApSessionTests.cpp:212`.
- **Failure scenario:** a game feature (for example a "who sent this item" HUD line) cannot get `ItemTransfer` records, because nothing in the client exposes them. The stated purpose of the feature, sender/receiver attribution, is unreachable from game code. The criterion would fail a literal check.
- **Suggested fix:** add a read-only accessor such as `const ap::Session* apSession() const` (null when not initialized) or thin forwarding methods (`transfers()`, `snapshot()`), with a client-level test through the fake transport. Alternatively, amend AC-5 to say "readable from `ap::Session`" and record the decision.

### [MEDIUM] F-2: One malformed item in a `ReceivedItems` packet leaves earlier items stored but never delivered

- **Type:** data-integrity
- **What:** `onReceivedItems` appends each item to `s.receivedItems` and `s.transfers` inside `data.update`. If a later item throws (`item.at("item")` missing or wrong type), the exception leaves the lambda. The `delivered` vector is never passed to `onItemReceived`, because the callback loop sits after the lambda. `handleMessage` catches the exception, but the earlier items are already in `receivedItems`.
- **Where:** `src/engine/archipelago/ApSession.cpp:326-356`
- **Failure scenario:** the packet is `index 0, items [A, B, {"location": 1}]`. A and B are stored at positions 0 and 1 and the callbacks are skipped. The server's Sync replay then hits `position < receivedItems.size()` and skips them. A and B are never given to the game for the rest of the connection, so the player silently loses progression items. A well-formed server will not send this, but FR-038 requires malformed packets to be survivable, and this one is not clean.
- **Suggested fix:** parse the whole packet into a local `std::vector<ItemTransfer>` first and only then append and notify. Alternatively, wrap the loop so that stored items are always passed to the callback. Add a test with a bad item in the middle of a list.

### [MEDIUM] F-3: An exception during the `Connected` handler or a data package reply stalls the handshake with no recovery

- **Type:** error-handling
- **What:** `onConnected` runs the item-clear, checked-location and slot-data handlers before it sets `handshaking = true` and calls `beginDataPackages`. `handleMessage` catches any exception and logs it. If any handler throws, or a `DataPackage` reply has an unexpected shape (`packet.at("data").at("games")` at line 271), `finishHandshake` is never reached. There is no timeout and no close or retry.
- **Where:** `src/engine/archipelago/ApSession.cpp:177-217`, `267-281`, `575-591`
- **Failure scenario:** a slot-data handler such as `onValidLocations` throws. The status stays `Connected` forever. `connectState()` is `Connecting`, so the title screen waits indefinitely and shows no error. APCpp had the same weak spot, but FR-038 says an unexpected packet must not "stop the connection".
- **Suggested fix:** wrap each client callback and each slot-data handler in its own try/catch, log it, and continue to `beginDataPackages`. For malformed `DataPackage` replies, treat the batch as "returned nothing" (the existing `lastBatch` erase) and advance. Add a test where a slot handler throws and the session still reaches Authenticated.

### [MEDIUM] F-4: Nothing tests the real `IxTransport`, the shutdown ordering, or the network thread

- **Type:** test-quality
- **What:** every test uses the fake transport, which runs on the test thread. `ApIxTransport.cpp` has zero coverage: the `Close`/`Error` mapping, text-frame sends, handler delivery, `stop()` joining the thread, and `setUrl` called from inside the handler (the wss to ws fallback) are all unexercised. FR-009, FR-010, FR-011 and FR-012 and the thread-safety goal are asserted only by code reading. AC-14 is manual. The `"[ap]"` tests ran against a fake server only.
- **Where:** `src/engine/archipelago/ApIxTransport.cpp:14-74`; tests: none
- **Failure scenario:** a regression such as a deadlock in `stop()` while a handler is blocked, a missing `Error`-to-closed mapping, or a data race in `Impl::handlers` would pass CI and appear only in play.
- **Suggested fix:** add a loopback test using `ix::WebSocketServer` (already in the vcpkg package). It should cover: connect on localhost, RoomInfo to Connect to Connected to Sync, a server-side close and the reconnect, and `shutdown()` completing within a time limit while a message handler is running. Run it once under TSan or `/fsanitize=thread` equivalent if available. At minimum, record the manual AC-14 result in the PR.

### [MEDIUM] F-5: `notify` flag differs from APCpp in two real situations

- **Type:** regression
- **What:** APCpp set `notify = (index == 0 && last_item_idx <= j) || index != 0`. `last_item_idx` was persisted in server data storage and kept across reconnects. The new rule is `notify = index != 0` (FR-017 documents it as intended). Two consequences are not mentioned in the spec:
  1. After a reconnect, or after a game restart, items that arrived while the player was offline are replayed at index 0 with `notify=false`. APCpp announced them with `notify=true`.
  2. An item that arrives between the Connected reply and the Sync reply: if the server sends it as the Sync reply's item list (index 0), it is delivered with `notify=false` though it is new.
- **Where:** `src/engine/archipelago/ApSession.cpp:322`; APCpp `Archipelago.cpp:1018,1030`. The game currently only logs `notifyPlayer` (`ArchipelagoClient.cpp:1003-1006`), so there is no visible impact today.
- **Failure scenario:** once the game uses `notify` to show "Received X from Y" popups, items sent to a player while they were offline never get a popup.
- **Suggested fix:** either confirm in the spec that "no popups for offline items" is intended, or track the highest position already delivered across connections (per slot and seed) and set notify true for positions above it. Add a test that documents the choice.

### [MEDIUM] F-6: The library's own `ap::Session` thread rules are not enforced, and some can be broken by a later caller

- **Type:** missing-scenario (concurrency)
- **What:** these `Impl` members are read on the network thread without synchronization and written on the game thread: `info`, `callbacks`, `slotHandlers`, `endpoint`, `configured`. Today this is safe only because `ArchipelagoClient` creates a new `Session` per `init()` and calls `configure()` and `registerSlotData()` before `start()`. `Session.h` says `configure()`/`registerSlotData()` are called "from one thread", but not that they must happen before `start()`.
  - `configure()` on a running session writes `callbacks`, `info`, `data.reset()` and `transport->setUrl` while the network thread reads them.
  - `registerSlotData()` after `start()` mutates the `std::map` while `deliverSlotData` iterates it.
  - `Session.h:38` claims reads are safe "from any thread", yet `isConfigured()` reads a plain `bool`.
- **Where:** `src/engine/archipelago/ApSession.cpp:68-83, 436-456`; `ApSession.h:38-40`
- **Failure scenario:** a future caller registers a slot handler after `start()`. The map is changed during iteration on a Connected packet, which is undefined behavior and shows up as a rare crash.
- **Suggested fix:** document and enforce the order. In `configure()` and `registerSlotData()`, return early (log) if the transport has been started, or guard `slotHandlers` and `callbacks` with a mutex. Make `configured` a `std::atomic<bool>`. Add a test that calls them after `start()`.

### [LOW] F-7: `Impl` destroys `transport` last, after the members the network thread uses

- **Type:** missing-scenario
- **What:** in `Session::Impl`, `transport` is the first member, so it is destroyed last. `dataPackage`, `data`, `callbacks` and the rest are destroyed first. `~Session` calls `shutdown()` which stops the thread, so this is safe. The `catch (...)` in `~Session` swallows a failure of `stop()`, after which the thread could still run against destroyed members.
- **Where:** `src/engine/archipelago/ApSession.cpp:68-86, 428-434`
- **Suggested fix:** declare `transport` last in `Impl` so it is destroyed first, and stopped in `~Impl` regardless.

### [LOW] F-8: Names can be permanently empty for transfers that arrive before the data packages are loaded

- **Type:** data-integrity
- **What:** `makeTransfer` resolves names when the record is created. A `ReceivedItems` packet (a live item from another player, index 0 gap handling aside) or a `PrintJSON ItemSend` can arrive after `Connected` but before the data packages finish downloading on a first run (no cache). Those records keep empty `itemName`/`locationName` for the whole connection, and the later Sync replay is skipped by the dedupe.
- **Where:** `src/engine/archipelago/ApSession.cpp:294-313, 315-356`. Tests always call `handshakeWithPackages()` first (`ApSessionTests.cpp`), so the order is untested.
- **Failure scenario:** first run on a new seed, another player sends an item while the download is in progress. The transfer record shows ids but no names.
- **Suggested fix:** resolve names lazily when reading (`transfers()`), or re-resolve empty names in `finishHandshake`. Add a test with a not-yet-loaded package.

### [LOW] F-9: `getPlayerId()` returns -1, not 0, between socket open and the `Connected` packet

- **Type:** regression
- **What:** FR-028 says the pre-`Connected` value must be what the client expects today. APCpp returned `ap_player_id` = 0 in that window, `Session::slot()` returns -1, and `ArchipelagoClient::getPlayerId()` forwards it when `isConnected()` is true. The header comment says "unchanged" (`ArchipelagoClient.h:652`), which is wrong for this window.
- **Where:** `ArchipelagoClient.cpp:500-505`; `ApTypes.h:78`. There are no callers of `getPlayerId()` today, and `ownSlot()` maps anything <= 0 to -1, so no behavior changes now.
- **Suggested fix:** fix the comment, or return 0 from the client for slot < 0 while connected.

### [LOW] F-10: Unknown item names are now empty; APCpp returned "Unknown Item<id> from <game>"

- **Type:** regression
- **What:** FR-026 sets this deliberately, but `assignedItemName()` is documented as "empty string if nothing has been cached yet", so an unresolved name is now indistinguishable from "not scouted". `ArchipelagoClient.cpp` `storeAssignments` stores `item.itemName` as is.
- **Where:** `ArchipelagoClient.cpp` (`storeAssignments`), `ApDataPackage.cpp:80-98`
- **Suggested fix:** note it in the header comment; no code change is needed unless a caller relies on the old string.

### [LOW] F-11: `sendLocationChecks` result is ignored, so a check sent while the socket is open but before authentication is lost

- **Type:** error-handling
- **What:** `ArchipelagoClient::sendLocationCheck` guards on `isConnected()` (true for `Connected`, i.e. before the `Connected` packet and Sync). `m_session->sendLocationChecks()` returns false if the send fails, but the client logs "Sent location check" regardless. A check sent before the server has authenticated the client is rejected by the server, and nothing re-sends it. This is the same as APCpp, so it is not a regression.
- **Where:** `ArchipelagoClient.cpp:510-516`
- **Suggested fix:** use the returned bool for the log message. Optionally, queue checks until Authenticated.

### [LOW] F-12: Endpoint parsing is fragile for scheme case, IPv6, whitespace and paths

- **Type:** missing-scenario
- **What:** `starts_with("wss://")` is case-sensitive, so `WSS://host` becomes hostPort `WSS://host` and the URL `wss://WSS://host:`. An IPv6 literal such as `[::1]` contains `:` so no default port is added and the connection uses port 443/80. Leading or trailing spaces and a trailing `/` are kept. APCpp did none of this either (it prefixed `wss://` blindly), so these are not regressions.
- **Where:** `src/engine/archipelago/ApEndpoint.cpp:7-25`
- **Suggested fix:** trim, match the scheme case-insensitively, detect the port after a closing `]`. Add the cases to `ApEndpointTests.cpp`.

### [LOW] F-13: Deeply nested slot data or packets can overflow the stack in `dump()`

- **Type:** missing-scenario
- **What:** `slotData.dump()` and `value.dump()` are recursive in nlohmann. A server (the user picks it) that sends tens of thousands of nested arrays inside `slot_data` can overflow the stack on the network thread. The parser itself is iterative. APCpp (jsoncpp) had similar limits.
- **Where:** `src/engine/archipelago/ApSession.cpp:200, 223`
- **Suggested fix:** pass a depth-limiting parser callback, or reject messages over a size or depth limit in `handleMessage`.

## Verified as correct (no finding)

- Status mapping matches APCpp: Refused stays set until a later successful authentication (`ApSession.cpp:253-262`, APCpp `getDataPkgRequest`), and Authenticated is set after the Sync send. The status is Connected on socket open, Disconnected on close or error.
- wss to ws fallback: third consecutive failure, no fallback after a wss authentication, never with an explicit scheme (matches APCpp `retries-1 >= 2`).
- Shutdown/stop ordering: `stopping` is set, `transport->stop()` joins the IX thread, and only then is data cleared and `m_session` reset (`ApSession.cpp:465-479`, `ArchipelagoClient.cpp:384-388`). No handler can run after `stop()` returns. No null `m_session` dereference found: every use is guarded by `m_initialized` (set only after `m_session` is created and reset together), and `completeStory` also checks `!m_session`.
- Callbacks run outside the `SessionData` mutex, and `DataPackage` has its own mutex with no nested lock order problem.
- Sender and receiver attribution: `ReceivedItems.player` is the sender, `LocationInfo.player` is the receiver, `PrintJSON ItemSend.item.player` is the sender and `receiving` is the receiver. Direction is correctly Received, Sent or Own. Skipping `receiving == slot` prevents double records.
- Data package cache file names stay compatible with APCpp (`<alnum game>-<alnum checksum>.json`), and are sanitized against path traversal.
- No `APCpp` or `<Archipelago.h>` references remain in src, tests, CMake or CI files. The approved test edits only swap the type and comments.

## Acceptance Criteria Verdict

| AC | Status | Covered By |
|----|--------|------------|
| AC-1 no APCpp references, builds | ✅ | Build + search (verified, no matches) |
| AC-2 handshake order, Authenticated after packages | ✅ | ApSessionTests.cpp:121, 146 (always uses a packages-first order, see F-8) |
| AC-3 refused with reasons | ✅ | ApSessionTests.cpp:203, ArchipelagoClientSessionTests.cpp:73 |
| AC-4 drop, reconnect, reset, replay without duplicates | ⚠️ Partial | ApSessionTests.cpp:239, 388, 412. Fake transport only; no real reconnect (F-4) |
| AC-5 FR-020..027 readable from `ArchipelagoClient` | ❌ | Tested on `ap::Session` only (F-1) |
| AC-6 received item names sender and receiver | ✅ | ApSessionTests.cpp:353 |
| AC-7 sent item, direction Sent | ✅ | ApSessionTests.cpp:438 |
| AC-8 own item, direction Own | ✅ | ApSessionTests.cpp:353 (Own) |
| AC-9 unknown slot or missing name, empty names | ✅ | ApSessionTests.cpp:424 |
| AC-10 malformed packets skipped | ⚠️ Partial | ApSessionTests.cpp:509. Covers top-level shape only; not field-level partial failure (F-2, F-3) |
| AC-11 shutdown/start safe when repeated or never initialized | ✅ | ApSessionTests.cpp:289, 304; ArchipelagoClientSessionTests.cpp:142 |
| AC-12 checks, scouts, goal packet form | ✅ | ApSessionTests.cpp:312, ApPacketsTests.cpp |
| AC-13 existing tests pass, only approved edits | ✅ | Diff reviewed: type swap and comments only. The 1 failing case and 12 ctest failures were reported as pre-existing (not re-verified by me) |
| AC-14 manual real server ws and wss | ❌ Not verified | Manual only; no result recorded. TLS backend (mbedTLS) is present in vcpkg, but no wss handshake was exercised |
| AC-15 generic code separate, no game types | ✅ | Review: `Ap*` files include no game headers |
| AC-16 Jira update | n/a | Manual |

## Recommendation

- [ ] Approve
- [x] **Fix required**: 1 high finding (F-1) must be fixed or explicitly accepted with a written rationale (or AC-5 re-worded). Medium findings F-2 to F-6 should be fixed or accepted. AC-14 (manual real-server check, ws and wss) must be run before merge.
- [ ] Discuss

## Resolution (implementer, 2026-12-15)

| Finding | Severity | Status | Notes |
|-|-|-|-|
| F-1 | High | Resolved | `ArchipelagoClient::serverData()`, `itemTransfers()`, `itemName()`, `locationName()` added; covered by "the client exposes the server data and item transfers". |
| F-2 | Medium | Resolved | `onReceivedItems` reads every entry before storing any; covered by "a malformed item rejects the whole ReceivedItems packet". |
| F-3 | Medium | Resolved | A throwing slot-data handler is logged and skipped; a malformed `DataPackage` reply still advances the handshake. Covered by two new session tests. A handshake that never gets any reply (no timeout) remains, as with APCpp. |
| F-4 | Medium | Accepted | `IxTransport` is a thin forwarder; it is covered by the manual real-server check (AC-14) instead of a loopback test. |
| F-5 | Medium | Accepted | The `notify` flag is only logged by the game today; revisit when a feature consumes it. |
| F-6 | Medium | Accepted | `configure()`/`registerSlotData()` are called only before `start()`, as documented in `ApSession.h`. |
| F-7 to F-13 | Low | Accepted | Same behavior as APCpp or no current caller; listed for follow-up. |

Findings: 13. Resolved: 3 (the only high and two medium). Accepted with rationale: 10. Critical/high open: 0.
