# Spec: Archipelago-Owned Mirror Shards in Every Archipelago Session

**Version:** 1.3 (requester changes applied — supersedes 1.0, 1.1 and 1.2)
**Date:** 2026-11-25
**Source intent:** `Doc/11-25-2026_archipelago-owned-mirror-shards/intent.md`
**Supersedes (shard family only):** `Doc/10-31-2026_archipelago-progression-items-locations/Spec.md` FR-013 and its intent's "option off → identical to current game"; `Doc/11-3-2026_mirror-shard-randomizer-locations/Spec.md` D5/FR-010 as they apply to shard *behavior*. Item IDs, location IDs, names, ID blocks and export formats from those documents stay valid and unchanged.
**Type:** Behavior change inside an existing feature, plus one save-file field. No new screens, no new protocol message.
**Review status:** v1.0 adversarially reviewed (2 critical / 5 high / 10 medium / 6 low); all resolved (§21). Requester decisions in m00212 and m00234 close every clarification. Breaking-test sign-off **granted** (§19). No open questions above Low impact.

---

## 1. Overview

Today the mirror-shard family has two independent sources of truth: the Archipelago session's owned shard items (`ProgressionAccess::shardMask`, `src/engine/archipelago/ProgressionState.h:13-27`) and each character's own shard bits (`Relics::shards`, `src/game/characters/Relics.h:31`). Which one answers is decided by the `shard_item_randomization` slot option. With the option off, shards the server grants are recorded (`ProgressionState::addItem`, `ProgressionState.cpp:48-64`) and displayed (`ReceivedLedger.cpp:26,36`) but no reader consults them, so they do nothing.

This spec makes the Archipelago session the owner of mirror-shard state for the whole session, and makes the **seed** — the `valid_locations` slot-data package the client already stores (`ArchipelagoClient.cpp:394-403,421`) — decide how each shard is earned:

- The seed lists that realm's mirror-shard location as valid → defeating the realm's boss reports the location check; the shard is held when the server's item arrives.
- The seed does not list it → defeating the realm's boss grants the game's **default** mirror shard for that realm into the same session state; nothing is reported.

The slot option is still received and still logged, and no longer steers any decision. Archipelago saves are tagged and cannot be opened in another game mode, so holding Archipelago shards in a save never leaks into normal play.

## 2. Goals & Success Criteria

| # | Goal | Success criterion |
|---|---|---|
| G1 | Server-granted shards always count | Every Mirror Shard item (1084–1093) received in an Archipelago session changes what the game answers for that realm, with any option value. |
| G2 | The seed decides, not the option | A valid shard location is reported on boss defeat with the option off, missing, false or malformed. |
| G3 | Realms the seed does not offer still work | A realm whose shard location the seed does not offer awards the default shard on boss defeat; no check is reported. |
| G4 | One owner of shard state | No reader in an Archipelago session answers from a character's own shard bits. |
| G5 | No regression outside Archipelago | Non-Archipelago play is unchanged, including for a character that was previously played in an Archipelago session. |
| G6 | No orphaned or lost shard | A seed-valid shard location is always eventually reported by defeating that boss, even if the boss fell during a connection outage; a realm the seed does not offer always yields its default shard; no condition can leave the player unable to earn a shard. |
| G7 | Archipelago progress stays in Archipelago | A save carrying Archipelago shards cannot be loaded in Local or Netplay play, and vice versa. |

## 3. Non-Goals

- The Archipelago **world/server side**: option definitions, the item pool, and which locations a seed declares valid. The requester owns that side; the standing expectation is that the server always publishes `valid_locations`.
- Realm-unlock and level-unlock families — their options keep gating their own behavior unchanged.
- Any mode other than Archipelago mode (normal single-player, netplay, non-AP play).
- Item IDs, location IDs, names, ID blocks, export formats, the ceremony's visual presentation. All ten shard items and all ten shard locations stay in the pool.
- Persisting Archipelago shard progress across connections, or across seeds.

## 4. Users & Personas

- **Archipelago player (single player or local co-op party)** — expects the receipt overlay to match the shards they hold and shard-gated realms to open from what they hold.
- **Archipelago world author** — controls placement through the seed's valid locations; must be able to place shard items anywhere without the game silently ignoring them.
- **Developer / support** — reads the log to tell whether a shard came from the server, from a default award, or was deferred by an outage.

## 5. UX & Product Behavior

No new screens. Shards surface through the existing views: the tower window ceremony, party HUD, inventory panel, rune meter, Sumner hints, the console status line, and the item-receipt overlay.

**Flow A — seed offers the realm's shard location (any option value).**
Player defeats the realm boss → the realm's mirror-shard location check is reported (deduped per seed+slot) → the server sends `Mirror Shard - <Realm>` → the receipt overlay shows it → the shard is held at once: shard-gated portals update live if the player is in the tower, and on the next tower return the window ceremony plays once for that shard.

**Flow B — seed does not offer the realm's shard location.**
Player defeats the realm boss → nothing is reported → the game's default mirror shard for that realm is held immediately (same state as Flow A) → portals and views respond as in Flow A; the ceremony plays once on the next tower return.

**Flow C — server grants a shard the game never expected.**
A Mirror Shard arrives for a realm whose boss was never defeated, or whose location is not valid → held and visible exactly as in Flow A. No location is reported retroactively.

**Flow D — boss falls during a connection outage at a location the seed does offer.**
Nothing is reported at that moment and nothing is awarded; the defeat is held pending and logged. When the connection is Ready again, the location is reported and the shard arrives as in Flow A.

**Flow E — no shard data yet.**
At the connection screen, no shard reads as held and Temple, Underworld and Battlefield portals stay shut. They respond as soon as the server's replay or a default award fills the state — no scene reload required if the player is already in the tower.

**Flow F — an Archipelago save in another mode, and back.**
A character slot written by an Archipelago game is marked as an Archipelago save and cannot be chosen from Local or Netplay; a normal slot cannot be chosen by an Archipelago game. The player sees why (the slot is marked and the attempt is refused with a message), so Archipelago shards never appear in a non-Archipelago game.

## 6. Functional Requirements

### Ownership & reads

- **FR-001** In an Archipelago-mode session, every reader of "does the party hold the shard for tower order *o*?" answers from the session shard set. Readers in scope: `TowerAccess::worldOpen` (`src/game/level/TowerAccess.cpp:96-98`), `ProgressionView::{shardsSeen,shardSeen,relicsSeen}` (`src/game/players/ProgressionView.cpp:12-49`), `InventoryPanel.cpp:108`, `PartyHud.cpp:249`, `RuneMeter.cpp:25`, `SumnerHints.cpp:72`, and the console status line (`src/game/console/ConsoleCommands.cpp:1145`, `std::popcount(relics.shards)`).
  - `TowerCompletion::pending` (`src/game/tower/TowerCompletion.cpp:7-58`) needs **no** change: it consumes the `relicsSeen()`-masked collection built at `src/game/tower/TowerRelics.cpp:142-150`.
  - `Scenario.cpp:108,131` validates scenario definition data, not live shard state — out of scope.
- **FR-002** "Is this an Archipelago session" is an explicit flag on the progression snapshot, not an option value. It is stamped by `ArchipelagoClient::progression()` (`src/engine/archipelago/ArchipelagoClient.cpp:1169-1175`) from the existing `m_archipelagoModeSelected` flag (set by `TitleScene.cpp:71-74`); it is **not** stored in `ProgressionState`, so `ProgressionState::reset()` (`ProgressionState.cpp:76-84`) cannot clear it and it stays true across a connection outage. Outside an Archipelago session `progression()` keeps returning a default-constructed snapshot, so every existing fallback keeps working.
- **FR-003** The `shard_item_randomization` slot value is received, stored, and logged, and must not gate any shard read, write, location report, or award. Its absence, a non-boolean value, or a malformed payload changes no behavior.
- **FR-004** A character's locally stored shard bits (`Relics::shards`, `pendingShards`) have no effect on any shard answer in an Archipelago session and are never merged into the session set.
- **FR-005** In an Archipelago session, a held shard is mirrored into every not-`departed` party member's save bits (`Relics::addShard`) so the existing ceremony ledger keeps working — the behavior `ProgressionView::addOwnedShards` (`src/game/players/ProgressionView.cpp:35-49`) performs today when the option is on, minus the option check. The mirror is idempotent and never re-awards a shard a character already holds.
- **FR-006** The console `unlockTower` debug command (`src/game/console/ConsoleCommands.cpp:1171-1179`) must route shard grants through the session set in an Archipelago session instead of `Relics::addShard` directly.

### Earning

- **FR-007** All ten shard locations (tower orders 1–10) are in the randomization pool. When the boss of a realm with tower order *o* ∈ [1,10] falls:
  - `isValidLocation(shardLocationId(o))` **and** `connectState() == Ready` → report the location check (deduped per seed+slot, once per boss event);
  - `isValidLocation(shardLocationId(o))` and **not** Ready → record *o* in the pending set; award nothing and report nothing (FR-008);
  - the location is not valid in the seed's list → grant the default shard for *o* to the session set and log it; no location is reported.
  No other state is consulted: the seed's stored list is the only authority, and "not in the list" is the single fallback.
- **FR-008** The pending set is drained on the game thread by the existing per-frame client pump (`ArchipelagoClient::updateDebugInfo()`, called from `src/game/app/Gauntlet.cpp:281`), not by `PlayScene::refreshProgression` (which early-returns when `revision` is unchanged, `src/game/scenes/PlaySceneRelics.cpp:74-79`). When the connection is Ready again, every pending order is reported within one frame of that condition being observed.
- **FR-009** Pending orders survive a connection outage and are cleared only where the session state is cleared (FR-014).
- **FR-010** Orders outside [1,10] — the tower (`LevelRef::orderOf` → 0, `src/game/level/LevelCatalog.cpp:48-54`) and the Battlefield (→ 11) — get neither a location report nor a default award.
- **FR-011** A default award is granted **once per boss defeat event**, party-wide, independent of any player's life state — not once per standing player as vanilla does (`src/game/bosses/BossSequence.cpp:259-261`).
- **FR-012** Awards are idempotent: granting an order already held changes nothing and does not bump `revision`.
- **FR-013** Any Mirror Shard item id in the half-open range **[1084, 1094)** (`inBlock(itemId, kShardItemBase, kShardItemCount)`, `ProgressionState.cpp:47-52`; 1094 is `kRealmItemBase`) the server grants is recorded in the session set immediately, regardless of the option, of whether that realm's location is valid, and of whether the boss was ever defeated. Ids outside the block are ignored.

### Session lifecycle

- **FR-014** The session shard set and the pending set are cleared where the session is cleared today: `onItemClear()` (`ArchipelagoClient.cpp:915-943`, fired by APCpp at the top of the **Connected** handler, `external/APCpp/Archipelago.cpp:789`) → `ProgressionState::reset()`, which also drops the option flags, and `clearAssignments()` (:386-392) → `storeValidLocations({}, false)`. They are **not** cleared at the moment the socket drops: during an outage the last-known set and the last-known location list remain in effect until the next Connected packet.
- **FR-015** Server-granted shards return by themselves after a reconnect (`ReceivedItems` index-0 replay → `onItemReceived`, `ArchipelagoClient.cpp:946-961`). Default awards are not persisted in session state and do not survive a reconnect or a new seed; the save mirror (FR-005) is not re-read into the session set (FR-004).
- **FR-016** Before any shard is known in an Archipelago session, the set reads empty and the shard-gated worlds are shut: Temple needs orders 1–8 (`TowerAccess::kTempleShards` 0x1FE), Underworld 1–9 (0x3FE), Battlefield 1–10 (0x7FE) — `src/game/level/TowerAccess.h:49-51`.
- **FR-017** A shard that becomes held while the player is inside a level takes effect on the next return to the tower (its ceremony plays once); a shard held while the player is in the tower takes effect without a scene reload (portal reopen, route reveal, HUD refresh) — the existing `PlayScene::refreshProgression` path (`PlaySceneRelics.cpp:74-101`).

### Ceremony

- **FR-018** The ceremony ledger stays in the save exactly as it works today: `Relics::addShard` sets `pendingShards` for orders 1–9 (`src/game/characters/Relics.cpp:39-48`), `TowerRelics::acknowledge` clears the pending bit on completion, and the Temple bit-9 clear at `PlaySceneRelics.cpp:39` is unchanged.
- **FR-019** Ceremony coverage is unchanged from today's rules and must be stated, not assumed: window glass plays for orders **1–8** only (`src/game/tower/TowerRelics.cpp:163`); order **9** (Temple) produces no glass but completes the Underworld route through the pending bit (`src/game/tower/TowerCompletion.cpp:30`); order **10** (Underworld) produces no ceremony at all.
- **FR-020** Ceremony collection keeps today's participant rule — every player not `departed` (`PlaySceneRelics.cpp:65-72`), which includes fallen-but-not-departed players — while the award itself is party-wide per FR-011.

### Save tagging & mode isolation

- **FR-021** `CharacterSave` gains an `archipelago` flag, written by `toJson()` and read by `fromJson()` (`src/game/characters/CharacterSave.cpp:309`), defaulting to false for existing saves (no version bump; `kSaveFormatVersion` stays 1). It is set true when the save is written during an Archipelago session — every write path: manual save (`saveParty`, `src/game/characters/Party.cpp:8`), auto-save (`src/game/characters/AutoSave.cpp:6`), and the in-game save menu (`src/game/menu/SaveMenu.cpp:18`).
- **FR-022** `SaveSlotInfo` (`src/game/characters/CharacterSave.h:60-66`) carries the flag so the slot listing (`SaveSlots::refresh`, `CharacterSave.cpp:409-433`) can mark Archipelago slots in character select (`src/game/scenes/SelectLane.cpp:277-279`).
- **FR-023** Loading is refused on a mode mismatch, in both directions: an Archipelago game cannot load a slot whose flag is false, and a Local or Netplay game cannot load a slot whose flag is true. The refusal is enforced at the load path (`SaveSlots::load`, `CharacterSave.cpp:473-484`) and surfaced to the player as a message rather than a silent failure.
- **FR-024** Non-Archipelago saves are otherwise unchanged: the load-time clamp `pendingShards &= shards` (`CharacterSave.cpp:103-105`) and the netplay validator (`src/game/netplay/CharacterProfile.cpp:128`) keep operating exactly as today.

### Unchanged

- **FR-025** Outside Archipelago mode, mirror-shard awarding and reading is unchanged (`BossSequence.cpp:259-261` awards per standing player; readers use `Relics::shards`).
- **FR-026** `realm_unlock_items` and `level_unlock_items` keep their current option-gated behavior, with their options on, off, or absent. *(Superseded by GAUNTLETDA-11: the client no longer reads these options; an Archipelago session always gates on the unlock items.)* Their masks and flags are cleared and re-applied by the same Connected-packet reset as today; this spec changes nothing for them.
- **FR-027** Item ids, location ids, names, the shard location table, and the generators are unchanged: all ten shard items (1084–1093) and all ten shard locations (25508–25517) stay in the pool (`tools/archipelago/gen_archipelago_items.py:255`, `tools/archipelago/gen_archipelago_locations.py:241-250`).

## 7. Data & State Model

**Session shard set (authoritative in Archipelago mode)** — `ProgressionAccess::shardMask : uint16_t`, bit *o* (1–10) = tower order *o* held. Cleared per (re)connection; refilled by replay; written by server grants (`addItem`) and default awards (new `grantShard`).

| Order | Realm | Item id | Location id | Needed by |
|---|---|---|---|---|
| 1 | Town | 1084 | 25508 | Temple, Underworld, Battlefield |
| 2 | Mountain | 1085 | 25509 | ″ |
| 3 | Castle | 1086 | 25510 | ″ |
| 4 | Sky | 1087 | 25511 | ″ |
| 5 | Forest | 1088 | 25512 | ″ |
| 6 | Desert | 1089 | 25513 | ″ |
| 7 | Ice | 1090 | 25514 | ″ |
| 8 | Dream | 1091 | 25515 | ″ |
| 9 | Temple | 1092 | 25516 | Underworld, Battlefield |
| 10 | Underworld | 1093 | 25517 | Battlefield |
| 11 | Battlefield | — | — | none (Garm wants all 13 runestones) |

**New state**

| Field | Where | Purpose |
|---|---|---|
| `ProgressionAccess::active : bool` | stamped at read time by `ArchipelagoClient::progression()` (FR-002) | the readers' switch; replaces `shards` |
| `ProgressionState::grantShard(int32_t order) -> bool` | `ProgressionState` | sets bit *order* for order ∈ [1,10]; returns whether it changed; bumps `revision` on change only |
| `ArchipelagoClient::m_pendingShardOrders : std::atomic<uint16_t>` | client | orders deferred by FR-007 (valid location, connection not Ready); written on the game thread, cleared on the network thread — same pattern as `m_scoutsRequested` (`ArchipelagoClient.h:578`) |
| `CharacterSave::archipelago : bool` | save JSON (FR-021) | mode isolation of save slots |
| `SaveSlotInfo::archipelago : bool` | slot listing (FR-022) | marking and refusing slots in character select |

`ProgressionAccess` is 24 bytes today and absorbs `active` in padding — no measurable read cost (§12).

**Character saves** — `Relics::shards` / `pendingShards` remain the ceremony ledger and are mirrored from the session in AP mode (FR-005, FR-018). They are never *read* for answers in AP mode (FR-004).

**Migration:** no version bump. Existing saves decode with `archipelago = false`. No protocol or export format change.

## 8. Integrations & Dependencies

- **Archipelago protocol (unchanged):** slot data `shard_item_randomization` and `valid_locations` (`kValidLocationsKey`, `ArchipelagoClient.h:374`; registered `ArchipelagoClient.cpp:307-308`; parsed by `parseValidLocations` :85, which accepts an object **or** a bare id array), `LocationInfo`/scouts, `LocationCheck`, item receive (`onItemReceived` :946), Connected-packet reset (`onItemClear` :915).
- **APCpp ordering relied on (verified):** the **Connected** handler applies every slot-data callback (`external/APCpp/Archipelago.cpp:819-839`) before it requests data packages (:855-862), and `auth` — which maps to `ConnectState::Ready` through `AP_ConnectionStatus::Authenticated` (`ArchipelagoClient.cpp:466`, `Archipelago.cpp:535-541`) — is set only inside `getDataPkgRequest` on the Sync path (:1175). So **Ready implies the location list is already stored**; there is no Ready-but-unknown window. Gameplay additionally cannot start before Ready (`TitleScene::archipelagoHold`, `TitleScene.cpp:440-447`).
- **APCpp behavior relied on for outages:** a socket drop sets `auth = false` (`Archipelago.cpp:171,265,1054`) but does not clear the client's stored location list or shard set; both are cleared only by the next Connected packet (:789, `clearAssignments` `ArchipelagoClient.cpp:386-392`).
- **Existing client helpers reused:** `isValidLocation()` (`ArchipelagoClient.cpp:421`), `shardLocationId()` (`ProgressionItems.h:75`), `detectLocation` (:1177) + `checkLocation` (:503-518, which already gates on `Ready` and `isValidLocation`), `CheckedLocations` dedupe.
- **Dedupe scope:** `CheckedLocations` is tagged with seed+slot and **persisted** next to the saves (`src/engine/archipelago/CheckedLocations.h:11-16`; loaded `src/game/app/Gauntlet.cpp:287`, written `:1343`; re-bound by `bindCheckedSession` `ArchipelagoClient.cpp:897`). So "already reported" is durable across sessions of the same seed+slot, not per connection.
- **Game call sites touched:** `src/game/bosses/BossSequence.cpp:251-268`, `src/game/players/ProgressionView.cpp:12-49`, `src/game/level/TowerAccess.cpp:96-98`, `src/game/scenes/PlaySceneRelics.cpp:18-101,159`, `src/game/hud/{InventoryPanel,PartyHud,RuneMeter}.cpp`, `src/game/tower/SumnerHints.cpp:72`, `src/game/console/ConsoleCommands.cpp:1145,1171-1179`, `src/game/characters/{CharacterSave.h,CharacterSave.cpp,Party.cpp,AutoSave.cpp}`, `src/game/scenes/SelectLane.cpp`, `src/engine/archipelago/{ProgressionState.h,ProgressionState.cpp,ArchipelagoClient.h,ArchipelagoClient.cpp}`.
- **No dependency on** the world-side generator — it already emits all ten items and locations unconditionally, and stays that way (FR-027).

## 9. Technical Architecture

```
BossSequence::fallen ──► ArchipelagoClient::notifyShardEarned(order)   [single decision point]
                              │
              isValidLocation(shardLocationId(order))?
                    yes │                             no │
        connectState()==Ready?                     ProgressionState::grantShard(order)
        yes │              no │                          (+ log; no report)
   checkLocation(id)   m_pendingShardOrders |= bit(order)
   (deduped per seed+slot)   (+ log; nothing awarded)
                              │
                              └── drain: updateDebugInfo() (game thread, Gauntlet.cpp:281) when Ready

server item 1084..1093 ─ onItemReceived ─┐
                                         ▼
                     ProgressionState.shardMask (session set)
                              │
        ├─► ProgressionView::addOwnedShards ──► Relics::addShard (save mirror, ceremony ledger)
        ├─► TowerAccess::worldOpen            ├─► ProgressionView::relicsSeen → TowerRelics / TowerCompletion
        ├─► InventoryPanel / PartyHud / RuneMeter / SumnerHints / ConsoleCommands status
        └─► PlayScene::refreshProgression (live portal reopen, no scene reload)

CharacterSave.archipelago ──► SaveSlots::load refuses a mode mismatch ──► SelectLane marks the slot
```

The earning decision lives entirely inside `ArchipelagoClient::notifyShardEarned`, so `BossSequence` keeps one call site and stays unaware of AP rules. Readers keep their current shape; only their switch changes from `items.shards` to `items.active`. `TowerCompletion` is not a switch site — it consumes the masked collection.

**Threading:** `ProgressionState` stays mutex-guarded; readers keep taking a `ProgressionAccess` copy. `m_pendingShardOrders` is one `std::atomic<uint16_t>` because it is written on the game thread and cleared on the network thread. The drain runs only on the game thread.

## 10. Technology Recommendations

- Stay in the existing C++ standard and existing `std::mutex`/`std::atomic` patterns; the only new synchronization is one `std::atomic<uint16_t>` mirroring `m_scoutsRequested`.
- Keep the pending set as a bit mask over orders 1–10 — fixed domain, no allocation on the game thread, and it composes with the existing `shardMask` masks (`TowerAccess::kTempleShards` etc.).
- Keep the option value in its existing storage (`optionHandler` table, `ArchipelagoClient.cpp:1088-1104`; `applyOption` :996-1009) so the log line and any future settings display keep working.
- Add the save flag as a plain JSON boolean with a false default rather than bumping `kSaveFormatVersion` (`CharacterSave.cpp:29`) — old saves stay readable and new saves are readable by older builds.
- Extend the existing doctest suites rather than adding a harness. Existing hooks cover the whole path: `ingestValidLocationsForTest` (`ArchipelagoClient.h:543`), `ingestItemReceivedForTest` (:552), `ingestItemClearForTest` (:546), `ingestSlotOptionForTest` (:549), `setConnectStateForTest` (:535), `setSendObserverForTest` (:565), `resetSessionForTest` (:354).

## 11. Security & Privacy

No new data collection, no new network calls, and no change to authentication or token handling. One new save-file field (a boolean mode tag) — no PII, no cross-mode data flow; the tag exists to *prevent* Archipelago state from reaching other modes.

## 12. Performance

- Shard reads stay one mutex acquisition plus a ~24-byte copy per call site — the current cost; no reader is added, only re-switched.
- `grantShard` is O(1); the pending drain is O(10) worst case, once per frame at most, and a no-op when the pending mask is empty.
- Save tagging adds one boolean to an existing JSON round-trip; the slot listing already parses every save file during `refresh()`.
- No per-frame allocation, no new polling loop (the drain rides the existing `updateDebugInfo` pump), no change to scout traffic.

## 13. Reliability & Failure Handling

| # | Condition | Required behavior |
|---|---|---|
| R1 | `valid_locations` absent, empty or malformed | `storeValidLocations({}, false)` (`ArchipelagoClient.cpp:977,981`) leaves the stored list empty, so every shard location reads not-valid and every boss defeat awards the default shard. Nothing is reported and **no shard can be locked out**. Existing warning kept. |
| R2 | Boss defeated while not Ready at a seed-valid location | Deferred (FR-007) and reported when Ready returns (FR-008). Never silently dropped — `checkLocation`'s early return at `:503-506` must not be the deciding path. |
| R3 | Boss defeated while not Ready at a location the seed does not offer | Default award granted immediately; the stored list survives the drop (§8), so the answer is still correct mid-outage. |
| R4 | Connection drops mid-session | Nothing is cleared at drop time (FR-014): the shard set, the stored location list and the pending set survive; shard-gated worlds stay as they are. On the next Connected packet everything is wiped and refilled by replay. |
| R5 | Reconnect replay window | Between the Connected wipe (`onItemClear`) and the `ReceivedItems` replay the set is briefly empty while the player is mid-game; shard-gated portals may visibly close and must reopen on their own when the replay lands (FR-017), with no reload, no crash and no lost state. |
| R6 | Server grants a shard twice | Idempotent (FR-012). |
| R7 | Server grants an out-of-range id | Ignored by `addItem`'s block check (FR-013). |
| R8 | Boss defeated twice in one session | Second defeat reports nothing new (durable seed+slot dedupe) and re-awards nothing (FR-012) — unless the session set was wiped by a reconnect, in which case a seed-valid location is still suppressed by the durable dedupe and a non-valid realm must be re-earned (FR-015). |
| R9 | Seed lists a shard location valid but the realm is unreachable | The game still reports it on boss defeat; making it reachable is the world side's job. The game must add no gating that makes a valid location unreportable (FR-007). |
| R10 | Ceremony interrupted mid-play | Existing `pendingCeremonies` handling unchanged; the save's pending bit is cleared only on completion, so an interrupted shard stays pending and replays — including across a save-and-quit (`CharacterSave.cpp:103-105`). |
| R11 | Receipt overlay after reconnect | APCpp suppresses replayed receipt notifications (`external/APCpp/Archipelago.cpp:843-845,1018`) and receipts are re-armed by `bindCheckedSession` inside `pollScouts` (`ArchipelagoClient.cpp:897,927`): shard **state** is guaranteed to return, the receipt overlay is not. Flow A's receipt promise applies to live grants. |
| R12 | Save slot mode mismatch | Refused at load with a message (FR-023); the slot is marked in the listing (FR-022) so the player is not sent hunting. A corrupt or flag-less save reads as non-Archipelago, matching the default. |

## 14. Observability

Log lines (info unless noted), prefixed `Archipelago: ` to match existing style:

- Slot value (existing, reworded), from `applyOption` (`ArchipelagoClient.cpp:996-1009`): `Slot option 'shard_item_randomization' is on|off (informational only; shard behavior no longer depends on it)`. Malformed payload keeps its existing warning (:1003).
- Report: `Mirror shard for <Realm> reported at location <id>`.
- Default award: `Mirror shard for <Realm> granted by default (location <id> not offered by the seed)`.
- Deferral: `Mirror shard for <Realm> deferred (connection not ready)`.
- Resolution: `Resolved <n> deferred mirror shard(s)`.
- Session reset: `Mirror shard state cleared for a new session (<n> held, <m> pending dropped)`.
- Save mismatch (warning): `Save slot <n> is an Archipelago save; not loadable in this mode` and the converse.

No metrics or dashboards; the log is the diagnostic surface, consistent with the rest of the client.

## 15. Configuration

- No new game setting, config key, or CLI flag.
- Slot data consumed: `shard_item_randomization` (informational only), `valid_locations` (load-bearing for shards; a custom key invented by this repo, so the world must publish it — and the client degrades safely per R1 if it does not).
- No change to `world.json`, level data, or the Archipelago export files.

## 16. Implementation Considerations

- **The `active` flag is the crux.** Stamping it in `progression()` keeps every non-AP fallback intact (FR-002, FR-025) and keeps realm/level unlock behavior unaffected during an outage.
- **No location-state machine.** Because Ready implies the location list is already stored (§8), the decision at boss defeat is a single `isValidLocation` lookup, and the only deferral is "valid but not Ready". The fallback branch (not valid → default award) can never lock a shard, which is what made the v1.1 state machine and its timer unnecessary.
- **`TowerAccess::m_shards`** is pooled from character saves (`TowerAccess.cpp:59`); in AP mode it must be bypassed, not merged, or save bits leak back through a second path.
- **`BossSequence.cpp:259-261`**: the `!shardsFromItems` condition becomes "not an AP session", so AP awards go through the client (party-wide) instead of per-player save writes.
- **Order domain:** `LevelRef::orderOf` (`src/game/level/LevelCatalog.cpp:48-54`) returns 0 for the tower and 11 for the Battlefield; both must be no-ops (FR-010).
- **Drain placement matters:** `PlayScene::refreshProgression` early-returns on an unchanged `revision` (`PlaySceneRelics.cpp:74-79`). Use `updateDebugInfo()` (FR-008).
- **Thread ownership:** `storeValidLocations` and `onItemClear` run on the network thread (`ArchipelagoClient.cpp:924,977,981`); only the game-thread drain may touch game state, hence the atomic pending mask.
- **Save flag must be written on every AP write path** — manual save (`Party.cpp:8`), auto-save (`AutoSave.cpp:6`), and the in-game save menu (`SaveMenu.cpp:18`) — or a slot can be written untagged and later loaded by a normal game.
- **Breaking tests:** five existing tests assert the removed behavior; sign-off is recorded in §19.

## 17. Acceptance Criteria (testable)

| AC | Scenario | Expected |
|---|---|---|
| AC-01 | Option off/absent/false/malformed; `valid_locations` includes 25510; Ready; Castle (order 3) boss falls | Location 25510 reported once; no default award; item 1086 arrival sets shardMask bit 3 |
| AC-02 | Same as AC-01 with the option on | Identical outcome (option is not an input) |
| AC-03 | Server grants 1084–1087 with the option off | shardMask bits 1–4 set; HUD, inventory panel, rune meter, Sumner hints and the console status line reflect them |
| AC-04 | `valid_locations` received without 25512; Forest boss falls | shardMask bit 5 set by default award; no LocationCheck sent for 25512 |
| AC-05 | Held orders 1–8 (either source) | Temple portal open; 1–9 → Underworld; 1–10 → Battlefield |
| AC-06 | AP session, no seed data yet | shardMask 0; Temple/Underworld/Battlefield shut; open after replay |
| AC-07 | Reconnect after server grants + a default award | Server-granted orders held again after replay; the default-only order not held until re-earned |
| AC-08 | Save has `Relics::shards` bits set, session set empty | Every reader answers "not held" |
| AC-09 | Parameterized test over option values {absent, true, false, `"notabool"`} | Reader outputs, awards and reports identical in all four; the option log line present in each |
| AC-10 | Save written during an AP session, then the same slot offered to a Local game and a Netplay game | Both loads refused with a message; the slot is marked in the listing |
| AC-10b | Save written in a Local game, then offered to an AP game | Load refused with a message |
| AC-10c | Pre-existing save with no `archipelago` field | Decodes as non-Archipelago; loads normally in Local/Netplay |
| AC-11 | Shard granted mid-level | Ceremony plays once on next tower entry; mid-tower grant reopens portals with no scene reload |
| AC-12 | Realm/level unlock options on, off, absent | Behavior unchanged from current tests |
| AC-13 | Boss falls while `connectState() != Ready` with the location valid; Ready returns later | Nothing at defeat; the location is reported within one frame of Ready returning; no default award |
| AC-14 | Boss falls while not Ready with the location **not** valid | Default award granted immediately; no report |
| AC-15 | Tower (order 0) or Battlefield (order 11) boss falls | No report, no award, no crash |
| AC-16 | Temple (order 9) and Underworld (order 10) bosses fall with their locations valid | Reported like any other realm (25516 / 25517); with them absent, default award granted; order 9 still completes the Underworld route and order 10 has no ceremony (FR-019) |
| AC-17 | `valid_locations` absent, empty or malformed; every boss falls in turn | Every order gets a default award; no LocationCheck is ever sent; no shard is locked out |
| AC-18 | Pending set across a Connected wipe | Empty after the wipe; a deferred order is not double-reported (durable seed+slot dedupe) |
| AC-19 | Reconnect: Connected wipe then replay | Portals may close briefly and reopen with no reload |
| AC-20 | Ceremony interrupted before completion | The save's pending bit stays set and the ceremony replays on the next tower entry, including after save-and-quit |
| AC-21 | Console `unlockTower` in an AP session | Shard grants land in the session set (and are mirrored to saves by FR-005), not written directly as character-only awards |
| AC-22 | Held shards mirrored to saves | Every not-`departed` party member's `Relics::shards` gains the held bits, idempotently, and `pendingShards` drives exactly one ceremony per shard |

## 18. Traceability

| Intent criterion | FRs | ACs |
|---|---|---|
| Valid location reported with option off/missing/malformed | FR-003, FR-007 | AC-01, AC-02, AC-09 |
| Server-granted shard held and visible | FR-013, FR-001 | AC-03, AC-08 |
| Non-valid location awards default, reports nothing | FR-007, FR-011 | AC-04, AC-14, AC-17 |
| Shard-gated realms open from held shards | FR-001, FR-016 | AC-05 |
| No seed data → nothing held | FR-002, FR-016 | AC-06 |
| Reconnection semantics | FR-014, FR-015 | AC-07, AC-19 |
| Local save bits ignored in AP mode | FR-004, FR-005 | AC-08, AC-22 |
| Option logged, not used | FR-003 | AC-09 |
| Non-AP play unchanged | FR-024, FR-025 | AC-10, AC-10b, AC-10c |
| Mid-level vs mid-tower timing | FR-017, FR-018 | AC-11, AC-20 |
| Realm/level unlocks unchanged | FR-026 | AC-12 |
| Outage during a boss defeat (m00234: no location state) | FR-007, FR-008, FR-009 | AC-13, AC-14, AC-18 |
| All ten shards stay randomized (m00234) | FR-007, FR-027 | AC-16 |
| Archipelago saves must not cross modes (m00212) | FR-021, FR-022, FR-023 | AC-10, AC-10b, AC-10c |
| (no explicit intent criterion; added by review) | FR-010, FR-012, FR-019 | AC-15, AC-16 |

FR coverage check: FR-001→AC-03/08, FR-002→AC-06, FR-003→AC-09, FR-004→AC-08, FR-005→AC-22, FR-006→AC-21, FR-007→AC-01/04/13/14/16/17, FR-008→AC-13/18, FR-009→AC-18, FR-010→AC-15, FR-011→AC-04, FR-012→AC-16/22, FR-013→AC-03, FR-014→AC-18/19, FR-015→AC-07, FR-016→AC-05/06, FR-017→AC-11, FR-018→AC-11/20, FR-019→AC-16, FR-020→AC-11, FR-021→AC-10/10c, FR-022→AC-10, FR-023→AC-10/10b, FR-024→AC-10c, FR-025→AC-10, FR-026→AC-12, FR-027→AC-16.

## 19. Existing Tests That Must Change — sign-off granted

AGENTS.md requires the developer's explicit **"I UNDERSTAND — this is a breaking change."** before touching an existing test. **Granted by the requester in m00212** for the tests below; the break must still be flagged in the PR description.

| Test | Current assertion | Why it must change |
|---|---|---|
| `tests/engine/archipelago/ArchipelagoLocationCheckTests.cpp:135` "notifyShardEarned does nothing when shard randomization is off" | No send when the option is off | FR-003/FR-007: the option is no longer an input; with the location valid it must send |
| `tests/engine/archipelago/ArchipelagoLocationCheckTests.cpp:120` "…sends the mirror-shard location when shard randomization is on" | Sends with the option on | Still passes, but the option ingest becomes irrelevant — keep as the option-on twin of AC-01 |
| `tests/engine/archipelago/ArchipelagoProgressionTests.cpp:340-343` "the seed alone decides which mirror shard locations it uses" | `REQUIRE_FALSE(progression().shards)` as the starting point | The option flag stays but stops being the gate; assertion must be re-framed |
| `tests/game/players/ProgressionViewTests.cpp:33` "without shard randomization the readers see the earned shards" | Readers fall back to save bits in an AP session | FR-001/FR-004: in an AP session readers use the session set regardless of the option |
| `tests/game/players/ProgressionViewTests.cpp:72,120,133` | `addOwnedShards` writes save bits; option-on/empty and non-AP cases | FR-005 drops the option check; the non-AP case stays |

## 20. Decisions & Assumptions

| # | Decision | Rationale |
|---|---|---|
| D1 | One **party-wide** session shard set is the single source of truth for all reads. | The seed can place shards anywhere; per-character state cannot represent it, and mixed readers would disagree (intent §5). |
| D2 | A default award sets the **same** session bit a server-granted shard would set. | One state, one ceremony path, natural idempotence. |
| D3 | Boss defeat at a seed-valid location while the connection is not Ready → **defer the report**, then send it when Ready returns. | Awarding immediately would orphan a seed-valid check; dropping it would lose the shard. `checkLocation` (`ArchipelagoClient.cpp:503-506`) silently no-ops when not Ready. |
| D4 | Default awards are **party-wide, once per boss defeat event**, unlike vanilla's per-standing-player award. | Shard state is one session set; the ceremony must play once. |
| D5 | Default awards are **not persisted in session state**; re-earned per session. | Requester's choice; keeps the session the single owner. |
| D6 | Existing saves' shard bits are ignored, not merged. | Requester's choice; avoids double-counting and ambiguous provenance. |
| D7 | `active` is stamped by `ArchipelagoClient::progression()` from `m_archipelagoModeSelected`, not stored in `ProgressionState`. | Survives `reset()` on every Connected packet and stays true through an outage, matching FR-014; keeps realm/level unlock behavior stable mid-outage. |
| D8 | Held shards **are** mirrored into the character save (FR-005), and the save is tagged so it cannot be opened in another mode (FR-021..FR-023). | Requester's decision (m00212): "It is okay to insert it into the save file. Archipelago Save files shouldn't cross from archipelago to the other game modes." This keeps the existing ceremony ledger (`pendingShards`) untouched. The mode-isolation requirement is new because nothing tags saves today — `CharacterSave` has no mode field and `SaveSlots::load` (`CharacterSave.cpp:473`) has no mode check. |
| **D9** | **No location-state machine and no timeout.** The seed's stored list is the only authority; "not in the list" awards the default shard. | Requester's decision (m00234): "the server should always publish a valid_locations so we don't need to add explicit location state." Verified safe: Ready implies the list is already stored (§8), the list survives an outage (§8), and the not-in-list branch awards a default shard, so no state can lock a shard out — the v1.1 timer was solving a case that cannot strand the player. |
| **D10** | **All ten mirror shards stay in the randomization pool**, including Temple (order 9) and Underworld (order 10). | Requester's decision (m00234): "since they aren't access free keep them in the randomization pool." Confirmed by code: `TowerAccess::kUnderworldShards` 0x3FE needs bit 9 and `kBattlefieldShards` 0x7FE needs bit 10 (`src/game/level/TowerAccess.h:49-51`), and `TowerCompletion.cpp:30` uses the Temple shard for the Underworld route. They have no window ceremony (FR-019) but are still gated rewards. |
| A1 | The world side always publishes `valid_locations` and declares the shard locations of available realms valid; the game adds no extra gating. | Requester's statement (m00234); R1 bounds the case where it does not. |
| A2 | AP mode remains local-only (no netplay), per `TitleScene.cpp:70` and `:437-438`. | Unchanged by this spec; keeps the party-wide set simple. FR-023 still refuses AP saves in Netplay explicitly. |
| A3 | `ReceivedItems` index-0 replay re-sends every owned item, so shard state returns after a reconnect; receipt *notifications* do not. | `Archipelago.cpp:1013-1029` + `ArchipelagoClient.cpp:946-961`; suppression at `Archipelago.cpp:843-845,1018`. |

## 21. Review Findings Resolved

| Finding | Resolution |
|---|---|
| C1 — every shard hostage to the `valid_locations` key (softlock) | Closed by D9: the not-in-list branch awards a default shard, so an absent/empty/malformed list degrades to all-default awards with no lock (R1, AC-17). The verified Ready-after-slot-data ordering (§8) removes the "unknown list" window the v1.1 state machine was built for. |
| C2 — save mirror leaks AP awards into vanilla play | Resolved by the requester's decision: the mirror stays (D8) and saves are tagged and mode-isolated (FR-021..FR-023, G7, AC-10/10b/10c). |
| H1 — "drop clears the set" not implemented | FR-014 redefined to the Connected-packet clear; R4; AC-19 |
| H2 — `active` ownership ambiguous | D7: stamped in `progression()`; FR-002 |
| H3 — report path could silently lose a shard when not Ready | FR-007 defers when not Ready; R2; AC-13 |
| H4 — drain in `refreshProgression` would never run | FR-008 drain in `updateDebugInfo()` (`Gauntlet.cpp:281`); §16 |
| H5 — pending set thread ownership unspecified | `std::atomic<uint16_t>` (§7, §9, §10); FR-009/FR-014 |
| M1 — "deduped per session" wrong | §8: durable per seed+slot (`CheckedLocations.h:11-16`); FR-007, R8 |
| M2 — reader list incomplete / `TowerCompletion` mis-listed | FR-001 adds `ConsoleCommands.cpp:1145`, excludes `TowerCompletion` and `Scenario.cpp` |
| M3 — "standing" vs "not departed" | FR-011 (award) and FR-020 (collection) separated |
| M4 — ceremony coverage for orders 9/10 unstated | FR-019 states it; D10 keeps those orders randomized with the coverage unchanged; AC-16 |
| M5 — netplay-validator rationale unreachable | FR-024 cites the real load-time clamp (`CharacterSave.cpp:103-105`); FR-023 blocks the path explicitly |
| M6 — reconnect replay transient | R5; AC-19 |
| M7 — slot-data vs Ready ordering assumption | Now verified, not assumed: §8 documents the Connected-handler → data-package → `auth = true` order in `external/APCpp/Archipelago.cpp:819-839,855-862,1175` |
| M8 — uncovered requirements | AC-13…AC-22 added |
| M9 — AC-09 untestable | AC-09 rewritten as a parameterized test |
| M10 — item-range off-by-one risk | FR-013 states the half-open range [1084, 1094) |
| L1–L6 | Sizes (24 bytes), citations (`ProgressionItems.h:75`, `applyOption :996-1009`, `ProgressionView.cpp:12-49`, `detectLocation :1177`, `PlaySceneRelics.cpp:39`), test hooks (§10), §11 wording, traceability completeness, §19 breaking-test list |

## 22. Clarifications Closed

- **I1 (location state)** — closed by the requester (m00234): the server always publishes `valid_locations`, so no explicit state or timeout is added. The safe-degradation property that motivated the finding is preserved by the not-in-list → default-award branch (D9, R1).
- **I2 (orders 9 and 10 have no window ceremony)** — closed by the requester (m00234): they stay in the randomization pool because they do gate the Underworld and Battlefield portals. FR-019 records their actual ceremony coverage so no one assumes window glass for them.

## 23. Open Questions

All remaining unknowns are **Low Impact** (wording or diagnostics, not behavior):

- OQ-1 (Low): exact phrasing of the new log lines — proposed in §14.
- OQ-2 (Low): whether to surface held/pending shard masks in the existing debug info (`updateDebugInfo`, `ArchipelagoClient.cpp:1267-1276`) — diagnostics only.
