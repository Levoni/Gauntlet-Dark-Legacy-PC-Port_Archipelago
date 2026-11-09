# Spec: Apply Archipelago Received Items to Player Inventory

Source intent: `intent.md` (same folder). Status: reviewed with the ambiguity detector; decisions confirmed.

## 1. Overview
Items sent to the player through the Archipelago multiworld currently have no effect, except the progression blocks (shards, realm unlocks, level unlocks), which only set ownership flags. This feature makes every other received item take effect on every party member's character, the same way it would if the character had picked it up in-game. Each receipt must take effect exactly once. This holds across reconnects, game restarts and new games against the same multiworld. It also holds when the item came from the player's own in-game pickup, whose echo from the server must be ignored.

Two related behaviors change:
- Death and bomb traps sent by *other* players become a poison apple.
- A chest's location check moves from "chest opened" to "chest item picked up", where feasible.

## 2. Goals
- G1. Items received from another player (or the server) are applied to every non-departed party member.
- G2. No receipt is applied twice, across reconnect, restart and new game, for the same multiworld (seed + slot).
- G3. The server's echo of an item the player already obtained through an in-game route is ignored.
- G4. Death and bomb traps received from other players give a poison apple instead of spawning.
- G5. Chest location checks fire on item pickup (trap chests excepted, see FR-030).

## 3. Non-Goals
- Changing how death and bomb traps behave when randomized into the player's own locations: they still spawn.
- Stopping the player from receiving the same item a second time from a different in-game source.
- Changing item randomization or placement.
- Changing how shards, realm unlocks and level unlocks are tracked (they keep using the existing progression state).
- New HUD or UI design beyond reusing existing pickup feedback.
- Online play. This feature covers local single-player and local co-op only; online play is a separate story.
- Reconciling the received-items ledger with existing save progress (for example giving earlier items to a new character).
- Any change to the vendored Archipelago client library.

## 4. Users and Personas
- **Player (single or co-op host):** connects to a multiworld and expects received items to show up on their characters.
- **Local co-op party members:** each eligible member on the same machine receives each item.
- **Other multiworld players:** send items, including traps, to this player.

## 5. User Experience
**J1. Live receipt.** The player is connected and in a level. Another player sends a Red Potion. On the next play-scene update every non-departed party member gains a potion (or the item's equivalent effect). A pickup card shows only if the item is a progression item (FR-015).

**J2. Receipt outside play.** The player is on the title screen or between scenes when an item arrives. The item is recorded and applied as soon as the party is in play (see FR-012).

**J3. Reconnect or restart.** The player reconnects, restarts, or starts a new game. The server replays the full item list. Items already applied are skipped. Only items not yet applied are applied.

**J4. Own pickup.** The player opens a chest that Archipelago filled with their own Red Potion and picks it up. They get the potion through the normal pickup. When the server echoes the same item back, nothing further is applied.

**J5. Trap from another player.** Another player sends a Death or Time Bomb. Every standing party member takes the Rotten Apple damage immediately (fallen members are skipped, FR-003). Nothing spawns.

**J6. Trap from own location.** The player opens a chest holding their own Death or Time Bomb. It spawns as today. The echo is ignored, so no poison apple follows.

**Edge cases and recovery**
- An item that cannot be applied (see FR-014) is consumed and logged.
- Disconnect mid-replay: unprocessed items are replayed on the next connection and handled by the ledger.

## 6. Functional Requirements
**Application**
- FR-001. Every received item whose id is not in a progression block (shard, realm, level) and which is not already applied is applied to every party member who is not departed, using the same rules as an in-game pickup of that item (amount, kind, subtype, limits).
- FR-002. Item kinds covered: gold, keys, food, potions, weapon/armor/speed/special power-ups, runestones, scrolls, legend items, gargoyle keys, treasure and any other kind the item table maps to a pickup. Unknown item ids are logged and skipped.
- FR-003. Fallen (not Standing) but non-departed members receive every item except those that change health: food (including the Rotten Apple from FR-010) skips fallen members and is consumed for them (FR-014). All other items, such as potions, keys, power-ups, relics and gold, still go to fallen members.
- FR-004. Food is not held in inventory. It takes effect immediately (heal or harm), as it does on pickup.
- FR-005. Progression-block items (shard, realm, level) keep their existing flag handling, which stays idempotent and unchanged. They are not applied to characters. They do pass through the ledger's position check so their pickup card (FR-015) shows only once per receipt, not again on replay.

**Traps**
- FR-010. A Death (id 1071) or Time Bomb (id 1070) received from another player gives each party member a Rotten Apple (id 1016, record GAPPLE) instead. The "poison apple" in the intent is this Rotten Apple, and its damage applies to the member immediately exactly as the in-game pickup does: reduced by armor, and never taking the member below 1 health, so it cannot kill.
- FR-011. A Death or Time Bomb in an own-world location spawns as today, whether in a chest or on the floor. Its server echo applies nothing (FR-021).

**Timing**
- FR-012. Items are applied on the next play-scene update after receipt. If no play scene is active, they wait in a pending queue (persisted, FR-025) and apply when the party next enters play.
- FR-013. Application happens on the game thread at a point that is safe for the committed simulation. Network callbacks never mutate character saves directly.
- FR-014. When an item cannot be applied to a member (for example keys or potions at maximum, or health already full), it is consumed for that member and logged. It is not held pending. Losing such an item is acceptable.
- FR-015. Only items with progression priority in the item table show the existing pickup card when first received: runestones, gargoyle keys, and the shard, realm-unlock and level-unlock items. Legend items and all other received items apply without a card. The card shows once per new receipt, never for a skipped replay or echo. No new UI is added.

**Dedupe and echo**
- FR-020. Every receipt has a stable position in the slot's received-item list. An item is applied only if its position is beyond the highest position already processed for this seed + slot.
- FR-021. When the player actually obtains an item from an own-world location in-game (the item is picked up, or for a trap the trap spawns), one "expected echo" for that item id is recorded, and it is recorded before the location check is sent. The next unprocessed receipt of that id consumes it and is skipped, not applied. A location check that is sent without the item being obtained (for example a visit-based check) records no expected echo, so its echo is applied normally.
- FR-021a. An expected echo is recorded at most once per location, on the committed simulation pass only, and never for a check that was not sent (for example while not connected).
- FR-021b. Because a normal chest's check is sent on item pickup (FR-030), its check, its expected echo and the item grant happen together. The chest opening alone records nothing, so the open-then-grab gap cannot lead to a double grant or a lost item.
- FR-021c. Expected echoes are not recorded for progression-block ids (shard, realm, level), because those receipts only set flags (FR-005).
- FR-022. The echo of a trap (Death, Time Bomb) that spawned from an own-world location is suppressed the same way. A Death or Time Bomb receipt with no expected echo to consume is treated as sent by another player and becomes a Rotten Apple (FR-010).
- FR-023. Locations checked in an earlier session are already part of the persisted checked-location set; their echoes are handled by FR-020 or FR-021, never applied a second time.
- FR-024. The "already processed" state is keyed by multiworld identity (seed and slot) and is shared across all save slots and new characters, matching how checked locations work today. A different seed or slot starts empty. Items applied to one character are not re-applied to a new or different character; reconciling progress between the ledger and existing saves is out of scope.
- FR-025. The processed position, expected echoes, and the pending-apply queue are persisted with the same cadence as the checked-locations file, including shutdown.
- FR-026. Session mapping (user note): on connection, the locations-checked and items-received (notify false) callbacks are used to build a session map of which own-world locations are already checked and which receipts are replays. This map supports FR-020 to FR-023 and is rebuilt on every connection.

**Chest check**
- FR-030. A chest's location check is sent when its held item is picked up, not when the lid opens. Exceptions where there is no pickup keep the open-time check: chests that release Death, bomb or trapped-chest explosions, and chests with no held item.
- FR-031. A chest whose item is picked up sends exactly one check (no duplicates across rewind or checkpoint).
- FR-032. A chest that is opened but whose item is never picked up sends no check and can still send it later when picked up.

## 7. Product Behavior
- **Ordering:** receipts are processed in server order. Application order within a frame follows receipt order.
- **Idempotency:** processing the same receipt twice, from replay, reconnect or duplicate callback, has no further effect.
- **Reversibility:** applied effects are not undone. Saves keep them.
- **Validation:** unknown ids and malformed ledger files are logged; a malformed or mismatched ledger is treated as empty for that identity (see Section 14).
- **Co-op membership:** an item goes to members present when it is applied. Members who join later do not get items applied earlier.

## 8. Data Model (conceptual)
| Entity | Attributes | Owner / lifecycle |
|-|-|-|
| Received ledger | seed, slot, highest processed position, expected echoes (item id → count), pending queue | One per multiworld identity; replaced on a different seed or slot; persisted |
| Pending receipt | item id, receipt position, origin class (other player / echo / unknown) | Created on receipt, removed once applied to all current members |
| Session location map | checked own-world location id, assigned item id | Rebuilt per connection from callbacks and cached scouts |
| Item mapping | id → kind, subtype, record, priority | Existing item table; needs lookup by id |

Sensitivity: low. No personal data. Slot and seed identifiers are already stored.

## 9. Integrations and Dependencies
- **Archipelago client library:** item-received callback currently delivers only item id and a notify flag, with no position, sender or location. Location-checked callback delivers a location id. Item-clear fires at the start of every connection.
- **Location assignments:** scouted assignments (location → item name and owning player) identify own-world items and tell own items from other players' items.
- **Checked-location store:** existing, per seed + slot; the ledger follows the same persistence pattern.
- **Item pickup rules:** the existing take-item logic defines amounts, limits and refusals.
- Failure behavior: if assignments are not yet scouted when items arrive, processing waits (FR-040).

## 10. Technical Architecture
- **Receipt position** is derived by counting receipts since the connection's item-clear, which reproduces the server's append-only list order. The vendored library is not modified. Reading it shows the callback is invoked once per item, in order, for the full replay on connect and for each live packet.
- **Receive path:** callback records the receipt into a thread-safe inbox with its position. It does no game mutation.
- **Apply path:** the play scene drains the inbox each update, in the same place progression refresh runs. It filters through the ledger (position, echo), then applies to each non-departed party member through the existing take-item logic. The poison-apple substitution happens here.
- **Echo recording:** the existing in-game location-check path records an expected echo when the location is own-world and its assigned item is one of ours. This runs on the committed pass only.
- **Chest check move:** the pickup path resolves a taken item back to the chest holding it and reports that chest's location. The open-time report stays only for the FR-030 exceptions.
- **Persistence:** ledger saved beside the checked-locations file, loaded at the same point on connection, rejected on seed or slot mismatch.
- **Rollback:** application occurs on the committed tick only. Online play is out of scope.
- **Test seams:** add test hooks to the client for live receipts (notify true), with position, and for echo scenarios.

## 11. Technology Recommendations
- **Required:** existing C++ codebase and conventions, Catch2 tests, existing JSON persistence pattern.
- **Preferred:** reuse existing take-item logic and the party-wide grant pattern used for shards.
- **Not chosen:** relying only on the library's notify flag (server-persisted last-received index) as the "already received" signal. It is library-internal, resets when multiworld mode is off, and does not cover echoes or a crash between receipt and application.

## 12. Security and Privacy
- Ledger is local, non-sensitive, validated on load (size and format) and ignored on mismatch.
- Item ids from the server are validated against the item table before use.
- Network callbacks must not touch game state directly (FR-013).

## 13. Performance and Scalability
- Item lists are small (hundreds). Replay processing of the full list on connect must not stall a frame. Assumption: negligible cost.
- Pending queue is bounded by the received-item list size.

## 14. Reliability and Failure Handling
- The ledger is written at the existing save points. A crash after an item is applied but before the next save may apply it again on the next run. This is accepted.
- A crash before the ledger records a receipt means the item is replayed by the server on the next connection and applied then.
- Corrupt or mismatched ledger: treated as empty for that identity; log a warning. Risk: a rare double-apply, accepted.
- Reconnect during replay: replay restarts at position 0; the ledger skips what was processed.
- Scouts not ready: items wait in the inbox until assignments are known or the 5-second limit passes (FR-040).
- FR-040. Echo classification waits for location assignments (the scouts). If the seed has no scoutable locations, receipts are processed immediately with nothing to wait for. Otherwise, if the scouts have not arrived 5 seconds after the connection is established, waiting receipts are applied without echo suppression. If any of those turn out to be echoes, they are applied twice; this is accepted.
- FR-041. No receipt is processed until the connection is bound to its seed and slot and the ledger for that identity has been loaded. Receipts arriving earlier are held in order.

## 15. Observability
- Log each receipt: id, position, classification (applied, replay-skip, echo-skip, unknown id, queued), and trap substitution.
- Log ledger load, save, mismatch and reset.

## 16. Configuration and Environment
- No new user settings. Ledger file lives in the existing save directory.
- Offline/single-player mode produces replay-style receipts; they follow the same rules.

## 17. Implementation Considerations
- Item table needs a lookup by id (today only by name).
- Existing tests are the API contract; chest-open check tests will need an approved breaking-change confirmation before they are altered.
- Header edits trigger large rebuilds; batch them.
- Existing checked-location files from older versions may include chests opened but never picked up. Their echoes are not expected to be suppressed incorrectly because no expected echo exists for them.
- Recommended order: ledger and persistence, receive path and application, trap substitution, echo recording, chest check move.

## 18. Acceptance Criteria
- [ ] AC-1. A Red Potion sent by another player adds a potion to every non-departed party member in a live session.
- [ ] AC-2. Reconnecting does not re-apply any item already applied.
- [ ] AC-3. Restart, then reconnect: no item already applied is applied again.
- [ ] AC-4. New character or new game against the same seed and slot: no item already applied is applied again.
- [ ] AC-5. A different seed or slot starts with an empty ledger.
- [ ] AC-6. Picking up an own-world item in-game applies it once; its server echo applies nothing.
- [ ] AC-7. A Death or Time Bomb from another player gives each member a poison apple and spawns nothing.
- [ ] AC-8. A Death or Time Bomb in an own location still spawns; its echo applies nothing.
- [ ] AC-9. An item received on the title screen applies when the party next enters play.
- [ ] AC-10. A chest's check is sent when its item is picked up, once.
- [ ] AC-11. An opened-but-untouched chest sends no check; a Death or bomb chest still sends its check on open.
- [ ] AC-12. Progression-block items (shard, realm, level) set the same ownership flags as before and are not applied to characters.
- [ ] AC-13. Unknown item ids are logged and do nothing.
- [ ] AC-14. A corrupt ledger does not crash or block connection.
- [ ] AC-15. Two local co-op members both receive each item.
- [ ] AC-16. With one standing and one fallen member, a received Apple or Rotten Apple affects only the standing member, and a received potion goes to both.
- [ ] AC-17. A received Rotten Apple reduces a standing member's health like the in-game pickup and leaves them at 1 health at minimum.
- [ ] AC-18. An item that cannot be applied (for example a Key at the maximum) is dropped for that member, logged, and does not stay pending.
- [ ] AC-19. A newly received runestone, gargoyle key, shard, realm unlock or level unlock shows a pickup card once; a legend item or any other item shows none; a replayed or echoed receipt shows none.
- [ ] AC-20. A location check sent without the item being obtained (visit-based check) leaves its echo to be applied.
- [ ] AC-21. When scouts have not arrived 5 seconds after connection, waiting receipts are applied without echo suppression. When the seed has no scoutable locations, receipts apply immediately.
- [ ] AC-22. Receipts arriving before the ledger loads are held and then processed in order.
- [ ] AC-23. A fallen member still receives potions, keys, power-ups, relics and gold.

## 19. Requirements Traceability
| Requirement | Origin |
|-|-|
| FR-001, FR-003, AC-15 | Intent: "every player when in co-op" |
| FR-010, FR-011 | Intent: other-player traps give poison apple; own-location traps still spawn |
| FR-020 to FR-025 | Intent: carry through restarts and new games |
| FR-021, FR-022 | Intent: ignore echo of in-game pickup |
| FR-026 | User note on using callbacks to build a session mapping |
| FR-012 | Intent: immediate unless deferral much easier |
| FR-030 to FR-032 | Intent: chest check on pickup if not too invasive |

## 20. Decisions and Assumptions
**Confirmed decisions (from intent and user answers)**
- Persistence of "already received" across restarts and new games.
- Immediate application unless deferral is much simpler; all co-op players receive.
- Own pickup echo is ignored; receiving the same item again in-game is allowed.
- Death and bomb traps from other players become a poison apple; own-location traps spawn as before.
- Chest check on pickup is in scope if not too invasive.

- "Poison apple" is the Rotten Apple (id 1016, GAPPLE), with damage applied immediately as the in-game pickup does; it cannot kill (health stays at 1 minimum).
- Items that cannot be applied are consumed and logged; loss is acceptable.
- A crash between applying and saving may re-apply an item; the ledger is written at existing save points.
- Pickup cards show only for progression-priority items (runestones, gargoyle keys, shard/realm/level unlocks); no new UI.
- Echo suppression applies only to items actually obtained in-game; checks sent without obtaining the item leave their echo to be applied.
- Online play, ledger-to-save reconciliation, and changes to the vendored library are out of scope.
- Fallen members skip food (including the Rotten Apple); they receive everything else.
- Scout wait is 5 seconds from connection, with immediate processing when nothing is scoutable; a double-apply after the timeout is accepted.
- The persisted ledger (position, expected echoes, pending queue) is the dedupe method, not the library's notify flag.
- Items apply on the next play-scene update, queuing when not in play.
- Trap chests (Death, bomb) keep the open-time check because they have no pickup; only normal item chests move to pickup.

**Assumptions**
- A1. The callback order reproduces the server's list order, so a count since item-clear equals the position. The vendored library cannot be changed.
- A2. Echoes of own-world items arrive after the local check or are replayed with a persisted expected echo.
- A3. Members joining later do not receive earlier items.
- A4. Slot and seed identity is available before items are processed.

## 21. Open Questions
There are no known open questions.
