# Item Receipt Log Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Show every item Archipelago hands the party as a short, self-expiring line in a top-right HUD log (max 5 per player, ~10 s each, fading over the last second), written from the single existing receipt path and never read back by the game.

**Architecture:** A new HUD component, `ItemReceiptLog` (`src/game/hud/`), owns four fixed per-player rings of entries with a tick countdown. `PartyHud` owns one as a plain member (deliberately *not* inside `PartyHud::Simulation`, so the native-state digest is untouched), ticks it from `PlayScene`'s per-frame update next to `stepRelics`, and draws it from `PlayScene`'s overlay pass.

**Two writers, both resolving to the same `record` call** (the developer confirmed both are in scope):

1. **Server-applied** — `applyPendingReceipts`, which already knows exactly which recipients received which Archipelago item. `ReceivedApplication` gains a `taken` index list and the Archipelago item `name` so the writer can log per recipient without touching the existing card flow.
2. **Locally granted** — an item the seed placed at a level location (a chest, a barrel drop, a standing runestone, gargoyle key or legend) is handed over by the ordinary in-world pickup path, never by the applier. `logTakenPickupReceipt` (new, in `game/level/ArchipelagoLocationChecks`) resolves the taken pickup to its Archipelago location — the same resolution `checkTakenPickupLocation` already performs — reads the scouted item name for it, and records one line for the player who took it. `PartyPickups::reportTakenLocation` calls it beside the check it already reports.

**Tech Stack:** C++23, CMake/Ninja (preset `windows-ninja-debug`), Catch2, `test::FakeRenderDevice` for draw assertions. No new dependency, art, sound, setting, input or protocol change.

Source documents: `intent.md` and `spec.md` in this folder. Command reference: `Doc/verification-reference.md` (read it before running anything; every command here follows it).

---

## Deviations from `spec.md` (read first — each is deliberate)

The spec was written against a slightly wrong picture of the code in five places, and two of its suggestions would break existing tests, which `AGENTS.md` forbids without an explicit "I UNDERSTAND — this is a breaking change" from the developer. This plan follows the spec's **behaviour** and changes only its **mechanics**.

| # | Spec says | Plan does | Why |
|---|---|---|---|
| D1 | `ItemReceiptLog receipts;` goes in `PartyHud::struct Simulation` (spec §3, §4) | It is a direct `PartyHud` member `m_receipts`, outside `Simulation` | `PartyHud::appendDigest` reflects `Simulation` positionally with `digest.fields<6>(m_sim)` (`src/game/hud/PartyHud.cpp:351`). A 7th member makes that structured binding fail to compile; bumping to `fields<7>` would fold a purely visual counter into the native-state fingerprint, which `intent.md` §6 ("must not introduce or mutate any simulated state") forbids. Consequence, accepted: a local rollback (`restoreLocal`) does not rewind the log — cosmetic only, the log is display state. |
| D2 | `PartyHud::drawStatus` gains `const TextPainter&, f32 width` (public API change) | `drawStatus` keeps its exact signature; a new `PartyHud::drawReceipts(Canvas&, const TextPainter&, f32) const` is called from `PlayScene` right after it | `tests/game/scenes/LegendsGameplayTests.cpp:130` calls `expected.drawStatus(canvas, scene.participants())`. Changing the signature breaks an existing test. The new method is additive and equally simple at the call site. |
| D3 | Rename `ReceivedApplication::applied` → `appliedCount` and reuse `applied` for the index vector | Keep `usize applied` exactly as it is; add a **new** `std::vector<usize> taken` | `applied` is asserted by name in ~10 places in `tests/game/party/ReceivedItemApplierTests.cpp` (lines 53, 62, 73, 105, 113, 126, 133, 138 …). Renaming is a breaking API/test change needing authorization. |
| D4 | The row text comes from `PendingItem::name` (spec §2) | It comes from `ItemMapping::name`, surfaced as `ReceivedApplication::name` | `PendingItem` has **no** name field — it is `{ int64_t itemId; bool flagOnly; }` (`src/engine/archipelago/ReceivedLedger.h:17-23`). The Archipelago display name lives on `ItemMapping::name` (`src/engine/archipelago/ArchipelagoClient.h:65`), and `applyReceivedItem` already resolves that mapping (`ReceivedItemApplier.cpp:42`). The mapping table is a function-local `static` (`ArchipelagoClient.cpp:570`), so a `string_view` into it is stable for the frame. |
| D5 | "Only the backdrop fades; `TextStyle` has no alpha" (spec §3, §6) | Both the backdrop **and** the glyphs fade | `TextStyle` **does** carry `Color color` (`src/engine/ui/TextPainter.h:13-18`) and `TextPainter::draw` passes `style.color` straight to `canvas.draw` (`TextPainter.cpp:60`). The intent (§3, §4) asks for the entry to fade out; fading only the black panel would leave white text hanging on screen. |
| D6 | "Draw output verified by in-game manual verification, not unit tests (no canvas-capture harness exists)" (spec §6) | Layout, glyph presence and fade alpha are asserted with `test::FakeRenderDevice` | A canvas-capture harness does exist and the sibling HUD tests use it (`tests/FakeRenderDevice.h`, `tests/game/hud/PickupHudTests.cpp:89-96`, `tests/game/scenes/LegendsGameplayTests.cpp:109-147`). Manual in-game verification stays as an extra check, not the only one. |
| D7 | Row shows `× N` for quantity > 1 | Row shows ASCII ` x2` | The bitmap font is indexed by byte code and the game's glyph sheets are not guaranteed to hold `×` (U+00D7 is two bytes in UTF-8 and would draw as two wrong/missing glyphs). |
| D8 | Spec §2 names one writer (`applyPendingReceipts`); the intent §3 also asks for items "applied locally (for example, drawn from a randomized chest or barrel)" | **Both are writers.** The developer chose option (b): locally-granted randomized items are in scope. Task 5B adds `logTakenPickupReceipt` and calls it from `PartyPickups::reportTakenLocation`. | The local case never reaches the applier: `LevelWorld::replaceRunestone` (`src/game/level/LevelWorld.cpp:621,625`) and the chest/barrel overrides swap the *placed* item, and the player then picks it up through `PartyPickups::take`. The Archipelago identity is already resolved there — `checkTakenPickupLocation` maps the taken pickup to its location (`src/game/level/ArchipelagoLocationChecks.cpp:52-64`) and `ArchipelagoClient::assignedItemName(locationId)` (`ArchipelagoClient.h:371`) returns the scouted name, which is populated for exactly the locations that were randomized (the overrides themselves resolve from that cache, `ArchipelagoClient.cpp:683`). |
| D9 | Spec §3's layout numbers (`kPanelWidth = 160`, `kTopMargin = 8`, `kTextScale = 1.0`) | Re-derived for this game: width 120, gap 4, edge 4, top 44, scale 0.45 | The spec sized them for a 640-wide canvas; the virtual canvas is **512 × 384** (`src/game/config/GameConfig.h:22-23` — 640×448 is the letterboxed *frame*). At 160 px, four panels need 672 px and player 3 lands at x = −160 (off-screen). `y = 8` is occupied by the boss meter (`hud/BossMeter.h:40`, two 256-px pieces spanning the full width) and the auto-save icon (`hud/AutoSaveIcon.cpp:84-92`, 32×32 at `x = width-40…width-8`, `y = 8…40`). And `m_messages.text()` is bound to a **32-px** font (`hud/LevelMessages.cpp:32,55`), so scale 1.0 would make five rows 160 px tall — 42% of the screen; the game's own small HUD text uses scale 0.45 (`PowerupSelector::kLabelScale`, `hud/PowerupSelector.h:39`). |

Quantity is always `1` for now (spec §3 "Quantity"): `ItemOffer::amount` is not reachable from `applyPendingReceipts`, and every Archipelago item arrives one at a time. The API takes a quantity so the future case is a one-line change.

---

## Ground rules (read once)

- Run every command from the repository root `c:\Users\levon\Documents\Repos\Gauntlet-Dark-Legacy-PC-Port`, in PowerShell.
- Branch: `feat/archipelago`. Conventional commit messages, **no Jira ticket** for this work (`Doc/verification-reference.md` "Git and repository notes"). **Commit only when the developer says commits are wanted.** Stage files by name, never `git add .`.
- **Existing tests are the API contract (`AGENTS.md`).** Do not modify, delete, skip or weaken any existing test case or assertion. Only *add* test cases. If a task appears to need an existing test changed, STOP and ask the developer to reply "I UNDERSTAND — this is a breaking change."
- **Build** (verification-reference §1, §3, §17):
  ```powershell
  $o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
  $o | Select-String -Pattern "error|FAILED" | Select-Object -First 30
  $o | Select-Object -Last 2
  "exit=$LASTEXITCODE"
  ```
  Green = `Linking CXX executable bin\tests.exe` and `exit=0`. Never build straight from the plain shell (§1). **Never batch a file edit and its build in one parallel call** (§17).
- **CMakeLists edits make the very next build fail once** at regeneration (`CMake Error at external/APCpp/IXWebSocket/CMakeLists.txt:240`, `exit=1`). Run the same build command again; it regenerates cleanly (§17). Tasks 1 and 4 touch `CMakeLists.txt`, so expect this.
- **Run tests** by tag, one tag per command (§2, §6, §7, §11):
  ```powershell
  $o = & build\windows-ninja-debug\bin\tests.exe "[receipt-log]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed" | Select-Object -Last 4
  ```
  Judge on `All tests passed` + `exit=0`, never the wrapper's own "Exit Code" (§10). Do **not** use `ctest` for a quick check (§5).
- **TDD reds in this repo look like this** (§10, §13): a `C2039 … is not a member` compile error with `exit=2`, or — when the member is *declared* in a header but not yet *defined* — `error LNK2019: unresolved external symbol` + `LNK1120` with `exit=-1`. Both are the expected red. A failing assertion shows `exit=42` with `N failed`.
- **Known failures that are not yours** (§19 + "Known pre-existing test failure"): `PlaySceneLocalRewindTests.cpp:109` stack overflow, `PlaySceneLocalRewindTests.cpp:379` debug break, two `TitleSceneTests` cases, one `PlaySceneTests` case, `OnlineCompletionTests`, `NativeAgreementSceneTests`. None of them carry the tags this plan runs; if one appears, confirm with `git stash push -- src tests` → rebuild → re-run the one case → `git stash pop` → rebuild before calling it a regression.
- **Never run a broad tag in the foreground** — `"[assets]"`, `"[unpacked]"`, `"~[gpu]"` exceed the 30-minute limit (§4, §18). The `[assets]`-tagged cases this plan needs (`[legends]`) are run individually in Task 7 with a generous timeout.
- **Formatting** (verification-reference "Formatting", §14): format only the lines you changed, and keep the `*.cpp`/`*.h` filter — clang-format over a `CMakeLists.txt` reflows the whole file into garbage. New untracked files are formatted whole: `& $cf -i <file>`.
  ```powershell
  $cf = "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\Llvm\x64\bin\clang-format.exe"
  foreach ($f in (git diff --name-only -- src tests | Where-Object { $_ -match '\.(cpp|h)$' })) {
    $r = @()
    foreach ($l in (git diff -U0 -- $f)) {
      if ($l -match '^@@ -\d+(?:,\d+)? \+(\d+)(?:,(\d+))? @@') {
        $s = [int]$Matches[1]; $c = if ($Matches[2]) { [int]$Matches[2] } else { 1 }
        if ($c -gt 0) { $r += "--lines=$s`: $($s + $c - 1)" }
      }
    }
    if ($r.Count) { & $cf -i @r $f }
  }
  ```
- **Lint** (verification-reference "Lint"): `$env:CLANG_TIDY = "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\Llvm\x64\bin\clang-tidy.exe"` then `python scripts/lint.py --changed origin/main --quick --profile fast`. Needs `compile_commands.json` at the root (it is committed).
- **Rebuild cost:** this plan edits `src/game/hud/PartyHud.h` and `src/game/party/ReceivedItemApplier.h`, both of which have real fan-out (`PartyHud.h` is included by the scene layer). Expect a few hundred recompiles on those tasks — minutes, not the ~950-file `WorldLayout.h` case (§3). Batch the header edits of a task before building.

## Test derivation from the intent's success measures and the spec's requirements

| # | Requirement (intent §8 / spec) | Test strategy | Type | Task |
|---|---|---|---|---|
| R1 | A server-sent receipt appears, named as the Archipelago item | `applyPendingReceipts` with an ingested `Key` → `hud.receipts().log(0).count == 1` and `entries[0].name == "Key"` | automated | 4 |
| R2 | Every recipient of the item is logged (party / server-applied) | `applyReceivedItem` `taken == {0,1}` for a Key; two-player `applyPendingReceipts` → both logs have one entry | automated | 4 |
| R3 | At most 5 entries, oldest evicted | record 6 → `count == 5`, and the surviving five are the last five recorded | automated | 1, 2 |
| R4 | Newest first | record A, B, C → `entries[0].name == "C"` | automated | 2 |
| R5 | Fully legible ~9 s, fades over the last ~1 s, gone by ~10 s | `kLifetime == 600`, `kFadeTicks == 60`; `fade()` 1.0 while fresh, 0.5 at `kFadeTicks/2`, 0 past lifetime; entry removed at 0 | automated | 2 |
| R6 | Backdrop and text fade together | draw at full life → backdrop vertex alpha 140 and glyph alpha 255; draw at half fade → 70 and ~127 | automated | 3 |
| R7 | Top-right corner, one bounded panel per player | draw with `width = 640`: panel right edge `632`, left edge `472`, top `8`; player 1's panel sits one panel + gap to the left | automated | 3 |
| R8 | Nothing drawn when the log is empty / after it expires | `draw` on an empty log leaves `device.draws` empty | automated | 3 |
| R9 | Archipelago off / vanilla pickups log nothing | the log has exactly two writers, both Archipelago-gated: `applyPendingReceipts` returns early with no client (`ReceivedItemApplier.cpp:95-98`), and `logTakenPickupReceipt` records nothing unless the pickup stands for a randomized location whose type toggle is on and whose name is scouted; existing "pending receipts stay queued while nobody can take them" case still passes, and a recipient who could not take the item is absent from `taken` | automated (existing + new) | 4, 5B, 7 |
| R10 | Resets on scene unload | `PartyHud::clear()` → every `log(i).count == 0` | automated | 5 |
| R11 | Ticks every frame with the frame's ticks | `PlayScene.cpp:1325` `m_hud.stepReceipts(ticks)`; `stepReceipts(kLifetime)` empties the log | automated (unit) + in-game | 5, 6 |
| R12 | No gameplay, save, card, sound or digest change | `PartyHud` digest still `fields<6>`; existing `[scene-hud-native-digest]`, `[receipts]`, `[party-hud]`, `[hud]`, `[legends]` cases pass unchanged | automated (existing) | 7 |
| R13 | Never blocks input, never pauses | no input/routing file is touched (see "Do-not-touch") | review | 8 |
| R14 | Long names stay inside the panel | name truncated to `kNameCap` on record; drawn line ellipsized to the panel width | automated | 2, 3 |
| R15 | A locally-granted randomized item is logged for the player who took it (barrel drop, chest item, standing runestone/key/legend) | `logTakenPickupReceipt` with the existing `Session` + `OneBarrel` fixtures of `tests/game/level/ArchipelagoTakenPickupTests.cpp` → one entry named `"Apple"` in that player's log | automated | 5B |
| R16 | A pickup that stands for no randomized location logs nothing (vanilla chest/barrel/floor, toggle off, location not in the seed, name not scouted, no client) | negative cases on the same fixtures | automated | 5B |
| R17 | A barrel that kept its vanilla contents logs nothing locally — the seed's item is logged when its echo arrives | `swapped == false` barrel → no entry; the same location reported with `obtained = false` (chest destroyed with the item inside, Death released from a barrel) → no entry | automated | 5B |

## File structure

| File | Responsibility |
|---|---|
| `src/game/hud/ItemReceiptLog.h` (new) | The log's whole public contract: constants, `Entry`/`PlayerLog`, `record`/`tick`/`tickAll`/`fade`/`anyVisible`/`log`/`clear`/`draw`. Knows nothing about Archipelago, `PartyHud` or scenes. |
| `src/game/hud/ItemReceiptLog.cpp` (new) | Ring bookkeeping, lifetime countdown, fade math, the top-right layout and the ellipsis helper. |
| `src/game/hud/PartyHud.h` / `.cpp` (modify) | Owns one log outside `Simulation`; clears it with the rest of the HUD; exposes `receipts()`, `stepReceipts()`, `drawReceipts()`. |
| `src/game/party/ReceivedItemApplier.h` / `.cpp` (modify) | The single writer: `ReceivedApplication` reports *who* took the item and *what it was called*; `applyPendingReceipts` records one entry per taker. |
| `src/game/scenes/PlayScene.cpp` (modify) | Two lines: tick the log in the per-frame HUD step, draw it in the overlay pass. |
| `src/game/level/ArchipelagoLocationChecks.h` / `.cpp` (modify) | The second writer: `logTakenPickupReceipt` resolves a taken pickup to its Archipelago location (reusing the resolution `checkTakenPickupLocation` already does) and records the scouted item name for the player who took it. |
| `src/game/party/PartyPickups.cpp` (modify) | One call: `reportTakenLocation` hands the HUD and the taker to `logTakenPickupReceipt` beside the check it already reports. |
| `src/game/CMakeLists.txt`, `tests/CMakeLists.txt` (modify) | Register the three new files (the lists are explicit, not globs). |
| `tests/game/hud/ItemReceiptLogTests.cpp` (new) | Bookkeeping, lifetime, fade math, layout and draw output. |
| `tests/game/party/ReceivedItemApplierTests.cpp` (modify) | `taken` / `name` reporting and the end-to-end "receipt reaches the log" cases. |
| `tests/game/hud/PartyHudTests.cpp` (modify) | Ownership: `clear()` resets it, `stepReceipts()` ages it. |
| `tests/game/level/ArchipelagoTakenPickupTests.cpp` (modify) | The local writer: a swapped barrel/chest/runestone pickup logs its scouted name to the right player; every gate that stops a check also stops the log. |

New tests use the narrow tag `[receipt-log]` so the whole feature can be run in one command; the applier additions keep `[archipelago][receipts][applier]` and add `[receipt-log]`; the `PartyHud` additions keep `[game][screens][party-hud]` and add `[receipt-log]`.

---

### Task 0: Baseline

**Files:** none changed.

- [x] **Step 1: Confirm the branch and starting point**

```powershell
git branch --show-current
git status --short
```

Expected: `feat/archipelago`. `Doc/11-23-2026_item-receipt-overlay/` is untracked. Other dirty paths (`docs/feature-discovery/*`, `.agents/`, `.kiro/`, `AGENTS.md`, `build_output.txt`) are not part of this change — leave them alone.

- [x] **Step 2: Build the tests target** (build command from "Ground rules"). Expected: `Linking CXX executable bin\tests.exe`, `exit=0`.

- [x] **Step 3: Record the baseline for every tag this work touches** (one command per tag, §11):

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[receipts]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed" | Select-Object -Last 4
```

Repeat with `"[party-hud]"`, `"[hud]"`, `"[scene-hud-native-digest]"`, `"[party-hud-local-rewind]"`, and the tags Task 5B touches: `"[taken-pickup]"`, `"[death-release]"`, `"[check]"`, `"[barrel]"`, `"[chest]"`, `"[pickups]"`. Reference counts measured on the baseline: `[receipts]` = 41 cases, `[party-hud]` = 15, `[hud]` ≈ 100+, `[scene-hud-native-digest]` = 5, `[party-hud-local-rewind]` = 1, `[taken-pickup]` = 12, `[death-release]` = 10, `[check]` = 18, `[barrel]` = 49, `[chest]` = 7, `[pickups]` = 52 (1 skipped). Expected: `All tests passed`, `exit=0` for each. Write down anything that is already red so it can be told apart later.

- [x] **Step 4: Note the anchors are where the plan says they are**

```powershell
git --no-pager grep -n "m_hud.stepRelics(ticks);\|m_hud.drawStatus(m_canvas, m_players);\|applyPendingReceipts(m_players" -- src/game/scenes/PlayScene.cpp
git --no-pager grep -n "digest.fields<6>" -- src/game/hud/PartyHud.cpp
git --no-pager grep -n "reportTakenLocation\|checkTakenPickupLocation" -- src/game/party/PartyPickups.cpp src/game/level/ArchipelagoLocationChecks.cpp
```

Expected: `PlayScene.cpp` 1324 / 2122 / 1503; `PartyHud.cpp` 351; `PartyPickups.cpp` 125 / 413 / 430 and `ArchipelagoLocationChecks.cpp` 52. If they have moved, re-locate by content (the plan quotes the surrounding code) rather than trusting a line number.

---

### Task 1: The failing log tests and the header that names the API

**Files:**

- Create: `src/game/hud/ItemReceiptLog.h` (declarations only in this task)
- Create: `tests/game/hud/ItemReceiptLogTests.cpp`
- Modify: `tests/CMakeLists.txt` (add the test file after line 574, `game/hud/PickupHudTests.cpp`)
- Modify: `src/game/CMakeLists.txt` (add `hud/ItemReceiptLog.h` to the `game` library list, immediately after `hud/PickupHud.cpp` at line 414)

- [x] **Step 1: Write the header — the full public API, no definitions yet**

`src/game/hud/ItemReceiptLog.h`:

```cpp
#pragma once

#include <array>
#include <string>
#include <string_view>

#include "engine/core/Types.h"
#include "engine/ui/Canvas.h"
#include "engine/ui/TextPainter.h"

namespace gdl::game {

/**
 * The top-right log of what Archipelago has just handed the party: at most a few lines per
 * player, newest first, each living a while and fading as it goes. A receipt printer, not a
 * journal: nothing reads it back and it changes nothing. Written only from the Archipelago
 * receipt path, so a vanilla session never shows a line.
 */
class ItemReceiptLog {
public:
    static constexpr usize kPlayers = 4;       ///< one log per HUD box, like PickupHud
    static constexpr usize kMaxEntries = 5;    ///< the intent's cap; the oldest gives way
    static constexpr u16 kLifetime = 600;      ///< ~10 s at 60 fps
    static constexpr u16 kFadeTicks = 60;      ///< the last ~1 s, fading out
    static constexpr usize kNameCap = 32;      ///< stored names are cut to this many characters

    // Layout, in virtual pixels of the 512 × 384 canvas (GameConfig.h:22-23). Player 0's panel
    // is rightmost; each further player sits one panel and a gap to the left, and four of them
    // fit inside 512. The top clears the boss meter (BossMeter.h:40, y = 8 across the whole
    // width) and the auto-save icon (AutoSaveIcon.cpp:84-92, 32 × 32 at y = 8..40). The scale is
    // the HUD's own small-text scale (PowerupSelector::kLabelScale) because m_messages.text()
    // is bound to a 32-px font (LevelMessages.cpp:32,55).
    static constexpr f32 kPanelWidth = 120.0f;
    static constexpr f32 kTopMargin = 44.0f;
    static constexpr f32 kEdgeMargin = 4.0f;
    static constexpr f32 kPlayerGap = 4.0f;
    static constexpr f32 kPadding = 4.0f;
    static constexpr f32 kTextScale = 0.45f;
    static constexpr u8 kBackdropAlpha = 140;

    struct Entry {
        std::string name;                       ///< the Archipelago item's own name
        u16 quantity = 1;
        u16 ticksLeft = kLifetime;
    };
    struct PlayerLog {
        std::array<Entry, kMaxEntries> entries{};
        usize count = 0;                        ///< live entries, newest at index 0
    };

    ItemReceiptLog() = default;
    ~ItemReceiptLog() = default;

    /** One applied Archipelago item for one player: the newest entry, at full lifetime. A
     * player outside the four boxes is ignored. */
    void record(s32 player, std::string_view name, u16 quantity = 1);

    /** Ages `player`'s (or every player's) entries by `ticks`, dropping the ones that expire. */
    void tick(s32 player, u32 ticks);
    void tickAll(u32 ticks);

    /** 1.0 while the entry has more than kFadeTicks left, then down to 0 as it runs out. */
    f32 fade(s32 player, usize index) const;

    bool anyVisible(s32 player) const;
    /** `player`'s entries for tests and drawing; empty for no such player. */
    const PlayerLog& log(s32 player) const;
    void clear();

    /** `player`'s panel: a translucent backdrop and one line per live entry, anchored to the
     * top-right of a virtual canvas `width` wide. Draws nothing when the log is empty. */
    void draw(Canvas& canvas, s32 player, f32 width, const TextPainter& text) const;

private:
    PlayerLog* slot(s32 player);
    const PlayerLog* slot(s32 player) const;

    std::array<PlayerLog, kPlayers> m_players{};
};

} // namespace gdl::game
```

- [x] **Step 2: Register the header in the `game` library**

In `src/game/CMakeLists.txt`, immediately after `hud/PickupHud.cpp` (line 414), keeping the same four-space indent:

```cmake
    hud/PickupHud.h
    hud/PickupHud.cpp
    hud/ItemReceiptLog.h
```

(The `.cpp` joins in Task 2 — CMake lists need not be paired.)

- [x] **Step 3: Write the failing bookkeeping tests**

`tests/game/hud/ItemReceiptLogTests.cpp`:

```cpp
#include <string>

#include <catch2/catch_test_macros.hpp>

#include "engine/core/Types.h"

#include "game/hud/ItemReceiptLog.h"

namespace {
using namespace gdl;
using namespace gdl::game;

const ItemReceiptLog::Entry& first(const ItemReceiptLog& receipts, s32 player) {
    return receipts.log(player).entries[0];
}
} // namespace

TEST_CASE("a receipt joins the log at full lifetime, newest first", "[receipt-log]") {
    ItemReceiptLog receipts;
    REQUIRE(receipts.log(0).count == 0);
    REQUIRE_FALSE(receipts.anyVisible(0));

    receipts.record(0, "Food", 1);
    REQUIRE(receipts.log(0).count == 1);
    REQUIRE(first(receipts, 0).name == "Food");
    REQUIRE(first(receipts, 0).quantity == 1);
    REQUIRE(first(receipts, 0).ticksLeft == ItemReceiptLog::kLifetime);
    REQUIRE(receipts.anyVisible(0));

    receipts.record(0, "Key", 1);
    receipts.record(0, "Rune D1", 1);
    REQUIRE(first(receipts, 0).name == "Rune D1");
    REQUIRE(receipts.log(0).entries[1].name == "Key");
    REQUIRE(receipts.log(0).entries[2].name == "Food");

    // A quantity of nought would read as nothing, so it reads as one.
    receipts.record(1, "Torch", 0);
    REQUIRE(first(receipts, 1).quantity == 1);

    // Only the four boxes have a log.
    receipts.record(9, "Key", 1);
    receipts.record(-1, "Key", 1);
    REQUIRE(receipts.log(9).count == 0);
    REQUIRE(receipts.log(-1).count == 0);
}

TEST_CASE("the log holds five receipts and the oldest gives way", "[receipt-log]") {
    ItemReceiptLog receipts;
    for (s32 i = 0; i < 6; ++i) {
        receipts.record(0, "Item" + std::to_string(i), 1);
    }
    REQUIRE(receipts.log(0).count == ItemReceiptLog::kMaxEntries);
    REQUIRE(first(receipts, 0).name == "Item5");
    REQUIRE(receipts.log(0).entries[ItemReceiptLog::kMaxEntries - 1].name == "Item1");
}

TEST_CASE("each player has their own log", "[receipt-log]") {
    ItemReceiptLog receipts;
    receipts.record(0, "Key", 1);
    REQUIRE(receipts.log(0).count == 1);
    REQUIRE(receipts.log(1).count == 0);
    REQUIRE_FALSE(receipts.anyVisible(1));
}

TEST_CASE("a long item name is cut where it is stored", "[receipt-log]") {
    ItemReceiptLog receipts;
    receipts.record(0, std::string(ItemReceiptLog::kNameCap + 8, 'A'), 1);
    REQUIRE(receipts.log(0).entries[0].name.size() == ItemReceiptLog::kNameCap);
}

TEST_CASE("receipts count down and expire on their own", "[receipt-log]") {
    ItemReceiptLog receipts;
    receipts.record(0, "Key", 1);
    receipts.record(1, "Apple", 1);

    receipts.tick(0, 60);
    REQUIRE(receipts.log(0).entries[0].ticksLeft == ItemReceiptLog::kLifetime - 60);
    REQUIRE(receipts.log(1).entries[0].ticksLeft == ItemReceiptLog::kLifetime); // untouched

    receipts.tick(0, ItemReceiptLog::kLifetime - 61); // one tick of life left (540 - 539 = 1)
    REQUIRE(receipts.log(0).count == 1);
    receipts.tick(0, 1);
    REQUIRE(receipts.log(0).count == 0);
    REQUIRE_FALSE(receipts.anyVisible(0));

    // tickAll ages every box, and a tick past the end of life leaves nothing behind.
    receipts.record(2, "Torch", 1);
    receipts.tickAll(ItemReceiptLog::kLifetime + 1);
    for (s32 player = 0; player < ItemReceiptLog::kPlayers; ++player) {
        REQUIRE(receipts.log(player).count == 0);
    }
}

TEST_CASE("entries compact down, newest first, as older ones expire", "[receipt-log]") {
    ItemReceiptLog receipts;
    receipts.record(0, "Old", 1);
    receipts.tick(0, ItemReceiptLog::kLifetime - 30);
    receipts.record(0, "New", 1);
    REQUIRE(receipts.log(0).count == 2);
    receipts.tick(0, 31);
    REQUIRE(receipts.log(0).count == 1);
    REQUIRE(first(receipts, 0).name == "New");
}

TEST_CASE("an entry fades only over its last second", "[receipt-log]") {
    ItemReceiptLog receipts;
    receipts.record(0, "Key", 1);
    REQUIRE(receipts.fade(0, 0) == 1.0f);

    receipts.tick(0, ItemReceiptLog::kLifetime - ItemReceiptLog::kFadeTicks);
    REQUIRE(receipts.fade(0, 0) == 1.0f); // the last tick before the fade

    receipts.tick(0, ItemReceiptLog::kFadeTicks / 2);
    REQUIRE(receipts.fade(0, 0) == 0.5f);

    REQUIRE(receipts.fade(0, 9) == 0.0f); // no such entry
}

TEST_CASE("clearing drops every box", "[receipt-log]") {
    ItemReceiptLog receipts;
    for (s32 player = 0; player < ItemReceiptLog::kPlayers; ++player) {
        receipts.record(player, "Key", 1);
    }
    receipts.clear();
    for (s32 player = 0; player < ItemReceiptLog::kPlayers; ++player) {
        REQUIRE(receipts.log(player).count == 0);
        REQUIRE_FALSE(receipts.anyVisible(player));
    }
}
```

- [x] **Step 4: Register the test file**

In `tests/CMakeLists.txt`, immediately after `game/hud/PickupHudTests.cpp` (line 574):

```cmake
    game/hud/PickupHudTests.cpp
    game/hud/ItemReceiptLogTests.cpp
```

- [x] **Step 5: Build and confirm the red**

```powershell
$o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
$o | Select-String -Pattern "error|FAILED" | Select-Object -First 30
$o | Select-Object -Last 2
"exit=$LASTEXITCODE"
```

Expected red (§13, §17): the first run may fail at CMake regeneration — re-run the same command. Then expect `LNK2019`/`LNK1120` unresolved externals naming `ItemReceiptLog::record`/`tick`/`log`/…, `exit=-1`. If instead the *test file* fails to compile with `C2039`/`C2027` on a member name, the header in Step 1 is missing that member — fix the header, not the test.

- [x] **Step 6: Format the new files** — `& $cf -i src/game/hud/ItemReceiptLog.h tests/game/hud/ItemReceiptLogTests.cpp` (new untracked files, format whole).

---

### Task 2: Implement the log's bookkeeping and make the tests pass

**Files:**

- Create: `src/game/hud/ItemReceiptLog.cpp`
- Modify: `src/game/CMakeLists.txt` (add `hud/ItemReceiptLog.cpp` after `hud/ItemReceiptLog.h`)
- Test: `tests/game/hud/ItemReceiptLogTests.cpp` (unchanged this task)

- [x] **Step 1: Write the implementation**

`src/game/hud/ItemReceiptLog.cpp`:

```cpp
#include "game/hud/ItemReceiptLog.h"

#include <algorithm>
#include <utility>

namespace gdl::game {

namespace {
// Returned by `log()` for a player outside the four boxes. Not `constexpr`: `Entry` holds a
// `std::string`, so `PlayerLog` is not a literal type.
const ItemReceiptLog::PlayerLog kNoLog{};
} // namespace

ItemReceiptLog::PlayerLog* ItemReceiptLog::slot(s32 player) {
    return player < 0 || static_cast<usize>(player) >= kPlayers ? nullptr
                                                                : &m_players[static_cast<usize>(player)];
}

const ItemReceiptLog::PlayerLog* ItemReceiptLog::slot(s32 player) const {
    return player < 0 || static_cast<usize>(player) >= kPlayers ? nullptr
                                                                : &m_players[static_cast<usize>(player)];
}

void ItemReceiptLog::record(s32 player, std::string_view name, u16 quantity) {
    PlayerLog* const log = slot(player);
    if (log == nullptr) {
        return;
    }
    // Newest at the front; at the cap the shift writes over the oldest instead of growing.
    const usize count = std::min(log->count + 1, kMaxEntries);
    for (usize i = count - 1; i > 0; --i) {
        log->entries[i] = std::move(log->entries[i - 1]);
    }
    log->entries[0] = Entry{};
    log->entries[0].name.assign(name.substr(0, kNameCap));
    log->entries[0].quantity = quantity == 0 ? 1 : quantity;
    log->count = count;
}

void ItemReceiptLog::tick(s32 player, u32 ticks) {
    PlayerLog* const log = slot(player);
    if (log == nullptr) {
        return;
    }
    usize kept = 0;
    for (usize i = 0; i < log->count; ++i) {
        Entry& entry = log->entries[i];
        entry.ticksLeft = static_cast<u16>(static_cast<u32>(entry.ticksLeft) > ticks
                                               ? entry.ticksLeft - ticks
                                               : 0);
        if (entry.ticksLeft == 0) {
            continue;
        }
        if (kept != i) {
            log->entries[kept] = std::move(entry);
        }
        ++kept;
    }
    log->count = kept;
}

void ItemReceiptLog::tickAll(u32 ticks) {
    for (PlayerLog& log : m_players) {
        usize kept = 0;
        for (usize i = 0; i < log.count; ++i) {
            Entry& entry = log.entries[i];
            entry.ticksLeft = static_cast<u16>(static_cast<u32>(entry.ticksLeft) > ticks
                                                   ? entry.ticksLeft - ticks
                                                   : 0);
            if (entry.ticksLeft == 0) {
                continue;
            }
            if (kept != i) {
                log.entries[kept] = std::move(entry);
            }
            ++kept;
        }
        log.count = kept;
    }
}

f32 ItemReceiptLog::fade(s32 player, usize index) const {
    const PlayerLog* const log = slot(player);
    if (log == nullptr || index >= log->count) {
        return 0.0f;
    }
    const u16 left = log->entries[index].ticksLeft;
    return left > kFadeTicks ? 1.0f : static_cast<f32>(left) / static_cast<f32>(kFadeTicks);
}

bool ItemReceiptLog::anyVisible(s32 player) const {
    const PlayerLog* const log = slot(player);
    return log != nullptr && log->count > 0;
}

const ItemReceiptLog::PlayerLog& ItemReceiptLog::log(s32 player) const {
    const PlayerLog* const found = slot(player);
    return found != nullptr ? *found : kNoLog;
}

void ItemReceiptLog::clear() {
    m_players = {};
}

void ItemReceiptLog::draw(Canvas& canvas, s32 player, f32 width, const TextPainter& text) const {
    const PlayerLog* const entries = slot(player);
    if (entries == nullptr || entries->count == 0 || !text.ready()) {
        return;
    }
    const s32 lineHeight = text.lineHeight(kTextScale);
    const f32 right =
        width - kEdgeMargin - static_cast<f32>(std::max(player, 0)) * (kPanelWidth + kPlayerGap);
    const f32 left = right - kPanelWidth;
    const f32 panelHeight =
        static_cast<f32>(entries->count) * static_cast<f32>(lineHeight) + 2.0f * kPadding;

    // The panel fades with the entry that is on its way out, so the whole corner goes with it.
    const f32 backdrop = fade(player, entries->count - 1);
    canvas.fill(Rect{left, kTopMargin, kPanelWidth, panelHeight},
                Color{0, 0, 0, static_cast<u8>(static_cast<f32>(kBackdropAlpha) * backdrop)});

    TextStyle style;
    style.scale = kTextScale;
    const s32 textLimit = static_cast<s32>(kPanelWidth) - 2 * static_cast<s32>(kPadding);
    for (usize i = 0; i < entries->count; ++i) {
        const Entry& entry = entries->entries[i];
        std::string line = entry.name;
        if (entry.quantity > 1) {
            line += " x" + std::to_string(entry.quantity);
        }
        while (!line.empty() && text.measure(line, kTextScale) > textLimit) {
            if (line.size() > 3 && text.measure(line.substr(0, line.size() - 3) + "...",
                                                kTextScale) <= textLimit) {
                line = line.substr(0, line.size() - 3) + "...";
                break;
            }
            line.pop_back();
        }
        style.color = Color::white().withAlpha(
            static_cast<u8>(255.0f * fade(player, i)));
        text.draw(canvas, static_cast<s32>(left + kPadding),
                  static_cast<s32>(kTopMargin + kPadding) +
                      static_cast<s32>(i) * lineHeight,
                  line, style);
    }
}

} // namespace gdl::game
```

Notes for the executor:

- `Entry{}` resets `ticksLeft` to `kLifetime`, so `record` does not set it again.
- `tick` and `tickAll` share their loop on purpose? No — `tickAll` deliberately walks every box without the `slot()` bounds dance so the per-frame call stays cheap and branch-free. If clang-tidy objects to the duplication, extract a file-local `ageEntries(PlayerLog&, u32)` and have both call it; do **not** make `tickAll` call `tick(i, …)` four times through the bounds check.
- `Color::white().withAlpha(...)` is the existing helper (`src/engine/math/Math.h:63`).
- `text.ready()` guard: `TextPainter::draw` calls `GDL_VERIFY(ready(), …)`, which aborts the process, so a HUD drawn before the font is bound must not reach it.
- The ellipsis loop keeps the line inside `kPanelWidth - 2*kPadding` without ever drawing a glyph the font may lack.

- [x] **Step 2: Register the `.cpp`**

In `src/game/CMakeLists.txt`, after the line added in Task 1:

```cmake
    hud/ItemReceiptLog.h
    hud/ItemReceiptLog.cpp
```

- [x] **Step 3: Build (expect the CMake-regeneration failure on the first try, then green)**

```powershell
$o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
$o | Select-String -Pattern "error|FAILED|CMake Error" | Select-Object -First 30
$o | Select-Object -Last 2
"exit=$LASTEXITCODE"
```

If the output names `CMake Error at external/APCpp/...` (§17), run the identical command again. Expected: `Linking CXX executable bin\tests.exe`, `exit=0`. Confirm `build\windows-ninja-debug\bin\tests.exe`'s `LastWriteTime` moved before trusting any run.

- [x] **Step 4: Run the new tests**

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[receipt-log]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed" | Select-Object -Last 4
```

Expected: `All tests passed (… assertions in 8 test cases)`, `exit=0`.

- [x] **Step 5: Format** — `& $cf -i src/game/hud/ItemReceiptLog.cpp`, then re-run Step 3's build and Step 4's test command. Expected `exit=0` both times.

---

### Task 3: Layout, fade and "draws nothing" as draw assertions

**Files:**

- Modify: `tests/game/hud/ItemReceiptLogTests.cpp` (append three cases before `} // namespace`)

The harness is the one the sibling HUD tests use: `test::FakeRenderDevice` records every `Canvas` draw with its texture and vertices (`tests/FakeRenderDevice.h:33-41`, `:81` `whiteTexture()`), and `Canvas::fill` draws through `device.whiteTexture()` (`src/engine/ui/Canvas.cpp:45-48`). Glyphs come back tagged with the font sheet's texture (`TextPainter.cpp:60`).

- [x] **Step 1: Add the includes** to `tests/game/hud/ItemReceiptLogTests.cpp` (keep the existing blocks):

```cpp
#include <algorithm>
#include <span>

#include "engine/assets/BitmapFont.h"
#include "engine/math/Math.h"
#include "engine/ui/Canvas.h"
#include "engine/ui/TextPainter.h"

#include "FakeRenderDevice.h"
```

- [x] **Step 2: Add a shared fixture above `} // namespace`**

```cpp
/** A font, a sheet and a canvas, so the log's own drawing can be inspected. */
struct ReceiptCanvas {
    test::FakeRenderDevice device;
    const BitmapFont font = BitmapFont::fromGlyphs(10, 4, {{'A', 6, 0, 0}, {'B', 8, 6, 0}});
    const test::FakeTexture sheet{32, 16};
    TextPainter text;

    ReceiptCanvas() { text.setFont(&font, &sheet); }

    void paint(const ItemReceiptLog& receipts, s32 player, f32 width) {
        device.draws.clear();
        Canvas canvas;
        canvas.begin(device, Mat4{1.0f});
        receipts.draw(canvas, player, width, text);
        canvas.end();
    }

    std::span<const test::RecordedDraw> draws() const { return device.draws; }

    /** The backdrop fill: the only draw taken from the device's white texture. */
    const test::RecordedDraw* backdrop() const {
        const auto found =
            std::ranges::find_if(device.draws, [this](const test::RecordedDraw& d) {
                return d.texture == &device.whiteTexture();
            });
        return found == device.draws.end() ? nullptr : &*found;
    }

    usize glyphDraws() const {
        return static_cast<usize>(std::ranges::count_if(
            device.draws, [this](const test::RecordedDraw& d) { return d.texture == &sheet; }));
    }
};

f32 lowestX(const test::RecordedDraw& draw) {
    f32 left = 1.0e9f;
    for (const auto& vertex : draw.vertices) {
        left = std::min(left, vertex.position.x);
    }
    return left;
}

f32 highestX(const test::RecordedDraw& draw) {
    f32 right = -1.0e9f;
    for (const auto& vertex : draw.vertices) {
        right = std::max(right, vertex.position.x);
    }
    return right;
}

f32 highestY(const test::RecordedDraw& draw) {
    f32 top = 1.0e9f;
    for (const auto& vertex : draw.vertices) {
        top = std::min(top, vertex.position.y);
    }
    return top;
}
```

- [x] **Step 3: Add the three draw cases**

```cpp
TEST_CASE("the receipt panel sits in the top-right corner", "[receipt-log]") {
    ReceiptCanvas stage;
    ItemReceiptLog receipts;
    receipts.record(0, "AB", 1);
    stage.paint(receipts, 0, 512.0f);

    const test::RecordedDraw* panel = stage.backdrop();
    REQUIRE(panel != nullptr);
    CHECK(highestX(*panel) == 512.0f - ItemReceiptLog::kEdgeMargin);
    CHECK(lowestX(*panel) == 512.0f - ItemReceiptLog::kEdgeMargin - ItemReceiptLog::kPanelWidth);
    CHECK(highestY(*panel) == ItemReceiptLog::kTopMargin);
    CHECK(stage.glyphDraws() > 0); // the item's own name is drawn from the font sheet

    // A second player's panel sits one panel and a gap to the left, never overlapping.
    receipts.record(1, "AB", 1);
    stage.paint(receipts, 1, 512.0f);
    const test::RecordedDraw* second = stage.backdrop();
    REQUIRE(second != nullptr);
    CHECK(highestX(*second) == 512.0f - ItemReceiptLog::kEdgeMargin -
                                    ItemReceiptLog::kPanelWidth - ItemReceiptLog::kPlayerGap);

    // Four players all fit on the 512-wide canvas: the leftmost panel keeps a positive left edge.
    receipts.record(2, "AB", 1);
    receipts.record(3, "AB", 1);
    stage.paint(receipts, 3, 512.0f);
    const test::RecordedDraw* fourth = stage.backdrop();
    REQUIRE(fourth != nullptr);
    CHECK(lowestX(*fourth) > 0.0f);
}

TEST_CASE("the receipt panel and its text fade together", "[receipt-log]") {
    ReceiptCanvas stage;
    ItemReceiptLog receipts;
    receipts.record(0, "AB", 1);

    stage.paint(receipts, 0, 512.0f);
    const test::RecordedDraw* panel = stage.backdrop();
    REQUIRE(panel != nullptr);
    REQUIRE(panel->vertices.size() > 3);
    CHECK(panel->vertices[0].color.a == ItemReceiptLog::kBackdropAlpha);
    CHECK(panel->vertices[0].color.r == 0);
    const auto glyphs =
        std::ranges::find_if(stage.draws(), [&stage](const test::RecordedDraw& d) {
            return d.texture == &stage.sheet;
        });
    REQUIRE(glyphs != stage.draws().end());
    CHECK(glyphs->vertices[0].color.a == 255);

    // Halfway through the last second, both are at half strength.
    receipts.tick(0, ItemReceiptLog::kLifetime - ItemReceiptLog::kFadeTicks / 2);
    stage.paint(receipts, 0, 512.0f);
    panel = stage.backdrop();
    REQUIRE(panel != nullptr);
    CHECK(panel->vertices[0].color.a == ItemReceiptLog::kBackdropAlpha / 2);
}

TEST_CASE("an empty or expired receipt log draws nothing", "[receipt-log]") {
    ReceiptCanvas stage;
    ItemReceiptLog receipts;
    stage.paint(receipts, 0, 512.0f);
    REQUIRE(stage.device.draws.empty());

    receipts.record(0, "AB", 1);
    receipts.tick(0, ItemReceiptLog::kLifetime + 1);
    stage.paint(receipts, 0, 512.0f);
    REQUIRE(stage.device.draws.empty());
}
```

- [x] **Step 4: Build, then run**

Build (Ground rules command), then:

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[receipt-log]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed" | Select-Object -Last 4
```

Expected: `All tests passed (… assertions in 11 test cases)`, `exit=0`. If the backdrop is not found, check that `draw` calls `canvas.fill` **inside** `canvas.begin()`/`end()` and that `ReceiptCanvas::paint` clears `device.draws` first.

- [x] **Step 6: Format the changed test lines** (Ground rules script).

---

### Task 4: The first writer — `ReceivedItemApplier` reports who took what, and logs it

**Files:**

- Modify: `src/game/party/ReceivedItemApplier.h` (`ReceivedApplication`, lines 28-33)
- Modify: `src/game/party/ReceivedItemApplier.cpp` (`applyReceivedItem` lines 38-91; `applyPendingReceipts` lines 93-116)
- Modify: `tests/game/party/ReceivedItemApplierTests.cpp` (append cases before `} // namespace`, line 199)

- [x] **Step 1: Write the failing tests**

Append to `tests/game/party/ReceivedItemApplierTests.cpp` (the `Pair` fixture above already builds two recipients, `a` standing and `b` fallen unless stated):

```cpp
TEST_CASE("an application names the item and the recipients it reached",
          "[archipelago][receipts][applier]") {
    Pair both(true);
    const auto key = both.apply(idOf("Key"));
    CHECK(key.name == "Key");
    CHECK(key.taken == std::vector<usize>{0, 1});

    Pair full(true);
    full.a.progress().inventory.keys = 9; // a full ring of keys takes no more
    const auto partial = full.apply(idOf("Key"));
    CHECK(partial.applied == 1);
    CHECK(partial.taken == std::vector<usize>{1}); // recipient 0 could not take it

    Pair none(true);
    none.a.progress().inventory.keys = 9;
    none.b.progress().inventory.keys = 9;
    const auto lost = none.apply(idOf("Key"));
    CHECK(lost.applied == 0);
    CHECK(lost.taken.empty());

    // A flag item reaches everyone, even the fallen recipient.
    Pair pair; // the second is fallen
    const auto shard = pair.apply(archipelago::kShardItemBase, /*flagOnly=*/true);
    CHECK(shard.name == "Mirror Shard - Town");
    CHECK(shard.taken == std::vector<usize>{0, 1});

    // An id the table does not know has no name and reaches nobody.
    const auto unknown = pair.apply(999999);
    CHECK(unknown.name.empty());
    CHECK(unknown.taken.empty());
}

TEST_CASE("a receipt the applier grants is written to that player's log",
          "[archipelago][receipts][applier]") {
    ArchipelagoClient::resetSessionForTest();
    ArchipelagoClient client;
    client.markActive();
    ArchipelagoClient::ingestItemClearForTest();
    client.bindCheckedSession("seed", 1);
    client.loadReceivedLedger("");
    ArchipelagoClient::ingestItemReceivedForTest(idOf("Key"));
    client.pumpReceipts();

    std::array<PlayerRuntime, 2> players;
    players[0].actor.spawn(0, players[0].actor.save(), nullptr, Vec3{0.0f}, 0.0f);
    players[1].actor.spawn(1, players[1].actor.save(), nullptr, Vec3{0.0f}, 0.0f);
    PartyHud hud;
    const ClassDataSet classes;
    applyPendingReceipts(players, hud, classes, true);

    REQUIRE(hud.receipts().log(0).count == 1);
    CHECK(hud.receipts().log(0).entries[0].name == "Key");
    CHECK(hud.receipts().log(0).entries[0].ticksLeft == ItemReceiptLog::kLifetime);
    REQUIRE(hud.receipts().log(1).count == 1); // the second member took it too
    ArchipelagoClient::resetSessionForTest();
}

TEST_CASE("a receipt nobody could take is not logged, and neither is a departed member's",
          "[archipelago][receipts][applier]") {
    ArchipelagoClient::resetSessionForTest();
    ArchipelagoClient client;
    client.markActive();
    ArchipelagoClient::ingestItemClearForTest();
    client.bindCheckedSession("seed", 1);
    client.loadReceivedLedger("");
    ArchipelagoClient::ingestItemReceivedForTest(idOf("Key"));
    client.pumpReceipts();

    std::array<PlayerRuntime, 1> players;
    players[0].departed = true; // nobody to give it to
    PartyHud hud;
    const ClassDataSet classes;
    applyPendingReceipts(players, hud, classes, true);
    CHECK(hud.receipts().log(0).count == 0);

    // Now a member who cannot take it: the key ring is full, so it is dropped and not logged.
    players[0].departed = false;
    players[0].actor.save().progress().inventory.keys = 9;
    applyPendingReceipts(players, hud, classes, true);
    CHECK(hud.receipts().log(0).count == 0);
    ArchipelagoClient::resetSessionForTest();
}
```

Add `#include "game/hud/PartyHud.h"` to the test file's `game/...` include block if it is not already reachable through `game/party/ReceivedItemApplier.h` (it is — `ReceivedItemApplier.h:13` includes it — so no include is needed; add it only if the build says otherwise).

- [x] **Step 2: Build and confirm the red**

```powershell
$o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
$o | Select-String -Pattern "error|FAILED" | Select-Object -First 30
"exit=$LASTEXITCODE"
```

Expected red: `C2039: 'taken': is not a member of 'gdl::game::ReceivedApplication'` (or `receipts`), `exit=2`.

- [x] **Step 3: Extend `ReceivedApplication`**

In `src/game/party/ReceivedItemApplier.h`, replace the struct at lines 28-33 with:

```cpp
/** What applying one item did. */
struct ReceivedApplication {
    std::vector<usize> carded; ///< indices of the recipients whose pickup card should show
    std::vector<usize> taken;  ///< indices of every recipient the item reached, card or not
    std::string_view card;     ///< the card texture, when `carded` is not empty
    std::string_view name;     ///< the Archipelago item's own name, for the receipt log
    usize applied = 0;         ///< recipients the item went to
    usize dropped = 0;         ///< recipients it could not go to: consumed and logged
};
```

`applied` keeps its name and meaning — existing tests assert it (D3).

- [x] **Step 4: Fill in `taken` and `name` in `applyReceivedItem`**

In `src/game/party/ReceivedItemApplier.cpp`:

Immediately after the mapping null-check block (after the closing `}` of `if (mapping == nullptr) { … }`, line 46):

```cpp
    result.name = mapping->name; // the Archipelago name, not the card or record it renders as
```

In the `item.flagOnly` branch, after the existing `for (usize i = 0; …)` that fills `carded`:

```cpp
    if (item.flagOnly) {
        result.card = kFlagItemCard; // the flag itself is already set; only the card is left
        for (usize i = 0; i < recipients.size(); ++i) {
            result.carded.push_back(i);
            result.taken.push_back(i); // everyone is told: the receipt log reads this list
        }
        return result;
    }
```

In the main loop, right after `++result.applied;` (line 76):

```cpp
        ++result.applied;
        result.taken.push_back(i);
```

- [x] **Step 5: Record the receipt — the first of the log's two writers**

In `applyPendingReceipts`, replace the card loop at the end of the pending-item loop (lines 111-114):

```cpp
    for (const archipelago::PendingItem& item : pending) {
        const ReceivedApplication done = applyReceivedItem(recipients, item, classes, autoActivate);
        for (const usize index : done.carded) {
            hud.pickups().addCard(recipients[index].player, done.card);
        }
        // The receipt log rides alongside the card: one line per recipient the item reached,
        // named as the Archipelago item rather than the card it rendered as.
        for (const usize index : done.taken) {
            hud.receipts().record(recipients[index].player, done.name, 1);
        }
    }
```

- [x] **Step 6: Build — expect it to fail on `hud.receipts()`**

`hud.receipts()` does not exist until Task 5, so this build is a legitimate intermediate red (`C2039: 'receipts': is not a member of 'gdl::game::PartyHud'`). Two options; pick the first unless the developer says otherwise:

- **Preferred:** do Task 5 Step 1 (add the `receipts()` accessor and the `m_receipts` member to `PartyHud.h`) now, then come back here and continue at Step 7. The two tasks land together in one build.
- Alternative: keep Task 4's writer edit staged in the working tree, run only the `taken`/`name` tests after Task 5, and accept one intermediate red build.

- [x] **Step 7: Build green, then run the applier tags**

```powershell
$o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
$o | Select-String -Pattern "error|FAILED" | Select-Object -First 30
"exit=$LASTEXITCODE"
```

Then, one tag per command (§11):

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[receipts]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed" | Select-Object -Last 4
```

Expected: `All tests passed`, `exit=0` — the 41 existing cases **unchanged** plus the 4 new ones (45 cases). Repeat with `"[receipt-log]"` (still 11 passing) and `"[applier]"`.

- [x] **Step 8: Confirm no existing test was touched**

```powershell
git --no-pager diff --stat -- tests
git --no-pager diff -- tests/game/party/ReceivedItemApplierTests.cpp | Select-String "^-"
```

Expected: the only `-` lines are the replaced card-loop lines in the *source* file; the test diff shows no removed lines.

- [x] **Step 9: Format the changed lines** (Ground rules script; `CMakeLists.txt` is excluded by the filter).

---

### Task 5: `PartyHud` owns, clears and steps the log

**Files:**

- Modify: `src/game/hud/PartyHud.h` (include block lines 11-20; accessors near lines 88-92; member near line 108)
- Modify: `src/game/hud/PartyHud.cpp` (`clear()` lines 59-73; add `drawReceipts` after `drawStatus` at line 124)
- Modify: `tests/game/hud/PartyHudTests.cpp` (append before `} // namespace`)

- [x] **Step 1: Add the member and accessors to `PartyHud.h`**

In the `game/hud/...` include block (alphabetical, before `game/hud/HelpMessages.h`):

```cpp
#include "game/hud/ItemReceiptLog.h"
```

After the `pickups()` / `help()` accessors (lines 88-91):

```cpp
    /** The top-right log of what Archipelago has just handed out. Display only: nothing in the
     * simulation reads it, and it is deliberately outside `Simulation` so it stays out of the
     * native-state digest (see appendDigest). */
    ItemReceiptLog& receipts() { return m_receipts; }
    const ItemReceiptLog& receipts() const { return m_receipts; }
    /** Ages every box by `ticks`; call it once per frame with the frame's ticks. */
    void stepReceipts(s32 ticks) { m_receipts.tickAll(static_cast<u32>(std::max(ticks, 0))); }
    /** Draws every box that has something up, in the top-right of a `width`-wide canvas. */
    void drawReceipts(Canvas& canvas, const TextPainter& text, f32 width) const;
```

Next to `Simulation m_sim;` (line 108):

```cpp
    Simulation m_sim;
    ItemReceiptLog m_receipts;
```

Do **not** add `receipts` to `struct Simulation` (D1) — `PartyHud.cpp:351` reflects that struct with `digest.fields<6>` and a seventh member will not compile.

- [x] **Step 2: Clear it with the rest of the HUD**

In `src/game/hud/PartyHud.cpp`, in `clear()` (line 59), after `m_sim.pickups.clear();`:

```cpp
    m_sim.pickups.clear();
    m_receipts.clear();
```

- [x] **Step 3: Implement `drawReceipts`**

In `src/game/hud/PartyHud.cpp`, immediately after `drawStatus` ends (line 124):

```cpp
void PartyHud::drawReceipts(Canvas& canvas, const TextPainter& text, f32 width) const {
    for (s32 player = 0; player < kPlayerCount; ++player) {
        if (m_receipts.anyVisible(player)) {
            m_receipts.draw(canvas, player, width, text);
        }
    }
}
```

`drawStatus` itself is **not** touched (D2).

- [x] **Step 4: Add the failing `PartyHud` cases**

Append to `tests/game/hud/PartyHudTests.cpp` before `} // namespace`:

```cpp
TEST_CASE("the receipt log clears with the hud and ages on its own step",
          "[game][screens][party-hud][receipt-log]") {
    PartyHud hud;
    hud.receipts().record(0, "Key", 1);
    hud.receipts().record(2, "Apple", 1);
    REQUIRE(hud.receipts().log(0).count == 1);
    REQUIRE(hud.receipts().log(2).count == 1);

    // One tick short of the end of life it is still up; the tick past it it is gone.
    hud.stepReceipts(ItemReceiptLog::kLifetime - 1);
    REQUIRE(hud.receipts().log(0).count == 1);
    hud.stepReceipts(1);
    REQUIRE(hud.receipts().log(0).count == 0);
    REQUIRE(hud.receipts().log(2).count == 0);

    // Level travel clears the whole HUD, and the log goes with it.
    hud.receipts().record(1, "Torch", 1);
    hud.clear();
    REQUIRE(hud.receipts().log(1).count == 0);
    REQUIRE_FALSE(hud.receipts().anyVisible(1));

    // A negative or oversized step cannot wrap the countdown around.
    hud.receipts().record(0, "Key", 1);
    hud.stepReceipts(-4);
    REQUIRE(hud.receipts().log(0).entries[0].ticksLeft == ItemReceiptLog::kLifetime);
    hud.stepReceipts(ItemReceiptLog::kLifetime + 1000);
    REQUIRE(hud.receipts().log(0).count == 0);
}
```

- [x] **Step 5: Build, then run**

Build (Ground rules command; expect a fan-out rebuild because `PartyHud.h` changed — §3). Then:

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[party-hud]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed" | Select-Object -Last 4
```

Expected: `All tests passed` (15 existing + 1 new = 16 cases), `exit=0`.

- [x] **Step 6: Prove the digest did not move**

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[scene-hud-native-digest]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed" | Select-Object -Last 4
```

Expected: `All tests passed` (5 cases), `exit=0`. Then:

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[party-hud-local-rewind]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed" | Select-Object -Last 4
```

Expected: `All tests passed` (1 case), `exit=0` — the log is outside `Simulation`, so the local-rewind digest comparison is byte-identical to the baseline.

- [x] **Step 7: Format the changed lines** (Ground rules script).

---

### Task 5B: The second writer — locally taken randomized items

**Files:**

- Modify: `src/game/level/ArchipelagoLocationChecks.h` (forward-declare `PartyHud`; add `logTakenPickupReceipt`)
- Modify: `src/game/level/ArchipelagoLocationChecks.cpp` (share the pickup→location resolution; add the writer)
- Modify: `src/game/party/PartyPickups.cpp` (`reportTakenLocation`, lines 124-133, and its two call sites at 413 and 430)
- Modify: `tests/game/level/ArchipelagoTakenPickupTests.cpp` (append cases before `} // namespace`, line 114)

An item the seed placed at a level location is handed over by the ordinary pickup path, never by the applier: `LevelWorld::replaceRunestone` (`src/game/level/LevelWorld.cpp:625`) and the chest/barrel overrides swap the *placed* item, and the player then picks it up through `PartyPickups::take`. That path already resolves the Archipelago identity — `checkTakenPickupLocation` maps the taken pickup to the chest that held it, the barrel that dropped it, or the floor instance it stands for (`ArchipelagoLocationChecks.cpp:52-64`). This task reuses that resolution instead of duplicating it, and reads the name from the scout cache (`ArchipelagoClient::assignedItemName`), which is populated for exactly the locations that were randomized — the overrides themselves resolve from that cache (`ArchipelagoClient.cpp:683-700`), so a location with no cached name was never randomized in the first place.

No double logging: a locally taken item reports its location with `obtained = true`, which records an expected echo so the server's copy is never applied (`ArchipelagoLocationChecks.cpp:36-38`), and the applier therefore logs nothing for it. A grant that hands over nothing (`obtained = false` — a chest destroyed with its item inside, a barrel that released Death, a barrel that kept its vanilla contents, the generic Archipelago model) logs nothing here and is logged later, when the echo arrives through Task 4's writer.

- [x] **Step 1: Write the failing tests**

Append to `tests/game/level/ArchipelagoTakenPickupTests.cpp`, reusing the file's existing `Session` and `OneBarrel` fixtures (`Session` already caches the assignment `"Apple"` for `kBarrelLocation` 29 and lists locations `[29,62]` as valid; `OneBarrel` builds a synthetic level with one item-holding barrel at instance 14):

```cpp
// The receipt log's second writer: what the party picks up in the world, named from the scout
// cache, with the same gates that stop the location check.
TEST_CASE("a taken swapped barrel item logs the seed's item to the taker's box",
          "[archipelago][barrel][taken-pickup][receipt-log]") {
    Session s;
    Session::barrelsOn();
    OneBarrel level("taken-swapped-log");
    REQUIRE(level.barrels.applyArchipelagoItem(kBarrelInstance, kSomeRecord, 0));
    level.barrels.noteReleased(0, kDroppedItem);

    PartyHud hud;
    logTakenPickupReceipt(hud, 1, "LEVELG1", level.chests, level.barrels, kDroppedItem, -1);

    REQUIRE(hud.receipts().log(1).count == 1); // the taker's box, not every box
    CHECK(hud.receipts().log(1).entries[0].name == "Apple");
    CHECK(hud.receipts().log(0).count == 0);
    CHECK(hud.receipts().log(2).count == 0);
    CHECK(s.pending().empty()); // the echo is swallowed: the applier will not log it again
}

TEST_CASE("a barrel that kept its vanilla contents logs nothing; its echo will",
          "[archipelago][barrel][taken-pickup][receipt-log]") {
    Session s;
    Session::barrelsOn();
    OneBarrel level("taken-unswapped-log"); // no applyArchipelagoItem: swapped() stays false
    level.barrels.noteReleased(0, kDroppedItem);

    PartyHud hud;
    logTakenPickupReceipt(hud, 0, "LEVELG1", level.chests, level.barrels, kDroppedItem, -1);
    CHECK(hud.receipts().log(0).count == 0);
}

TEST_CASE("a taken pickup logs nothing when barrel randomization is off",
          "[archipelago][barrel][taken-pickup][receipt-log]") {
    Session s;
    Session::barrelsOn("false");
    OneBarrel level("taken-toggle-off-log");
    REQUIRE(level.barrels.applyArchipelagoItem(kBarrelInstance, kSomeRecord, 0));
    level.barrels.noteReleased(0, kDroppedItem);

    PartyHud hud;
    logTakenPickupReceipt(hud, 0, "LEVELG1", level.chests, level.barrels, kDroppedItem, -1);
    CHECK(hud.receipts().log(0).count == 0);
}

TEST_CASE("a pickup at a location whose item is not scouted yet logs nothing",
          "[archipelago][barrel][taken-pickup][receipt-log]") {
    Session s;
    OneBarrel level("taken-unscouted-log");
    // The floor runestone at instance 466 is a valid location (62) with no cached assignment.
    PartyHud hud;
    logTakenPickupReceipt(hud, 0, "LEVELG1", level.chests, level.barrels, kOtherItem,
                          kRunestoneInstance);
    CHECK(hud.receipts().log(0).count == 0);
}

TEST_CASE("a pickup that is no location logs nothing, and no client logs nothing",
          "[archipelago][barrel][taken-pickup][receipt-log]") {
    OneBarrel level("taken-nothing-log"); // Breakables::bind needs no client
    PartyHud hud;
    {
        Session s;
        Session::barrelsOn();
        logTakenPickupReceipt(hud, 0, "LEVELG1", level.chests, level.barrels, kOtherItem, -1);
        CHECK(hud.receipts().log(0).count == 0); // no chest, no barrel, no floor instance
    }
    // ~Session has already called resetSessionForTest(): there is no client to ask.
    logTakenPickupReceipt(hud, 0, "LEVELG1", level.chests, level.barrels, kOtherItem,
                          kRunestoneInstance);
    CHECK(hud.receipts().log(0).count == 0); // nothing recorded, nothing thrown
}
```

Add `#include "game/hud/PartyHud.h"` to that file's `game/...` include block, above `game/level/ArchipelagoLocationChecks.h` (the block is sorted by path, and `game/hud/` sorts before `game/level/`).

- [x] **Step 2: Build and confirm the red**

```powershell
$o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
$o | Select-String -Pattern "error|FAILED" | Select-Object -First 30
"exit=$LASTEXITCODE"
```

Expected red: `C2039: 'logTakenPickupReceipt': is not a member of 'gdl::game'` (or `C3861: identifier not found`), `exit=2`.

- [x] **Step 3: Declare the writer**

In `src/game/level/ArchipelagoLocationChecks.h`, add the forward declaration next to the existing ones (after `class Chests;`):

```cpp
class Breakables;
class Chests;
class PartyHud;
```

and, after the `checkBarrelEnemyRelease` declaration, the new function:

```cpp
/** Records what a taken pickup handed the player into the HUD's receipt log: the Archipelago
 * name of the item at the location the pickup stands for, in `player`'s box. Records nothing
 * when the pickup stands for no location, when its type's randomization is off, when the barrel
 * kept its vanilla contents or otherwise handed over nothing (the seed's item still arrives by
 * echo, and that path logs it), when the item has not been scouted yet, or when there is no
 * client. Game thread only. */
void logTakenPickupReceipt(PartyHud& hud, s32 player, std::string_view levelName,
                           const Chests& chests, const Breakables& barrels, usize item,
                           int64_t placedInstance);
```

- [x] **Step 4: Share the resolution, then write the receipt**

In `src/game/level/ArchipelagoLocationChecks.cpp`, add `#include "game/hud/PartyHud.h"` to the `game/...` block, and inside the existing anonymous namespace (after `typeRandomizationOn`) the two shared helpers:

```cpp
// What a taken pickup stands for: the layout instance whose Archipelago location it reports,
// and whether the seed's item actually changed hands there.
struct StoodFor {
    int64_t instance = -1;
    bool obtained = false;
};

StoodFor stoodFor(const Chests& chests, const Breakables& barrels, usize item,
                  int64_t placedInstance, bool granted) {
    if (const auto chest = chests.instanceHolding(item)) {
        return {*chest, granted}; // a chest's item reports the chest's location
    }
    if (const auto barrel = barrels.instanceReleasing(item)) {
        return {*barrel, granted && barrels.swapped(*barrel)};
    }
    return {placedInstance, granted};
}

// The Archipelago location a layout instance stands for, gates included: null with no client,
// no matching location, or the type's randomization toggle off.
const archipelago::LocationInfo* locationOf(std::string_view levelName, int64_t instanceId) {
    auto* const client = archipelago::ArchipelagoClient::current();
    if (client == nullptr) {
        return nullptr;
    }
    const auto* const location =
        archipelago::ArchipelagoClient::findLocation(levelName, instanceId);
    return location != nullptr && typeRandomizationOn(*client, *location) ? location : nullptr;
}
```

Then replace the bodies of the two existing functions so they use the helpers — **same behaviour, same sends, same gates** (the existing cases in `ArchipelagoTakenPickupTests.cpp` and `ArchipelagoLocationCheckTests.cpp` are the contract and must pass unchanged):

```cpp
void checkLevelLocation(std::string_view levelName, int64_t instanceId, bool obtained) {
    const auto* const location = locationOf(levelName, instanceId);
    if (location == nullptr) {
        return;
    }
    // Every caller hands the player the location's item (a pickup, a spawned trap), so the
    // server's echo of it must not be applied a second time.
    archipelago::ArchipelagoClient::current()->checkLocation(location->archipelagoId, obtained);
}

void checkTakenPickupLocation(std::string_view levelName, const Chests& chests,
                              const Breakables& barrels, usize item, int64_t placedInstance,
                              bool granted) {
    const StoodFor stood = stoodFor(chests, barrels, item, placedInstance, granted);
    checkLevelLocation(levelName, stood.instance, stood.obtained);
}
```

(`stood.instance` may be -1; `findLocation` finds no location for it, exactly as before.)

Finally, the new writer at the end of the file:

```cpp
void logTakenPickupReceipt(PartyHud& hud, s32 player, std::string_view levelName,
                           const Chests& chests, const Breakables& barrels, usize item,
                           int64_t placedInstance) {
    const StoodFor stood = stoodFor(chests, barrels, item, placedInstance, /*granted=*/true);
    if (stood.instance < 0 || !stood.obtained) {
        return; // nothing of the seed's changed hands: the echo path will log it, if it ever does
    }
    const auto* const location = locationOf(levelName, stood.instance);
    if (location == nullptr) {
        return;
    }
    const std::string name =
        archipelago::ArchipelagoClient::current()->assignedItemName(location->archipelagoId);
    if (name.empty()) {
        return; // not scouted yet, so not randomized from this client's knowledge either
    }
    hud.receipts().record(player, name, 1);
}
```

- [x] **Step 5: Call it from the pickup path**

In `src/game/party/PartyPickups.cpp`, replace the file-local `reportTakenLocation` (lines 124-133):

```cpp
/** Reports the location a taken pickup stands for (a chest's, a barrel's or the floor
 * location's own); see checkTakenPickupLocation. The same resolution names the receipt the
 * player sees in the top-right log: what the seed put here, taken by this player. */
void reportTakenLocation(const LevelWorld& world, const Chests& chests, const Breakables& barrels,
                         const Pickup& pickup, PartyHud& hud, s32 player) {
    // The generic Archipelago model hands the player nothing, so the seed's item (when it is
    // ours) must still arrive by the server's echo.
    const bool granted = pickup.subtype != static_cast<s32>(ItemKind::NoEffect);
    const auto placedInstance =
        static_cast<int64_t>(world.placedItems().item(pickup.item).instance);
    checkTakenPickupLocation(world.ref().directoryName(), chests, barrels, pickup.item,
                             placedInstance, granted);
    logTakenPickupReceipt(hud, player, world.ref().directoryName(), chests, barrels, pickup.item,
                          placedInstance);
}
```

and its two call sites inside `PartyPickups::take`, both of which know the taker:

```cpp
        // line ~413, the gold/keys branch
        if (decision.accepted && decision.left.has_value()) {
            reportTakenLocation(services.world, services.fixtures.chests(),
                                services.fixtures.barrels(), pickup, services.hud,
                                players[pickup.collector].actor.player());
        }
```

```cpp
    // line ~430, after taking.took()
    reportTakenLocation(world, services.fixtures.chests(), services.fixtures.barrels(), pickup,
                        services.hud, runtime.actor.player());
```

`Services::hud` is the same `PartyHud` the card flow already uses (`services.hud.pickups().addCard`, line 401), and `pickup.collector` is the recipient for currency pickups too (`takeCurrency` publishes `pickup.collector` as the event recipient, line 180).

- [x] **Step 6: Build, then run the pickup and check tags** (one tag per command, §11)

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[taken-pickup]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed" | Select-Object -Last 4
```

Expected: `All tests passed` — the 12 existing cases **unchanged** plus the 5 new ones (17 cases), `exit=0`. Then run `"[death-release]"` (10), `"[check]"` (18), `"[receipt-log]"`, `"[barrel]"` (49), `"[chest]"` (7), `"[pickups]"` (52, 1 skipped) — each `All tests passed`, `exit=0`.

- [x] **Step 7: Confirm no existing test was touched**

```powershell
git --no-pager diff -- tests/game/level/ArchipelagoTakenPickupTests.cpp | Select-String "^-"
```

Expected: no output (additions only).

- [x] **Step 8: Format the changed lines** (Ground rules script).

---

### Task 6: Wire the tick and the draw into `PlayScene`

**Files:**

- Modify: `src/game/scenes/PlayScene.cpp:1324` (per-frame HUD step) and `:2122` (overlay draw)

- [x] **Step 1: Tick it with the other per-frame HUD countdowns**

In `src/game/scenes/PlayScene.cpp`, at line 1324:

```cpp
    m_hud.stepRelics(ticks);
    m_hud.stepReceipts(ticks);
    m_hud.stepHourglass(seconds, m_players);
```

- [x] **Step 2: Draw it in the overlay pass, over the boxes**

At line 2122 (`width` is in scope from line 2093, `m_messages.text()` is the same `TextPainter` the selectors and captions use):

```cpp
    if (!cut) {
        m_hud.drawStatus(m_canvas, m_players);
        m_hud.drawReceipts(m_canvas, m_messages.text(), width);
```

Notes:
- Keep it inside the `if (!cut)` block so the log hides behind the welcome letterbox with the status boxes, and behind `m_hudHidden` (the early `return` above at line 2110 already covers that).
- Do **not** add it to the `m_sim.gameOver` early-return branch at line 2100 — the run is over and the log is display state.
- `applyPendingReceipts` is already called at line 1503 on the same frame, so a receipt appears the frame it is applied (intent §8).

- [x] **Step 3: Build** (Ground rules command). Expected `exit=0`.

- [x] **Step 4: Run the scene/HUD regression tags** (one tag per command, §11):

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[party-hud]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed" | Select-Object -Last 4
```

Repeat with `"[receipt-log]"`, `"[receipts]"`, `"[hud]"`. Expected `All tests passed`, `exit=0` for each.

- [x] **Step 5: Run the scene that draws the HUD through `drawStatus`**

`tests/game/scenes/LegendsGameplayTests.cpp` calls `expected.drawStatus(canvas, scene.participants())` (line 130) and searches the scene's overlay for that vertex sequence (`std::search`, line 148) — extra draws after the boxes are fine, and Archipelago is off in that fixture so the log draws nothing. Run it (it is an `[assets]` case, so allow time and use a generous timeout):

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[legends][gameplay]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed" | Select-Object -Last 4
```

Expected: `All tests passed`, `exit=0`, matching the Task 0 baseline.

- [x] **Step 6: Format the changed lines** (Ground rules script).

---

### Task 7: Full regression over everything the change can reach

**Files:** none changed.

- [x] **Step 1: Rebuild** (Ground rules command), expected `exit=0`.

- [x] **Step 2: Run each tag in its own command** (§11), comparing against Task 0's baseline:

`"[receipt-log]"` · `"[receipts]"` · `"[applier]"` · `"[taken-pickup]"` · `"[death-release]"` · `"[check]"` · `"[barrel]"` · `"[chest]"` · `"[pickups]"` · `"[party-hud]"` · `"[party-hud-local-rewind]"` · `"[hud]"` · `"[scene-hud-native-digest]"` · `"[native-state-digest]"` · `"[selector]"` · `"[stop-time-hud]"` · `"[legends][gameplay]"` · `"[archipelago]"`

Template:

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[archipelago]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed" | Select-Object -Last 4
```

Expected: `All tests passed`, `exit=0` for each. `[archipelago]` is the wide one (≈240+ cases, a couple of minutes). Any failure not in the Task 0 baseline is a regression — apply the stash guard from "Ground rules" before anything else.

- [x] **Step 3: Lint what changed**

```powershell
$env:CLANG_TIDY = "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\Llvm\x64\bin\clang-tidy.exe"
python scripts/lint.py --changed origin/main --quick --profile fast
```

Expected: no findings in the new/changed files. Fix the code rather than adding an `eslint`/`clang-tidy` suppression.

- [x] **Step 4: Format check** — re-run the format script; `git --no-pager diff --stat -- src tests` should show only the intended files, and `git --no-pager diff -- src/game/CMakeLists.txt tests/CMakeLists.txt` should show exactly three added lines total.

- [x] **Step 5: In-game verification (manual; intent §8, spec §3)**

With Archipelago on, confirm: a chest/barrel item and a server-sent item each print a line top-right within the same frame; the line reads the **Archipelago** item name (e.g. `Key`, not the card art); five rapid receipts cap the corner at five lines with the oldest gone; a line is fully legible ~9 s, fades over the last ~1 s and is gone by ~10 s; in a second-player session each player's panel sits to the left of the previous one; with Archipelago **off**, the corner stays empty; pickup cards, sounds, inventory and saves behave exactly as before. Record pass/fail per point in the PR description.

---

### Task 8: Independent QA review (required before a PR by `AGENTS.md`)

Run the `qa-review` skill as a reviewer who did not write the change. Give it:

- `intent.md` §8 success measures and `spec.md` §1/§5 as the acceptance criteria, plus this plan's R1-R14 table.
- The diff: `git --no-pager diff origin/main...HEAD` (or `git --no-pager diff` while uncommitted).
- The new/changed test files.

Point the reviewer at the "Deviations" table and ask it to disprove each deviation, especially:

1. **D1** — is anything reading the log back, or does any rollback path now show a receipt that never happened in the rewound state?
2. **D3** — does `taken` ever disagree with `applied` (double counting, flag items, the `entrySave` second `takeItem` call at `ReceivedItemApplier.cpp:78-82`, which must **not** add a second log line)?
3. **R9 / R16** — can a vanilla (non-Archipelago) pickup ever reach `record`? Trace every caller of `ItemReceiptLog::record`: there must be exactly two (`applyPendingReceipts`, `logTakenPickupReceipt`), and both must be behind a client + location + toggle + scouted-name gate.
4. **R17 / double logging** — for one Archipelago item, does the party ever see two lines? Check the four hand-over shapes: swapped barrel taken, chest item taken, chest destroyed with the item inside, barrel that released Death. Also check `entrySave`'s second `takeItem` call (`ReceivedItemApplier.cpp:78-82`), which must not add a second line.
5. **Wrong recipient** — is the receipt logged for the player who actually took the item? `pickup.collector` vs `pickup.opener` (a chest opened by one player and its item taken by another), and the `chest.held` collector position in `PartyPickups::collectors`.
6. Frame cost: five rows × four players of glyph draws per frame — bounded, but confirm nothing allocates per frame beyond the `std::string line` in `draw`.

All `critical` and `high` findings must be resolved or explicitly accepted in writing before the PR. Record findings count, resolved count and accepted risks in the PR's QA Review section. Per §12, static inspection is fine for review; if the reviewer must build, it goes through `python scripts/devenv.py -- …`.

---

### Task 9: Commit (only when the developer wants commits)

```powershell
git add src/game/hud/ItemReceiptLog.h src/game/hud/ItemReceiptLog.cpp src/game/hud/PartyHud.h src/game/hud/PartyHud.cpp src/game/party/ReceivedItemApplier.h src/game/party/ReceivedItemApplier.cpp src/game/party/PartyPickups.cpp src/game/level/ArchipelagoLocationChecks.h src/game/level/ArchipelagoLocationChecks.cpp src/game/scenes/PlayScene.cpp src/game/CMakeLists.txt tests/game/hud/ItemReceiptLogTests.cpp tests/game/hud/PartyHudTests.cpp tests/game/party/ReceivedItemApplierTests.cpp tests/game/level/ArchipelagoTakenPickupTests.cpp tests/CMakeLists.txt Doc/11-23-2026_item-receipt-overlay/plan.md
git commit -m "feat(hud): log every Archipelago receipt in a fading top-right overlay" -m "Records each item Archipelago gives the party, per player, newest first, capped at five entries that live ~10 s and fade over their last second. Two writers, both named as the Archipelago item: applyPendingReceipts for items the server sends, and logTakenPickupReceipt for items the seed placed at a level location that the party picks up in the world. Every existing card, sound and save path is untouched. Ticked from PlayScene next to stepRelics and cleared with the HUD on level travel." -m "Jira: none (per the developer's instruction for this work)."
```

One conventional commit per PR (`AGENTS.md`). Rebase onto the latest `origin/main` before opening the PR. PR description must carry: the QA Review section (Task 8), the two public API additions (`ReceivedApplication::taken` / `::name`, `PartyHud::receipts()` / `stepReceipts()` / `drawReceipts()`), and the D8 scope statement.

---

## Do-not-touch

- `PartyHud::Simulation` and `PartyHud::appendDigest` / `digest.fields<6>` (`src/game/hud/PartyHud.cpp:351`) — the log stays out of the native-state fingerprint (D1). Do not bump the field count.
- `PartyHud::drawStatus` — its signature is used by `tests/game/scenes/LegendsGameplayTests.cpp:130` (D2).
- `ReceivedApplication::applied` — asserted by name in ~10 existing test assertions (D3).
- `PickupHud` and the card flow (`hud.pickups().addCard`, `PickupCard`, `PickupCount`) — the log rides alongside; nothing moves, replaces or gates a card (intent §5).
- `src/game/players/ItemPickup.cpp` and the rest of `src/game/level/*` — the grant itself never changes. Task 5B adds one *reporting* call beside the existing `checkTakenPickupLocation`; no pickup, chest or barrel behaviour moves.
- `checkLevelLocation` / `checkTakenPickupLocation` behaviour — Task 5B refactors them onto shared helpers, but the sends, gates and dedupe must stay byte-for-byte what the existing `[taken-pickup]`, `[death-release]` and `[check]` cases assert.
- `src/engine/ui/TextPainter.*`, `src/engine/ui/Canvas.*`, `src/engine/math/Math.h` — `TextStyle::color`, `Canvas::fill` and `Color::withAlpha` already do everything needed (D5). No engine change.
- `src/engine/archipelago/*` — no protocol, ledger, mapping or `PendingItem` change (spec §6). `assignedItemName()` and the scout cache already exist; nothing is added.
- Input, pausing and scene state: `PlaySceneMotion.cpp`, `SelectorInput`, `PowerupSelector`, `PlayScene.h` state — the log consumes no input and adds no state.
- Any existing test case or assertion (AGENTS.md).
- `CMakeLists.txt` formatting — never run clang-format over a CMake file (§14).

## Resolved open items

- **Scope (was D8): both writers are in.** The developer chose option (b) — an item the seed placed at a level location and the party picks up in the world is logged just like one the server sends. Task 5B covers it; the intent's "drawn from a randomized chest or barrel" case is no longer narrower than the intent says.
- **Panel geometry: re-derived for this game (D9).** The spec's numbers were sized for a 640-wide canvas; the virtual canvas is 512 × 384. Adopted: `kPanelWidth = 120`, `kPlayerGap = 4`, `kEdgeMargin = 4`, `kTopMargin = 44`, `kTextScale = 0.45`. Four panels then span x 16…508, and the panel (120 × ~78 px at y 44…122) clears the boss meter, the auto-save icon, the centred level-title band and the status boxes at y 304/320. Names ellipsize to roughly 12-14 characters at that scale. If the in-game check (Task 7 Step 5) still shows a collision, change the constants in `ItemReceiptLog.h` only — the draw tests assert against the constants and follow automatically.
- **One `std::string` per drawn row: kept, by decision.** Bounded at 20 short strings per frame, and only while receipts are visible (≤5 per player, ≤10 s). No pooling, no caching — revisit only if a frame profile asks.
- **The draw fixture: verified, no change.** `BitmapFont::fromGlyphs(s32 height, s32 spaceWidth, std::vector<BitmapGlyph>)` (`engine/assets/BitmapFont.h`), `test::FakeTexture(u32, u32)` (`tests/FakeRenderDevice.h:20`) and `TextPainter::setFont(const BitmapFont*, const Texture*)` all match what Task 3 writes.

## Execution log (carried out inline, 2026-11-23)

Tasks 0-8 are complete; Task 9 (commit) awaits the developer's go-ahead. Task 7 Step 5 (in-game
verification with Archipelago on) is **not done** — it needs a running game and a real seed, and
is left for product verification.

Baseline vs. after (all `All tests passed`, `exit=0`):

| Tag | Baseline | After |
|---|---|---|
| `[receipt-log]` | — (new) | 18 cases, 106 assertions |
| `[receipts]` | 41 / 177 | 44 / 198 |
| `[applier]` | 13 | 16 / 86 |
| `[taken-pickup]` | 12 / 77 | 17 / 109 |
| `[death-release]` | 10 / 72 | unchanged |
| `[check]` | 18 / 31 | unchanged |
| `[barrel]` | 49 / 302 | 54 / 334 (the 5 new cases carry `[barrel]`) |
| `[chest]` | 7 / 53 | unchanged |
| `[pickups]` | 52 (1 skipped) / 5944 | unchanged |
| `[party-hud]` | 15 / 6453 | 16 / 6462 |
| `[party-hud-local-rewind]` | 1 / 6176 | unchanged — the log is outside `Simulation` |
| `[hud]` | 25 | unchanged |
| `[scene-hud-native-digest]` | 5 / 1228 | unchanged — `digest.fields<6>` untouched |
| `[native-state-digest]` | 82 / 78493 | unchanged |
| `[selector]`, `[stop-time-hud]` | 10, 4 | unchanged |
| `[legends][gameplay]` | 1 passed, 3 skipped / 574 | unchanged |
| `[archipelago]` | 417 passed, 1 failed / 47446 | unchanged (see below) |

**Pre-existing failure, not a regression.** `[archipelago]` fails
`tests/game/level/ArchipelagoLevelWorldTests.cpp:384` (`CHECK(g1.record() == "APPLE")` for the
"Mirror Shard - Town" section of "a listed runestone becomes its assigned pickup"). Confirmed
pre-existing by stashing every change in `src` and `tests`, rebuilding, and re-running the case in
isolation: it fails identically on the baseline.

**Lint.** `scripts/lint.py --changed origin/main --quick --profile fast` reports five findings
across all touched files: four `portability-avoid-pragma-once` (the repo's convention — 416
instances project-wide) and one pre-existing `operator[]` warning on `PartyHud.h:91`, a line this
change did not touch. Nothing to fix.

### QA review (qa-review skill)

Findings: 1 high (resolved), 2 low (accepted).

- **HIGH — resolved — the backdrop faded with the oldest line, not the newest.**
  `ItemReceiptLog::draw` took its alpha from `fade(player, count - 1)`. Because entries are stored
  newest-first and age together, the oldest line reaches its fade window first, so the panel
  dimmed while a fresh line was still at full strength — and snapped back to full alpha when that
  oldest line expired. Visible as a pulsing corner. Fixed to `fade(player, 0)` (the strongest fade
  in the panel, since index 0 always has the most ticks left), with a new case,
  "the panel stays solid while a newer receipt is still fresh", which failed before the fix and
  passes after.
- **LOW — accepted — the log is not rewound by a local rewind.** `ItemReceiptLog` deliberately
  lives outside `PartyHud::Simulation`, so `saveLocal`/`restoreLocal` and the native-state digest
  ignore it. A receipt line can therefore stay on screen across a rollback that undid the pickup.
  Rationale: the log is display state (intent §6 — it changes nothing in the simulation), the
  rollback is a single-frame correction the player cannot see the difference in, and putting it in
  `Simulation` would change the native-state fingerprint (`digest.fields<6>`) that
  `[scene-hud-native-digest]` and `[party-hud-local-rewind]` pin.
- **LOW — accepted — lifetime is measured in ticks, not seconds.** 600 ticks is ~10 s at 60 fps.
  Rationale: it matches the HUD's other countdowns (`stepRelics`, `PickupHud`), which are ticked
  the same way from `PlayScene::advanceNative`.

Corrections made while executing (the plan's own snippets, not the shipped design):

- The plan's expiry case ticked `kLifetime - 60` after an earlier 60-tick step, which drops the
  entry a tick early. The shipped case ticks `kLifetime - 61` to leave exactly one tick of life.
- The plan's applier case constructed two `PlayerRuntime`s and expected two different boxes; a
  default `PlayerActor` reports `player() == 0` for all of them, so both receipts landed in box 0.
  The shipped case calls `actor.spawn(0, …)` / `actor.spawn(1, …)` first.
- The plan expected the flag item's name to be `"Mirror Shard"`; the table's first shard
  (`kShardItemBase`, 1084) is `"Mirror Shard - Town"` (`ProgressionItems.cpp:30`).
- `age(PlayerLog&, u32)` was extracted as a private helper of `ItemReceiptLog` (the plan
  anticipated this) so `tick` and `tickAll` share one compaction loop.
- The new `[taken-pickup]` cases were appended at the end of `ArchipelagoTakenPickupTests.cpp`,
  not inside its anonymous namespace — the file's existing cases live at file scope.
