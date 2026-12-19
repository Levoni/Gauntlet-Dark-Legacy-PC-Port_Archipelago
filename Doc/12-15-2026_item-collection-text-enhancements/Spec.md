# Spec: Item Collection Text Enhancements

Source: Plane work item GAUNTLETDA-3. Intent: `intent.md` in this folder.
Depends on: the in-house Archipelago library (GAUNTLETDA-12, branch `feat/custom-archipelago-library`, spec in `Doc/12-15-2026_custom-archipelago-library-replacement/`), which replaces APCpp.

## 1. Overview
When the game is connected to an Archipelago multiworld, the HUD shows a short-lived "receipt" panel in the top-right corner each time an item changes hands for the local party. Today each line shows only the item's name. This work changes each line to say who sent which item to whom, colors the item name by its priority, and makes the panel narrower, with smaller text and a uniform line height. The panel is shared by all local players.

The receipt panel is an existing HUD element (the item receipt log). Vanilla (non-Archipelago) sessions never show it, and that does not change.

The in-house library already records the sender, receiver and classification of every item it handles. This work carries that information from the library to the HUD and does not change the library's protocol behavior.

## 2. Goals
- Each message reads "{sender} sent {item} to {receiver}".
- The item name's color shows its priority at a glance.
- The panel takes up 1/4 of the screen width, uses smaller text, and every message has the same height.
- Local co-op players share one panel.

## 3. Non-Goals
- Changing when items are collected, granted or applied to the party.
- Showing messages for items one non-local player finds for another non-local player.
- Changing how items are classified in the game's own item table.
- Changing the panel's lifetime, fade, entry cap or top-right position.
- Changing any other HUD text.
- Changing the Archipelago library's protocol handling, connection behavior or stored data (its sender, receiver and flags fields are used as they are).
- Showing quantities. The "x2" suffix is dropped, because every current message is for a single item.

## 4. Users and Personas
- **Local player(s):** one to four people playing on the same machine. They share one Archipelago slot, called the **Gauntlet player** in this spec. They read the panel to learn what they found and what they were sent.
- **Other players:** other slots in the multiworld. They appear only as names inside messages.

## 5. User Experience

### Journey A: the local party collects an item
- **Start:** a local player picks up an item (chest, barrel, runestone, floor pickup and so on) whose location is part of the multiworld.
- **System response:** a message appears at the top of the shared panel, pushing older messages down.
  - If the item belongs to the Gauntlet player: "{Gauntlet player} sent {item} to {Gauntlet player}".
  - If the item belongs to another player: "{Gauntlet player} sent {item} to {that player}".
- **Result:** the message lives for the existing lifetime, then fades out.

### Journey B: the local party is sent an item
- **Start:** the server sends the Gauntlet player an item.
- **System response:** a message appears: "{sending player} sent {item} to {Gauntlet player}". The sending player is the owner of the location where the item was found. It can be the Gauntlet player, for an item of their own world that was not collected by a pickup (for example a level reward).
- **Co-op:** the item may be applied to several local players, but the panel shows one message for it.

### Journey C: someone else's item for someone else
Nothing is shown. This includes any item that is neither collected by a local player nor sent to the Gauntlet player.

### Appearance
- The panel is anchored to the top-right of the screen and is 1/4 of the screen width.
- Each message occupies a fixed block of 2 text lines, so all messages have the same height. A message that needs only one line still occupies the 2-line block.
- Text wraps onto the second line when needed. Text beyond two lines is cut and ends with "...".
- Text is smaller than today (scale 0.30, down from 0.45).
- Only the item name is colored. The rest of the message keeps the current text color.
- The existing translucent backdrop, fade-out and lifetime apply to each message.

| Priority | Item name color |
|-|-|
| Filler | light blue |
| Useful | dark blue |
| Progression | purple |
| Trap | red |

### Edge cases
- A very long item or player name is truncated with "..." after the second line, and the item name still keeps its color on the visible part.
- More messages than the cap (5): the oldest is dropped, as today.
- Messages fade with their text, including the colored item name.
- When two local players collect items at the same moment, both messages appear in the shared panel, newest first.
- An item that was received while the game was closed and is shown after the next start keeps its sender (see FR-014).

## 6. Functional Requirements
- **FR-001** The message format is "{sender} sent {item} to {receiver}".
- **FR-002** When the local party collects an item that belongs to the Gauntlet player, the sender and the receiver are both the Gauntlet player.
- **FR-003** When the local party collects an item that belongs to another player, the sender is the Gauntlet player and the receiver is that player.
- **FR-004** When the server sends the Gauntlet player an item, the sender is the owner of the location where the item was found (as recorded by the library) and the receiver is the Gauntlet player.
- **FR-005** No message is shown for an item that a non-local player finds for a non-local player.
- **FR-006** The item name is drawn in the color for its priority (see the table in section 5).
- **FR-007** Every item has exactly one of the four priorities, chosen by these rules:
  1. An item that belongs to the Gauntlet player (received from the server, or collected from the player's own world) uses the priority in the game's item table.
  2. An item that belongs to another player uses the classification flags the server returned for that location in the scout reply. The flags map to a priority in this order of precedence: trap, then progression, then useful, otherwise filler.
  3. An own-world item whose name is not in the item table is treated like rule 2, using the flags.
- **FR-008** The panel is 1/4 of the screen width, anchored top-right.
- **FR-009** Message text uses scale 0.30.
- **FR-010** Every message occupies a fixed 2-line block. Text wraps within the panel width and is cut with "..." past the second line.
- **FR-011** All local players share one panel. An item applied to several local players produces one message.
- **FR-012** The existing lifetime, fade, 5-message cap and newest-first order are unchanged.
- **FR-013** The panel is never shown outside an Archipelago session.
- **FR-014** The sender of a received item is kept with the item until the message is shown. This includes items that wait in the received-items ledger across a restart. A saved ledger written before this change has no sender for its waiting items. Those load without error and show the fallback sender name.

## 7. Product Behavior
- **Naming:** a player is shown by the alias the server lists for their slot. When the alias is empty, the slot name is shown. The Gauntlet player is the local slot.
- **Fallback name:** when a slot is not in the server's player list, the message shows "Player {slot number}". When no sender is known at all (a waiting item saved before this change), the message shows "Another player".
- **Ordering:** newest message first. The panel's height grows with the number of live messages, each 2 lines tall.
- **No dedupe by content:** two identical items collected in a row produce two messages.
- **Replays:** items the server re-sends after a reconnect and echoes of items the player already collected are already filtered by the received-items ledger. They produce no message, as today.
- **Reversibility:** messages are display-only. They change no game or multiworld state.

## 8. Data Model
Each message conceptually carries: sender name, receiver name, item name, item priority, and remaining lifetime. The log is in memory only and is not saved. It is cleared with the existing clear behavior.

Two existing records gain data:
- **Waiting received item (ledger):** gains the sender's slot. It is saved with the ledger, as an optional field, so older saved ledgers still load.
- **Scouted location assignment (game client):** gains the item's classification flags next to the item name and owner slot it already holds. It is held in memory only.

Player names are not stored in either record. They are read from the library's current player list when the message is created.

## 9. Integrations and Dependencies
- **In-house Archipelago library (GAUNTLETDA-12):** supplies, on the network thread, one item-transfer record per received item (item, location, sender, receiver, flags, position), and scouted-location records (location, item, owner, receiver, flags). It also supplies the player list through a copy of its session snapshot, which is safe to read from the game thread. The game client currently reads only the item id from the transfer record and the item name and receiver slot from the scout record. This work reads the rest. No library change is needed.
- **Pickup path:** when a local player takes a seeded item, the game already knows the item name and the owning slot. It also needs the scouted flags (from the assignment) and the player names.
- **Receive path:** the sender slot from the transfer record travels through the receipt queue and the ledger to the pending item.
- **Game item table:** supplies the priority for Gauntlet's own items.
- **Branch dependency:** the library exists only on branch `feat/custom-archipelago-library`. This work builds on that branch, or on the branch it merges into.

## 10. Technical Architecture
- The change is confined to the HUD receipt log, its two feeders (the pickup path and the receive path), and the data those feeders read: the game client's receipt queue, the received-items ledger and the scouted location assignments.
- The log's entries carry sender, receiver, item name and priority, instead of a single name.
- The drawing step draws the item name in a different color from the rest of the message and lays the message out in a fixed 2-line block of the panel width.
- Per-player panels are replaced by one shared panel and one shared list of messages.
- The receive path currently records one line per recipient. It records one message per received item.
- Name lookup and the flags-to-priority mapping live in one place, shared by both feeders.
- The existing per-player receipt log and its interface stay in place, so the existing tests that use it keep passing (see section 17).

## 11. Technology Recommendations
- **Required:** the existing HUD text painter, canvas and virtual 512 x 384 coordinate space. The in-house Archipelago library as it stands. No new technologies.
- **Recommended:** one function that turns scouted flags into a priority, used by the pickup path only (the receive path uses the item table).

## 12. Security and Privacy
Player names and item names come from the multiworld server. They are display text only. Overlong or unusual text is cut to the panel, and stored names keep a length cap. The only new persisted value is a slot number in the ledger, which holds no personal data.

## 13. Performance and Scalability
The panel holds at most 5 messages and is drawn once per frame. Text wrapping and truncation run for at most 5 messages. Player names come from a copy of the library's snapshot taken when a message is created, not each frame. No measurable cost is expected, and no target is set.

## 14. Reliability and Failure Handling
- If a name or flags are missing, the fallback names in section 7 and rule 3 of FR-007 keep the message readable.
- If the font is not ready when the HUD draws, nothing is drawn, as today.
- A disconnected or never-connected session shows nothing.
- An old ledger file without sender data loads normally.

## 15. Observability
No new logs, metrics or alerts. An existing warning about unknown received items is unchanged.

## 16. Configuration and Environment
No new settings. Panel width, text scale, block height and colors are fixed values in the HUD.

## 17. Implementation Considerations
- The existing item receipt log tests, and the tests that read it through the HUD (the received-item applier, the taken-pickup tests and the party HUD tests), are the API contract. The existing log and its interface stay available and unchanged, and the new shared panel is added beside it. Changing or removing an existing test needs the "I UNDERSTAND — this is a breaking change." confirmation from the developer.
- The existing feeders keep writing to the old per-player log as they do now, so those tests keep passing. The HUD draws the new panel instead of the old log. Removing the old log is a later, separate change that needs the confirmation above.
- The library's tests build sessions with a fake transport. Tests for this work can use the same approach to produce transfer records with a known sender and flags.
- The pending-item record is persisted with the received-items ledger. Adding the sender slot to it, as an optional field, keeps older saved records loadable.
- Some existing tests may assert the old panel width, text scale, gap and margin values. Any such assertion would be affected and must be flagged before it is touched.
- Both feeders must be updated together, so no path keeps showing the old name-only line.
- The docs under `docs/` do not describe the receipt log. Nothing there needs updating beyond a changelog entry, if the project's convention calls for one.

## 18. Acceptance Criteria
- [ ] A message reads "{sender} sent {item} to {receiver}".
- [ ] Collecting an item that belongs to the Gauntlet player shows the Gauntlet player as both sender and receiver.
- [ ] Collecting an item that belongs to another player shows the Gauntlet player as sender and the other player as receiver.
- [ ] Receiving an item shows the owner of the location where it was found as sender and the Gauntlet player as receiver.
- [ ] Receiving an item whose location belongs to the Gauntlet player shows the Gauntlet player as sender.
- [ ] No message appears for an item a non-local player finds for a non-local player.
- [ ] The item name is light blue for Filler, dark blue for Useful, purple for Progression and red for Trap, and the rest of the message keeps the normal color.
- [ ] An item that belongs to another player is colored from the scouted flags: a trap flag gives Trap, otherwise a progression flag gives Progression, otherwise a useful flag gives Useful, otherwise Filler.
- [ ] An item that belongs to the Gauntlet player is colored from the game's item table.
- [ ] The panel is 1/4 of the screen width and anchored top-right.
- [ ] Message text uses scale 0.30.
- [ ] A short message and a long message occupy the same height.
- [ ] A message longer than two lines is cut with "..." at the end of the second line.
- [ ] With multiple local players there is one panel, and an item applied to all of them produces one message.
- [ ] The lifetime, fade, 5-message cap and newest-first order are unchanged, and the colored item name fades with the text.
- [ ] A vanilla session shows no panel.
- [ ] A slot missing from the player list shows as "Player {slot number}".
- [ ] A waiting item saved in a ledger without a sender loads and shows "Another player" as sender.
- [ ] A waiting item saved with a sender keeps that sender after the ledger is saved and loaded again.
- [ ] A replayed or echoed item produces no message.

## 19. Requirements Traceability

| Requirement | Origin |
|-|-|
| FR-001 to FR-004 | Work item text and user answer 1 (sender and receiver are the Gauntlet player) |
| FR-005 | User answer 2 |
| FR-006, FR-007 | Work item colors, user answer 3 (always one of four priorities), confirmed decision on flags for other players' items |
| FR-008, FR-010 | Work item (1/4 width), user answer 4 (uniform height, wrap), confirmed 2-line decision |
| FR-009 | Confirmed decision: scale 0.30 |
| FR-011 | Confirmed decision: co-op shares one panel |
| FR-012, FR-013 | Existing behavior of the receipt log, kept |
| FR-014 | Persistence of the received-items ledger across restarts (existing behavior) |
| Sender, receiver and flags data | GAUNTLETDA-12 library (item transfer and scouted location records) |

## 20. Decisions and Assumptions

### Confirmed decisions
- Priority of another player's item comes from the classification the server provides, mapped to the four priorities.
- Each message is a fixed 2-line block, wrapped and then cut with "...".
- Text scale is 0.30.
- Local co-op shares one panel.
- The Gauntlet player is the local player, and is both sender and receiver for their own items.
- The data comes from the in-house Archipelago library that replaced APCpp.

### Assumptions
| Assumption | If wrong |
|-|-|
| Lifetime, fade, cap of 5 and top-right position stay as they are | The extra values need a decision before planning |
| The "x2" quantity suffix is dropped | Quantity display must be designed alongside the 2-line block |
| A player is shown by alias, falling back to slot name, then "Player {slot number}" | Only the naming rule changes |
| A waiting item with no saved sender shows "Another player" | Only the fallback wording changes |
| Flags map to a priority with trap first, then progression, then useful, otherwise filler | Items with several flags (for example progression and useful together) could take another color |
| Only the item name is colored. The rest of the text stays in the current color | The color scheme needs a new decision |
| Exact shades are chosen to stay readable on the translucent backdrop, especially dark blue | Shades are adjusted after a visual check |
| 1/4 of the width means 1/4 of the 512-pixel virtual canvas width | Layout must be revisited for other aspect handling |
| The library's transfer record names the owner of the location as the sender, as its spec states (FR-031) | Sender names in received messages would be wrong and the library would need a fix |

## 21. Open Questions
There are no known open questions.
