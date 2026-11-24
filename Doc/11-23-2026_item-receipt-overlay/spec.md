# Spec: Item Receipt Log — ephemeral top-right log of Archipelago receipts

**Date:** November 23, 2026
**Companion intent:** `intent.md` (this folder)
**Status:** Ready to implement

## 1. Objective

When the Archipelago client receives an item and applies it to the party (food, keys, powerups, shards, etc.), the item currently appears as a one-shot pickup card (`PickupHud::addCard`) and then vanishes. There is no record a player can glance back at.

Add an **item receipt log** in the **top-right corner of the screen** that, per affected player:

1. **Records** every item Archipelago applies to that player (name + quantity), newest first, **max 5 entries** (oldest evicted when full).
2. **Expires on its own**: each entry lives **~10 seconds** and then fades out. The log is fully ephemeral.
3. **Is not interactive**: no navigation, no confirm, no "consumed" marks, no sounds.
4. **Does not replace the pickup card** — the existing `PickupHud::addCard` flow is untouched; the log simply rides alongside it.
5. **Does not pause the game and consumes no input.**
6. **Resets on scene unload** (level travel).

Pure HUD bookkeeping on top of the existing receipt path.

## 2. Context

### Existing receipt path (unchanged)

```
ArchipelagoClient (engine/archipelago)
  → ArchipelagoItemTable::mappingFor(item)           src/game/level/ArchipelagoItemTable.h
  → ReceivedItemApplier::applyReceivedItem(...)      src/game/party/ReceivedItemApplier.cpp:47-91
       └─ per recipient (player i):
            takeItem(save, offer, ...)                src/game/party/PartyPickups.cpp:127
            result.carded += i;  result.card = ...
  → applyPendingReceipts(...)                         src/game/party/ReceivedItemApplier.cpp:93-116
       └─ hud.pickups().addCard(player, card)         (one-shot pickup card, existing)
```

`applyPendingReceipts` is called from `PlayScene`'s per-frame update at `src/game/scenes/PlayScene.cpp:1503` (after `refreshProgression()`) whenever `m_world->ref().isArchipelago()`.

### Existing HUD structure (where the log plugs in)

- `src/game/hud/PartyHud.h:29-36` — `struct Simulation` owns per-player `std::array<PowerupSelector, 4>`, `PickupHud`, `HelpMessages`; accessors `pickups()`, `help()`, `selector(player)`. `clear()` (cpp 59-73) resets all HUD state on `load()`.
- `src/game/hud/PartyHud.h:79-81` — the per-frame countdown pattern this feature mirrors: `showRelics()` / `stepRelics(s32 ticks)` / `relicsShown()`.
- `src/game/scenes/PlayScene.cpp:1324` — the per-frame HUD stepping site: `m_hud.stepRelics(ticks);` (immediately followed by `m_hud.stepHourglass(...)` at line 1325). **The log's tick goes here.**
- `src/game/hud/PartyHud.h:77` — `void drawStatus(Canvas& canvas, std::span<const PlayerRuntime> players);`, sole caller at `src/game/scenes/PlayScene.cpp:2122`.
- `src/game/scenes/PlayScene.cpp:2093-2094` — the draw function has virtual canvas size in scope: `width = config.display.virtualWidth`, `height = config.display.virtualHeight`.
- `m_messages.text()` — a `TextPainter`, in scope at the draw call site (already passed to `drawSelectors` at PlayScene.cpp:2146 and `drawCaption` at 2132/2151).
- `src/engine/ui/TextPainter.h` — `s32 draw(Canvas&, s32 x, s32 y, std::string_view, const TextStyle&) const`, `s32 measure(std::string_view, f32 scale) const`, `s32 lineHeight(f32 scale) const`; `TextStyle{ f32 scale; const Texture* texture; s32 expand; }` (no alpha field).
- `src/engine/ui/Canvas.h:22` — `void fill(const Rect& area, Color color);` for the translucent backdrop.
- `src/engine/math/Math.h:48` — `struct Color { u8 r, g, b, a; }`.
- `src/engine/archipelago/ReceivedItem.h` — `PendingItem { u64 itemId; u16 itemType; std::string name; }` (the `name` string is what the log row shows).
- `src/game/characters/Inventory.h` — `ItemOffer { s32 subtype; u16 amount; u32 flags; s32 strength; }` (the `amount` field is the quantity).
- `src/game/party/ReceivedItemApplier.h:28-33` — `ReceivedApplication { std::vector<usize> carded; std::string_view card; usize applied; usize dropped; }`.

### CMake (explicit file lists, not globs)

- `src/game/CMakeLists.txt` — sources are listed explicitly; add the two new files next to the other `hud/` entries (see `hud/PickupHud.h/.cpp`, lines 413-414).
- `tests/CMakeLists.txt:574` — `game/hud/PickupHudTests.cpp` is listed explicitly; add `game/hud/ItemReceiptLogTests.cpp` beside it.

### Test fixtures (reuse, don't reinvent)

- `tests/game/hud/PartyHudTests.cpp` — fixture `f` exposes `f.hud` (`PartyHud`), `f.players` (span of `PlayerRuntime`), `f.audio` (`LevelSoundscape`); lines 497-499 already step `stepHourglass`/`stepRelics` per frame.
- `tests/game/party/PartyPickupsTests.cpp` — helper building `PartyHud` + players with audio; a good template for log tests that drive `applyReceivedItem`.
- `tests/game/party/ReceivedItemApplierTests.cpp` — already drives `applyPendingReceipts` with a mocked `PendingItem` + `ClassDataSet`; extend or mirror it to assert the log sees the item.

## 3. Approach

Add a small component **`ItemReceiptLog`** to the HUD layer that:

- Holds `kPlayerCount` (4) per-player entry lists (fixed `std::array`, newest first, capped at `kMaxEntries` = 5), each entry carrying a remaining lifetime in ticks.
- Is **owned by `PartyHud`** (a member of `struct Simulation`, like `PickupHud`), so `PartyHud::clear()` wipes it on level travel.
- Is **recorded from** `applyPendingReceipts` — the single writer.
- Is **ticked from** `PlayScene`'s per-frame update, next to `m_hud.stepRelics(ticks)` (PlayScene.cpp:1324).
- Is **drawn from** `PartyHud::drawStatus`, one log per player that has ≥ 1 live entry.

### Data model

```cpp
// src/game/hud/ItemReceiptLog.h
struct Entry {
    std::string name;       // truncated to kNameCap = 32 chars
    u16 quantity = 1;       // from ItemOffer::amount (always 1 today)
    u16 ticksLeft = kLifetime;
};

struct PlayerLog {
    std::array<Entry, kMaxEntries> entries{};
    u16 count = 0;          // live entries (0..kMaxEntries)
};
```

- `kMaxEntries = 5` (intent's cap).
- `kLifetime = 600` ticks ≈ **10 s** at 60 fps.
- `kFadeTicks = 60` ticks ≈ 1 s: entries fade out during their last 60 ticks.
- `record(player, name, quantity)` prepends the newest entry and evicts the oldest when full; a fresh entry starts at full lifetime.
- `tick(player, ticks)` decrements `ticksLeft` on each live entry and compacts out the ones that reach 0.
- Entries are **stateless** — no scroll offset, no consumed flag (the intent has no interaction).

### Public API

```cpp
class ItemReceiptLog {
public:
    static constexpr usize kMaxEntries = 5;
    static constexpr u16 kLifetime = 600;   // ~10 s at 60 fps
    static constexpr u16 kFadeTicks = 60;   // ~1 s fade at end of life
    struct Entry { std::string name; u16 quantity = 1; u16 ticksLeft = kLifetime; };
    struct PlayerLog { std::array<Entry, kMaxEntries> entries{}; u16 count = 0; };

    ItemReceiptLog();
    ~ItemReceiptLog() = default;

    /// Writer: one call per successfully applied Archipelago item, per player.
    void record(s32 player, std::string_view name, u16 quantity);

    /// Lifetime: decrement entries for one player (or all) by `ticks`,
    /// dropping any that expire.
    void tick(s32 player, u32 ticks);
    void tickAll(u32 ticks);

    /// 1.0 while ticksLeft > kFadeTicks, else linearly down to 0 as ticksLeft → 0.
    f32 fade(s32 player, usize entryIndex) const;

    /// Draw player `slot`'s log, anchored top-right (see Layout).
    void draw(Canvas& canvas, s32 player, f32 width, const TextPainter& text) const;

    bool anyVisible(s32 player) const;        // true if ≥ 1 live entry
    const PlayerLog& log(s32 player) const;   // for tests
    void clear();                             // resets all 4 players

private:
    std::array<PlayerLog, PartyHud::kPlayerCount> m_players{};
};
```

### `PartyHud` wiring (mirrors the existing patterns)

```cpp
// PartyHud.h — struct Simulation gains:
ItemReceiptLog receipts;

// Accessors (mirror pickups()/help()):
ItemReceiptLog& receipts() { return m_sim.receipts; }
const ItemReceiptLog& receipts() const { return m_sim.receipts; }

// Per-frame countdown (mirrors stepRelics, PartyHud.h:80):
void stepReceipts(s32 ticks) { m_sim.receipts.tickAll(ticks); }
```

- `PartyHud::clear()` calls `m_sim.receipts.clear();`
- `PartyHud::drawStatus` gains `const TextPainter& text, f32 width` parameters and, in its per-player loop, calls `m_sim.receipts.draw(canvas, player, width, text)` when `anyVisible(player)`. **Public API change — flag in the PR description.**
- `PlayScene.cpp:1324` (per-frame): add `m_hud.stepReceipts(ticks);` immediately after `m_hud.stepRelics(ticks);`.
- `PlayScene.cpp:2122` (draw): `m_hud.drawStatus(m_canvas, m_players);` → `m_hud.drawStatus(m_canvas, m_players, m_messages.text(), width);`

### Record call site (the single writer)

`applyPendingReceipts` (`src/game/party/ReceivedItemApplier.cpp:93-116`) already iterates recipients and knows which were applied vs dropped:

```cpp
// applyPendingReceipts — alongside the existing addCard loop:
for (const usize index : done.carded) {
    hud.pickups().addCard(recipients[index].player, done.card);
    hud.receipts().record(recipients[index].player, item.name, 1);
}
for (const usize index : done.applied) {          // applied but not carded (e.g. food)
    if (std::find(done.carded.begin(), done.carded.end(), index) == done.carded.end()) {
        hud.receipts().record(recipients[index].player, item.name, 1);
    }
}
```

**Quantity:** `ItemOffer::amount` is the quantity (always 1 today for food / most progression; keys arrive one at a time from the Archipelago item table). Pass `1` for now; if a future `ItemOffer::amount > 1` case lands, read `offerFor(*mapping)->amount` and pass it through.

**`ReceivedApplication` public API change:** to know *which* recipients got the item (not just how many), extend the struct in `src/game/party/ReceivedItemApplier.h`:

```cpp
struct ReceivedApplication {
    std::vector<usize> carded;    ///< unchanged
    std::vector<usize> applied;   ///< NEW: every recipient index that got the item
    std::string_view card;        ///< unchanged
    usize appliedCount = 0;       ///< was `applied`
    usize dropped = 0;            ///< unchanged
};
```

In `applyReceivedItem`, push `i` into `result.applied` on success and update the counter usages (`++result.applied;` → `++result.appliedCount;`). **Public API change — flag in the PR description.**

### Layout (top-right corner)

Per player `slot`:

- Panel width: `kPanelWidth = 160` px (a touch wider than the status box so item names fit).
- Top margin: `top = 8` px.
- Per-player offset (multiplayer): `right = width - 8 - slot * (kPanelWidth + 8)`; `left = right - kPanelWidth`. Player 0 is rightmost; each additional player sits one panel-width to the left.
- Panel height: `count * lineHeight + 8` (draws only live entries; 8 px top/bottom padding).
- Backdrop: `canvas.fill(Rect{left, top, kPanelWidth, panelHeight}, Color{0, 0, 0, u8(140 * fade)})` — translucent black, faded by the oldest live entry's fade factor.
- Row `i` (0..count-1): `text.draw(canvas, left + 4, top + 4 + i * lineHeight, line, style)`, where `line = entry.name` (append ` × N` if `quantity > 1`; ellipsize if `text.measure(line, scale) > kPanelWidth - 20`).
- Fade caveat: `TextStyle` has no alpha, so only the **backdrop** fades; text stays fully opaque until the entry expires.

### Lifetime and fade

- Entries are born with `ticksLeft = kLifetime` (600).
- `tick` runs once per frame with the frame's tick count (PlayScene update, next to `stepRelics`).
- An entry reaching `ticksLeft == 0` is removed; remaining entries compact down, newest first.
- `fade(player, i) = ticksLeft > kFadeTicks ? 1.0f : f32(ticksLeft) / f32(kFadeTicks)`; applied to the backdrop alpha.

### What this explicitly does **not** do (per the intent)

- **No input routing**: no `PlaySceneMotion.cpp` changes, no `SelectorInput`, no `PowerupSelector` coexistence rules — the log consumes no input at all.
- **No sounds**: no menu move/select cues.
- **No "consumed"/confirmed state.**
- **No pausing, no input blocking, no new scene state.**
- **Non-Archipelago pickups are not logged**: the log is only written from `applyPendingReceipts`.

## 4. Files to create / modify

| File | Action |
|---|---|
| `src/game/hud/ItemReceiptLog.h` | **Create** — public API above |
| `src/game/hud/ItemReceiptLog.cpp` | **Create** — record/tick/fade/draw/clear implementation |
| `src/game/CMakeLists.txt` | Add `hud/ItemReceiptLog.h` and `hud/ItemReceiptLog.cpp` next to the `hud/PickupHud.*` entries (lines 413-414) |
| `src/game/hud/PartyHud.h` | Add `#include "game/hud/ItemReceiptLog.h"`; add `ItemReceiptLog receipts;` to `struct Simulation`; add `receipts()` accessor + `stepReceipts(s32)`; extend `drawStatus` signature with `const TextPainter& text, f32 width` |
| `src/game/hud/PartyHud.cpp` | `clear()`: add `m_sim.receipts.clear();`. `drawStatus`: new parameters; per-player `m_sim.receipts.draw(...)` when visible |
| `src/game/party/ReceivedItemApplier.h` | Extend `ReceivedApplication` with `std::vector<usize> applied;`, rename the counter to `appliedCount` — **public API change** |
| `src/game/party/ReceivedItemApplier.cpp` | `applyReceivedItem`: push applied indices. `applyPendingReceipts`: record every applied recipient via `hud.receipts().record(...)` |
| `src/game/scenes/PlayScene.cpp` | Line 1324: add `m_hud.stepReceipts(ticks);`. Line 2122: pass `m_messages.text(), width` to `drawStatus` |
| `tests/game/hud/ItemReceiptLogTests.cpp` | **Create** — unit tests (section 5) |
| `tests/CMakeLists.txt` | Add `game/hud/ItemReceiptLogTests.cpp` next to `game/hud/PickupHudTests.cpp` (line 574) |
| `tests/game/party/ReceivedItemApplierTests.cpp` | Extend: assert `hud.receipts().log(i).count` increments after `applyPendingReceipts` |
| `tests/game/hud/PartyHudTests.cpp` | Extend: `PartyHud::clear()` and `stepReceipts` reset/expire the log |

## 5. Tests

### `ItemReceiptLogTests.cpp` (new, in `tests/game/hud/`)

| # | Test | Asserts |
|---|---|---|
| 1 | `record` adds an entry at full lifetime | `log(0).entries[0].name == "Food"`, `count == 1`, `ticksLeft == kLifetime` |
| 2 | `record` orders newest first | record A, B, C → `entries[0] == C` |
| 3 | `record` evicts the oldest at `kMaxEntries` | record 6 items → `count == 5`, first item gone |
| 4 | `record` is per-player | `record(0, ...)` then `log(1).count == 0` |
| 5 | `tick` decrements lifetime | `tick(0, 60)` → `entries[0].ticksLeft == 540` |
| 6 | `tick` past lifetime expires the entry | `tick(0, kLifetime + 1)` → `count == 0`, `anyVisible(0) == false` |
| 7 | `tickAll` expires across players | record for players 0 and 1; `tickAll(kLifetime + 1)` → both empty |
| 8 | `fade` is 1.0 while fresh, linear near end of life | fresh → 1.0; `ticksLeft == kFadeTicks/2` → 0.5 |
| 9 | `clear` resets all players | after `record` + `clear`, every `count == 0` |

### `ReceivedItemApplierTests.cpp` (extend)

| # | Test | Asserts |
|---|---|---|
| 10 | `applyPendingReceipts` records to the log | food for player 0 → `hud.receipts().log(0).count == 1`, name matches |
| 11 | Multiplayer: both players get log entries | two recipients → `log(i).count == 1` for both |
| 12 | Dropped recipients are not logged | keys-already-full scenario → `log(i).count == 0` for the dropped player |

### `PartyHudTests.cpp` (extend)

| # | Test | Asserts |
|---|---|---|
| 13 | `PartyHud::clear()` resets the log | record, `hud.clear()`, `receipts().log(0).count == 0` |
| 14 | `stepReceipts` expires the log | record, `hud.stepReceipts(kLifetime + 1)`, `count == 0` |

### Build & run

```powershell
cmake -B build -G "Visual Studio 17 2022"
cmake --build build --config Release --parallel
ctest --test-dir build --build-config Release -R "ItemReceiptLog|ReceivedItemApplier|PartyHud" --output-on-failure
```

## 6. Boundaries / non-goals

- **No new Archipelago wire-protocol changes.** Item names come from `PendingItem::name` (already populated by `ArchipelagoClient`).
- **No save/restore digest changes.** The log is per-scene HUD state and resets with `PartyHud::clear()` (scene unload) — as the intent requires.
- **Quantity is always 1 for now.** See "Record call site".
- **Public API changes (flag in PR description):**
  - `ReceivedApplication`: added `applied` vector; counter renamed to `appliedCount`.
  - `PartyHud::drawStatus`: gains `const TextPainter&` and `f32 width` parameters.
- **No new sound assets, no input handling, no consumed state.**
- **Text-fade limitation:** only the backdrop fades (`TextStyle` has no alpha).
- **Draw output** verified by in-game manual verification, not unit tests (no canvas-capture harness exists).

## 7. Commit

Conventional commit, **no Jira ticket** (per user instructions):

```
feat(hud): ephemeral item receipt log for Archipelago receipts

- Log every item Archipelago applies, per player (name + quantity)
- Top-right corner, max 5 entries, newest first, one log per player
- Entries live ~10 s then fade out; no interaction
- Ticked per-frame (PartyHud::stepReceipts, next to stepRelics)
- Resets on scene unload (PartyHud::clear)

Public API changes:
- ReceivedApplication: added `applied` vector; counter renamed to `appliedCount`
- PartyHud::drawStatus: gains `const TextPainter&` and `f32 width` parameters
```
