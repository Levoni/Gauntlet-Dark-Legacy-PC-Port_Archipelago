> **Status: implemented 2026-11-08.** Deviations from the steps below: the scout wait (`echoInfoReady`, `connectedAtForTest`, the time argument of `pumpReceipts` and its timing tests) was removed per the developer; no commits were made by the agent.

# Archipelago Received Items Inventory Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use subagent-driven-development (recommended) or executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Items received from Archipelago take effect once on every eligible local party member, an item the player already got through an in-game pickup is not applied again when the server echoes it, and a chest reports its location when its item is picked up.

**Architecture:** The network callback only queues each receipt (item id plus its place in the slot's list) in a mutex-guarded inbox. A game-thread `pumpReceipts` feeds the inbox to a persisted `ReceivedLedger` (processed position, expected echoes, pending queue). The ledger drops replays (position already processed) and swallows one echo per expected echo. Each in-game location check that actually hands the player an own-world item records an expected echo before the check is sent. `PlayScene` drains the ledger's pending queue each frame and applies each item to every non-departed member through the existing `takeItem` rules (food skips fallen members, Death and Time Bomb become a Rotten Apple, only progression-priority items show a pickup card).

**Tech Stack:** C++20, Catch2, nlohmann::json, CMake + Ninja via `python scripts/devenv.py`, Windows/PowerShell.

Spec: `Doc/11-8-2026_archipelago-received-items-inventory/Spec.md` (FR-001 to FR-041, AC-1 to AC-23). Intent: `intent.md` in the same folder.

---

## Verification setup (read before building, from `Doc/verification-reference.md`)

All commands run from the repo root. Never run `cmake` or `ninja` directly; use `scripts/devenv.py`. Never trust the `execute_pwsh` wrapper's "Exit Code" line. Print `"exit=$LASTEXITCODE"` as the last statement and judge success on that plus the Catch2 or linker summary.

**Build the tests target** (verification-reference §3):
```powershell
$o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
$o | Select-String -Pattern "error|FAILED|LNK" | Select-Object -First 30
$o | Select-Object -Last 2
"exit=$LASTEXITCODE"
```
A clean build ends with `Linking CXX executable bin\tests.exe` and `exit=0`.

**Run tests** (capture first, then read the code; §7). Run each tag in its own command (§11):
```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[receipts]" 2>&1
"exit=$LASTEXITCODE"
$o | Select-String "All tests passed|failed|test cases"
```

**Expected TDD red (§10, §13):** a build that fails with `C2039` / `C2065` (exit 2) or `LNK2019` / `LNK1120` (exit -1) naming the new symbol is the expected red. A failing test shows a nonzero Catch2 exit (for example `exit=42`) with `N failed`.

**Cost notes:**
- `ArchipelagoClient.h` is included widely. Task 2 edits it exactly once and batches every header change (the `ProgressionItems.h` helper from Task 1 is also pulled in by it, so Task 1 and Task 2 headers trigger one big rebuild each at most). Do not touch these headers again after Task 2.
- `Chests.h` (Task 4) has a moderate fan-out. Edit it once.
- New test files require a `tests/CMakeLists.txt` line. Add them by hand. **Never run clang-format on a `CMakeLists.txt`** (§14).
- Tags: new tests use `[archipelago][receipts]`. Run `[receipts]` while developing and `[archipelago]` as the regression gate. Never run ctest or untagged `tests.exe` (§5, §6).
- The known failure `PlaySceneLocalRewindTests.cpp:109` (stack overflow, "Known pre-existing test failure") is unrelated. Ignore it.

**Existing tests are the API contract (AGENTS.md).** Task 4 changes when a chest reports its location. I searched `tests/` and found no test that asserts the chest-open check. If any `[archipelago]` or `[chests]` test goes red because of it, STOP and ask the developer for the exact phrase "I UNDERSTAND — this is a breaking change." before editing that test.

**Commits:** branch `feat/archipelago`. `Doc/verification-reference.md` says no Jira ticket is required for this work, so use `Jira: none` in the commit body (confirm if you want a ticket). Stage files by name. Never `git add .`.

**Formatting (changed lines only, never CMake; §14):**
```powershell
$cf = "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\Llvm\x64\bin\clang-format.exe"
foreach ($f in (git diff --name-only -- src tests)) {
  if ($f -notmatch '\.(cpp|h|hpp|cc)$') { continue }
  $r = @()
  foreach ($l in (git diff -U0 -- $f)) {
    if ($l -match '^@@ -\d+(?:,\d+)? \+(\d+)(?:,(\d+))? @@') {
      $s = [int]$Matches[1]; $c = if ($Matches[2]) { [int]$Matches[2] } else { 1 }
      if ($c -gt 0) { $r += "--lines=$s`:$($s + $c - 1)" }
    }
  }
  if ($r.Count) { & $cf -i @r $f }
}
```
New untracked files have no diff: format them whole with `& $cf -i <file>`.

---

## File Structure

Create:
- `src/engine/archipelago/ReceivedLedger.h` / `.cpp`: the persisted ledger (position, expected echoes, pending queue). Pure data, no APCpp.
- `src/game/party/ReceivedItemApplier.h` / `.cpp`: applies one pending item to a list of recipients; drains the pending queue for the scene.
- `tests/engine/archipelago/ReceivedLedgerTests.cpp`: ledger unit tests.
- `tests/game/party/ReceivedItemApplierTests.cpp`: applier unit tests.

Modify:
- `src/engine/archipelago/ProgressionItems.h`: add `isFlagItem`.
- `src/engine/archipelago/ArchipelagoClient.h` / `.cpp`: inbox, pump, ledger load/save, item lookup by id, `checkLocation(id, obtained)`.
- `src/game/level/ArchipelagoLocationChecks.cpp`: report with `obtained = true`.
- `src/game/level/Chests.h` / `.cpp`: `instanceHolding`, `reportsOnOpen`.
- `src/game/level/LevelFixtures.cpp`: report on open only when nothing can be picked up.
- `src/game/party/PartyPickups.cpp`: report a chest-held item as its chest's location.
- `src/game/scenes/PlayScene.cpp`: one call to drain and apply.
- `src/game/app/Gauntlet.cpp`: load and save the ledger file.
- `src/engine/CMakeLists.txt`, `src/game/CMakeLists.txt`, `tests/CMakeLists.txt`: register new files.
- `tests/engine/archipelago/ArchipelagoLocationCheckTests.cpp`, `tests/game/level/ChestsArchipelagoTests.cpp`: new cases.

---

## Task 1: The received-items ledger

Implements FR-020, FR-021 (ledger half), FR-021c, FR-022 (ledger half), FR-024, FR-025, FR-005 (position check for flag items). Pure engine code, no client yet.

**Files:**
- Modify: `src/engine/archipelago/ProgressionItems.h`
- Create: `src/engine/archipelago/ReceivedLedger.h`, `src/engine/archipelago/ReceivedLedger.cpp`
- Modify: `src/engine/CMakeLists.txt`, `tests/CMakeLists.txt`
- Test: `tests/engine/archipelago/ReceivedLedgerTests.cpp`

- [ ] **Step 1: Add the flag-item helper**

In `src/engine/archipelago/ProgressionItems.h`, directly after `inline constexpr int32_t kLevelItemCount = 51;` add:

```cpp
/** One past the last flag item id: the shards, realm unlocks and level unlocks are contiguous. */
inline constexpr int64_t kFlagItemEnd = kLevelItemBase + kLevelItemCount;
/** Whether `id` is a shard, realm-unlock or level-unlock item: a flag with no inventory effect. */
constexpr bool isFlagItem(int64_t id) {
    return id >= kShardItemBase && id < kFlagItemEnd;
}
```

- [ ] **Step 2: Register the files**

In `src/engine/CMakeLists.txt`, after the `archipelago/ProgressionState.cpp` line add:

```cmake
    archipelago/ReceivedLedger.h
    archipelago/ReceivedLedger.cpp
```

In `tests/CMakeLists.txt`, after the line `engine/archipelago/ArchipelagoLocationCheckTests.cpp` add:

```cmake
    engine/archipelago/ReceivedLedgerTests.cpp
```

- [ ] **Step 3: Write the failing tests**

Create `tests/engine/archipelago/ReceivedLedgerTests.cpp`:

```cpp
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "engine/archipelago/ProgressionItems.h"
#include "engine/archipelago/ReceivedLedger.h"

using namespace gdl::archipelago;

namespace {
constexpr int64_t kApple = 1010;
constexpr int64_t kBanana = 1012;

ReceivedLedger bound() {
    ReceivedLedger ledger;
    ledger.bindSession("seed", 1);
    return ledger;
}
} // namespace

TEST_CASE("a new receipt is queued once", "[archipelago][receipts]") {
    ReceivedLedger ledger = bound();
    CHECK(ledger.process({kApple, 1}));
    const auto pending = ledger.takePending();
    REQUIRE(pending.size() == 1);
    CHECK(pending[0].itemId == kApple);
    CHECK_FALSE(pending[0].flagOnly);
    CHECK(ledger.takePending().empty());
}

TEST_CASE("a position already processed is a replay and queues nothing", "[archipelago][receipts]") {
    ReceivedLedger ledger = bound();
    for (int64_t position = 1; position <= 3; ++position) {
        CHECK(ledger.process({kApple, position}));
    }
    CHECK(ledger.takePending().size() == 3);
    for (int64_t position = 1; position <= 3; ++position) {
        CHECK_FALSE(ledger.process({kApple, position}));
    }
    CHECK(ledger.takePending().empty());
    CHECK(ledger.process({kBanana, 4}));
    CHECK(ledger.takePending().size() == 1);
}

TEST_CASE("a flag item queues a card-only entry", "[archipelago][receipts]") {
    ReceivedLedger ledger = bound();
    REQUIRE(ledger.process({kShardItemBase, 1}));
    const auto pending = ledger.takePending();
    REQUIRE(pending.size() == 1);
    CHECK(pending[0].flagOnly);
}

TEST_CASE("an expected echo swallows the next receipt of that item exactly once",
          "[archipelago][receipts]") {
    ReceivedLedger ledger = bound();
    ledger.noteObtained(kApple);
    CHECK(ledger.echoCount(kApple) == 1);
    CHECK_FALSE(ledger.process({kApple, 1}));
    CHECK(ledger.echoCount(kApple) == 0);
    CHECK(ledger.takePending().empty());
    CHECK(ledger.process({kApple, 2})); // a second Apple is a real one
    CHECK(ledger.takePending().size() == 1);
}

TEST_CASE("an expected echo is only for its own item", "[archipelago][receipts]") {
    ReceivedLedger ledger = bound();
    ledger.noteObtained(kApple);
    CHECK(ledger.process({kBanana, 1}));
    CHECK(ledger.echoCount(kApple) == 1);
}

TEST_CASE("the position advances even when an echo is swallowed", "[archipelago][receipts]") {
    ReceivedLedger ledger = bound();
    ledger.noteObtained(kApple);
    ledger.process({kApple, 1});
    CHECK(ledger.processed() == 1);
    CHECK_FALSE(ledger.process({kApple, 1}));
}

TEST_CASE("a flag item records no expected echo", "[archipelago][receipts]") {
    ReceivedLedger ledger = bound();
    ledger.noteObtained(kShardItemBase);
    CHECK(ledger.echoCount(kShardItemBase) == 0);
}

TEST_CASE("the ledger round-trips through json", "[archipelago][receipts]") {
    ReceivedLedger saved = bound();
    saved.process({kApple, 1});
    saved.process({kShardItemBase, 2});
    saved.noteObtained(kBanana);

    ReceivedLedger loaded = bound();
    REQUIRE(loaded.loadJson(saved.toJson()));
    CHECK(loaded.processed() == 2);
    CHECK(loaded.echoCount(kBanana) == 1);
    const auto pending = loaded.takePending();
    REQUIRE(pending.size() == 2);
    CHECK(pending[0].itemId == kApple);
    CHECK(pending[1].flagOnly);
    CHECK_FALSE(loaded.process({kApple, 1})); // still a replay after the reload
}

TEST_CASE("a payload from another seed or slot is rejected", "[archipelago][receipts]") {
    ReceivedLedger saved = bound();
    saved.process({kApple, 1});

    ReceivedLedger otherSeed;
    otherSeed.bindSession("other", 1);
    CHECK_FALSE(otherSeed.loadJson(saved.toJson()));
    CHECK(otherSeed.processed() == 0);

    ReceivedLedger otherSlot;
    otherSlot.bindSession("seed", 2);
    CHECK_FALSE(otherSlot.loadJson(saved.toJson()));
}

TEST_CASE("binding a different session clears the ledger", "[archipelago][receipts]") {
    ReceivedLedger ledger = bound();
    ledger.process({kApple, 1});
    ledger.noteObtained(kBanana);
    ledger.bindSession("seed", 1); // same identity: kept
    CHECK(ledger.processed() == 1);
    ledger.bindSession("other", 1);
    CHECK(ledger.processed() == 0);
    CHECK(ledger.echoCount(kBanana) == 0);
    CHECK(ledger.takePending().empty());
}

TEST_CASE("an unparseable payload leaves the ledger untouched", "[archipelago][receipts]") {
    ReceivedLedger ledger = bound();
    ledger.process({kApple, 1});
    CHECK_FALSE(ledger.loadJson("not json"));
    CHECK_FALSE(ledger.loadJson(R"({"seed":"seed","slot":1,"processed":"x"})"));
    CHECK(ledger.processed() == 1);
}
```

- [ ] **Step 4: Run the build to verify it fails**

Run the build command from "Verification setup". Expected red: `fatal error C1083: Cannot open include file: 'engine/archipelago/ReceivedLedger.h'` naming the missing header (`exit=2`).

- [ ] **Step 5: Write the ledger**

Create `src/engine/archipelago/ReceivedLedger.h`:

```cpp
#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace gdl::archipelago {

/** One item the server sent: its id and its place in the slot's received-item list, from one. */
struct Receipt {
    int64_t itemId = 0;
    int64_t position = 0;
};

/** A receipt that passed the ledger and waits to be applied to the party. */
struct PendingItem {
    int64_t itemId = 0;
    /** A shard, realm unlock or level unlock: the flag is already set elsewhere, so only the
     * pickup card is left to show. */
    bool flagOnly = false;
    bool operator==(const PendingItem&) const = default;
};

/**
 * What has already been done with the items a multiworld sent. Tagged with the session
 * identity (seed + slot) it belongs to, shared by every save slot and new character, and
 * persisted next to the saves (see ArchipelagoClient). Game-thread only.
 *
 * A receipt is dropped when its position was already processed (the server replays the whole
 * list on every connection), and swallowed when the player already got that item through an
 * in-game pickup (the server echoes every own-world item back). Anything else becomes a
 * PendingItem for the party.
 */
class ReceivedLedger {
public:
    /** Binds the ledger to a session; clears everything when the session identity changes. */
    void bindSession(std::string seed, int slot);

    /** The player got one `itemId` from an own-world location in-game: expect one echo of it.
     * Flag items are ignored (their receipts only set flags). */
    void noteObtained(int64_t itemId);

    /** Classifies one receipt. True when it queued a PendingItem. */
    bool process(const Receipt& receipt);

    /** The queued items in receipt order; empties the queue. */
    std::vector<PendingItem> takePending();

    int64_t processed() const { return m_processed; }
    int echoCount(int64_t itemId) const;

    /** Serializes the session identity, position, expected echoes and queue to JSON text. */
    std::string toJson() const;

    /** Replaces the state from JSON text, but only when the payload's session identity matches
     * the bound one. True when applied; false when rejected or unparseable (state untouched). */
    bool loadJson(const std::string& text);

private:
    std::string m_seed;
    int m_slot = -1;
    int64_t m_processed = 0;
    std::map<int64_t, int> m_echoes;
    std::vector<PendingItem> m_pending;
};

} // namespace gdl::archipelago
```

Create `src/engine/archipelago/ReceivedLedger.cpp`:

```cpp
#include "engine/archipelago/ReceivedLedger.h"

#include <exception>
#include <utility>

#include <nlohmann/json.hpp>

#include "engine/archipelago/ProgressionItems.h"
#include "engine/core/Log.h"

namespace gdl::archipelago {

using Json = nlohmann::json;

void ReceivedLedger::bindSession(std::string seed, int slot) {
    if (seed != m_seed || slot != m_slot) {
        m_processed = 0;
        m_echoes.clear();
        m_pending.clear();
    }
    m_seed = std::move(seed);
    m_slot = slot;
}

void ReceivedLedger::noteObtained(int64_t itemId) {
    if (!isFlagItem(itemId)) {
        ++m_echoes[itemId];
    }
}

bool ReceivedLedger::process(const Receipt& receipt) {
    if (receipt.position <= m_processed) {
        return false; // replayed by the server on a (re)connection
    }
    m_processed = receipt.position;
    if (isFlagItem(receipt.itemId)) {
        m_pending.push_back({receipt.itemId, true});
        return true;
    }
    const auto echo = m_echoes.find(receipt.itemId);
    if (echo != m_echoes.end()) {
        if (--echo->second <= 0) {
            m_echoes.erase(echo);
        }
        return false; // the player already got this one in-game
    }
    m_pending.push_back({receipt.itemId, false});
    return true;
}

std::vector<PendingItem> ReceivedLedger::takePending() {
    return std::exchange(m_pending, {});
}

int ReceivedLedger::echoCount(int64_t itemId) const {
    const auto echo = m_echoes.find(itemId);
    return echo == m_echoes.end() ? 0 : echo->second;
}

std::string ReceivedLedger::toJson() const {
    Json root;
    root["seed"] = m_seed;
    root["slot"] = m_slot;
    root["processed"] = m_processed;
    Json echoes = Json::array();
    for (const auto& [item, count] : m_echoes) {
        echoes.push_back({{"item", item}, {"count", count}});
    }
    root["echoes"] = echoes;
    Json pending = Json::array();
    for (const PendingItem& entry : m_pending) {
        pending.push_back({{"item", entry.itemId}, {"flagOnly", entry.flagOnly}});
    }
    root["pending"] = pending;
    return root.dump(2) + "\n";
}

bool ReceivedLedger::loadJson(const std::string& text) {
    int64_t processed = 0;
    std::map<int64_t, int> echoes;
    std::vector<PendingItem> pending;
    try {
        const Json root = Json::parse(text);
        if (!root.is_object() || root.value("seed", std::string{}) != m_seed ||
            root.value("slot", -1) != m_slot) {
            return false; // another session's payload (expected, not an error)
        }
        processed = root.at("processed").get<int64_t>();
        for (const Json& entry : root.value("echoes", Json::array())) {
            const int count = entry.at("count").get<int>();
            if (count > 0) {
                echoes[entry.at("item").get<int64_t>()] = count;
            }
        }
        for (const Json& entry : root.value("pending", Json::array())) {
            pending.push_back(
                {entry.at("item").get<int64_t>(), entry.value("flagOnly", false)});
        }
    } catch (const std::exception& e) {
        log::warn("Archipelago: received-items payload unparseable: {}", e.what());
        return false; // leave the existing state untouched
    }
    m_processed = processed;
    m_echoes = std::move(echoes);
    m_pending = std::move(pending);
    return true;
}

} // namespace gdl::archipelago
```

- [ ] **Step 6: Build and run the ledger tests**

Run the build command (expect `exit=0`), then:
```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[receipts]" 2>&1
"exit=$LASTEXITCODE"
$o | Select-String "All tests passed|failed|test cases"
```
Expected: `All tests passed (...)`, `exit=0`. If `processed:"x"` does not throw in the "unparseable" test, `get<int64_t>()` on a string throws `nlohmann::json::type_error`, which is a `std::exception`; the test expects exactly that.

- [ ] **Step 7: Commit**

```powershell
git add src/engine/archipelago/ProgressionItems.h src/engine/archipelago/ReceivedLedger.h src/engine/archipelago/ReceivedLedger.cpp src/engine/CMakeLists.txt tests/CMakeLists.txt tests/engine/archipelago/ReceivedLedgerTests.cpp
git commit -m "feat: add the Archipelago received-items ledger" -m "Jira: none"
```

---

## Task 2: Client inbox, pump, ledger persistence and obtained credits

Implements FR-013, FR-020 to FR-025, FR-041 on the client (the scout wait was dropped; `pumpReceipts()` takes no time argument and `echoInfoReady` does not exist). **This task edits `ArchipelagoClient.h` once; make every header change in Step 2 before building.**

**Files:**
- Modify: `src/engine/archipelago/ArchipelagoClient.h`, `src/engine/archipelago/ArchipelagoClient.cpp`
- Test: `tests/engine/archipelago/ArchipelagoLocationCheckTests.cpp` (already in CMake)

### Anchors (verified against current source)

- `ArchipelagoClient.h`: `void checkLocation(int64_t locationId);` (public), `static void ingestItemReceivedForTest(int64_t itemId);`, the private `CheckedLocations m_checked;     // game thread only` line, and `static void onItemReceived(int64_t itemId, bool notifyPlayer);`.
- `ArchipelagoClient.cpp`: `checkLocation` (after `sendLocationCheck`), `bindCheckedSession`, `shutdown`, `onItemClear`, `onItemReceived`, `updateDebugInfo`, `getItemMapping`.

- [ ] **Step 1: Write the failing tests**

Append to `tests/engine/archipelago/ArchipelagoLocationCheckTests.cpp`. First add `#include <chrono>` with the other standard includes at the top, then at the end of the file:

```cpp
namespace {
using namespace std::chrono_literals;
constexpr int64_t kAppleItem = 1010;
constexpr int64_t kBananaItem = 1012;
constexpr int64_t kDeathItem = 1071;

/** A client one connection in, as APCpp leaves it: item-clear seen, session bound, ledger
 * loaded. connect() repeats the start of a (re)connection. */
struct ReceiptClient {
    ArchipelagoClient client;
    ReceiptClient() {
        ArchipelagoClient::resetSessionForTest();
        client.markActive();
        client.setArchipelagoModeSelected(true);
        client.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready);
        client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
        connect();
    }
    ~ReceiptClient() { ArchipelagoClient::resetSessionForTest(); }
    ReceiptClient(const ReceiptClient&) = delete;
    ReceiptClient& operator=(const ReceiptClient&) = delete;

    void connect() {
        ArchipelagoClient::ingestItemClearForTest();
        client.bindCheckedSession("seed", 1);
        client.loadReceivedLedger(""); // a first load marks the ledger loaded; later ones are no-ops
    }
    std::chrono::steady_clock::time_point later() const {
        return client.connectedAtForTest() + 6s;
    }
    /** Pumps long after connecting and returns the item ids that came out pending. */
    std::vector<int64_t> drain() {
        client.pumpReceipts(later());
        std::vector<int64_t> ids;
        for (const auto& item : client.takePendingItems()) {
            ids.push_back(item.itemId);
        }
        return ids;
    }
};
} // namespace

TEST_CASE("a live receipt is queued once and not again after a reconnect replay",
          "[archipelago][receipts]") {
    ReceiptClient rc;
    ArchipelagoClient::ingestItemReceivedForTest(kAppleItem);
    CHECK(rc.drain() == std::vector<int64_t>{kAppleItem});

    rc.connect(); // the server replays the whole list from the start
    ArchipelagoClient::ingestItemReceivedForTest(kAppleItem);  // position 1 again
    ArchipelagoClient::ingestItemReceivedForTest(kBananaItem); // position 2: new
    CHECK(rc.drain() == std::vector<int64_t>{kBananaItem});
}

TEST_CASE("receipts wait until the session is bound and the ledger is loaded",
          "[archipelago][receipts]") {
    ArchipelagoClient::resetSessionForTest();
    ArchipelagoClient client;
    client.markActive();
    ArchipelagoClient::ingestItemClearForTest();
    ArchipelagoClient::ingestItemReceivedForTest(kAppleItem);
    const auto later = client.connectedAtForTest() + 6s;

    client.pumpReceipts(later); // not bound yet
    CHECK(client.takePendingItems().empty());
    client.bindCheckedSession("seed", 1);
    client.pumpReceipts(later); // bound, ledger not loaded
    CHECK(client.takePendingItems().empty());
    client.loadReceivedLedger("");
    client.pumpReceipts(later); // the held receipt is processed now
    CHECK(client.takePendingItems().size() == 1);
    ArchipelagoClient::resetSessionForTest();
}

TEST_CASE("receipts wait up to five seconds for the scouts, then go on without them",
          "[archipelago][receipts]") {
    ReceiptClient rc;
    ArchipelagoClient::ingestSlotOptionForTest(ArchipelagoClient::kChestRandomizationKey, "true");
    ArchipelagoClient::ingestValidLocationsForTest("[1]"); // a chest location, not scouted yet
    ArchipelagoClient::ingestItemReceivedForTest(kAppleItem);
    const auto start = rc.client.connectedAtForTest();

    rc.client.pumpReceipts(start + 1s);
    CHECK(rc.client.takePendingItems().empty());
    rc.client.pumpReceipts(start + 6s);
    CHECK(rc.client.takePendingItems().size() == 1);
}

TEST_CASE("receipts do not wait once every scoutable location is answered",
          "[archipelago][receipts]") {
    ReceiptClient rc;
    ArchipelagoClient::ingestSlotOptionForTest(ArchipelagoClient::kChestRandomizationKey, "true");
    ArchipelagoClient::ingestValidLocationsForTest("[1]");
    rc.client.cacheAssignmentForTest(1, "Apple");
    ArchipelagoClient::ingestItemReceivedForTest(kAppleItem);
    rc.client.pumpReceipts(rc.client.connectedAtForTest() + 1s);
    CHECK(rc.client.takePendingItems().size() == 1);
}

TEST_CASE("receipts do not wait when the seed has nothing to scout", "[archipelago][receipts]") {
    ReceiptClient rc;
    ArchipelagoClient::ingestValidLocationsForTest("[]");
    ArchipelagoClient::ingestItemReceivedForTest(kAppleItem);
    rc.client.pumpReceipts(rc.client.connectedAtForTest());
    CHECK(rc.client.takePendingItems().size() == 1);
}

TEST_CASE("an own-world item obtained in-game has its echo swallowed once",
          "[archipelago][receipts]") {
    ReceiptClient rc;
    ArchipelagoClient::ingestValidLocationsForTest("[1]");
    rc.client.cacheAssignmentForTest(1, "Apple");
    rc.client.setSendObserverForTest([](int64_t) {});
    rc.client.checkLocation(1, /*obtained=*/true);

    ArchipelagoClient::ingestItemReceivedForTest(kAppleItem); // the echo
    ArchipelagoClient::ingestItemReceivedForTest(kAppleItem); // an Apple from another player
    CHECK(rc.drain() == std::vector<int64_t>{kAppleItem});
}

TEST_CASE("a check sent without obtaining the item leaves its echo to be applied",
          "[archipelago][receipts]") {
    ReceiptClient rc;
    ArchipelagoClient::ingestValidLocationsForTest("[1]");
    rc.client.cacheAssignmentForTest(1, "Apple");
    rc.client.setSendObserverForTest([](int64_t) {});
    rc.client.checkLocation(1); // a visit-style check
    ArchipelagoClient::ingestItemReceivedForTest(kAppleItem);
    CHECK(rc.drain() == std::vector<int64_t>{kAppleItem});
}

TEST_CASE("another player's item at a location does not expect an echo", "[archipelago][receipts]") {
    ReceiptClient rc;
    ArchipelagoClient::ingestValidLocationsForTest("[1]");
    rc.client.cacheAssignmentForTest(1, "Apple", /*player=*/2);
    rc.client.setSendObserverForTest([](int64_t) {});
    rc.client.checkLocation(1, true);
    ArchipelagoClient::ingestItemReceivedForTest(kAppleItem);
    CHECK(rc.drain() == std::vector<int64_t>{kAppleItem});
}

TEST_CASE("the echo of an own trap is swallowed and a trap from elsewhere is queued",
          "[archipelago][receipts]") {
    ReceiptClient rc;
    ArchipelagoClient::ingestValidLocationsForTest("[1]");
    rc.client.cacheAssignmentForTest(1, "Death");
    rc.client.setSendObserverForTest([](int64_t) {});
    rc.client.checkLocation(1, true);
    ArchipelagoClient::ingestItemReceivedForTest(kDeathItem); // echo of the Death that spawned
    ArchipelagoClient::ingestItemReceivedForTest(kDeathItem); // sent by another player
    CHECK(rc.drain() == std::vector<int64_t>{kDeathItem});
}

TEST_CASE("an expected echo survives a restart through the ledger file", "[archipelago][receipts]") {
    std::string saved;
    {
        ReceiptClient rc;
        ArchipelagoClient::ingestValidLocationsForTest("[1]");
        rc.client.cacheAssignmentForTest(1, "Apple");
        rc.client.setSendObserverForTest([](int64_t) {});
        rc.client.checkLocation(1, true);
        saved = rc.client.receivedLedgerJson();
    }
    // A fresh process: a new client binds the session and loads the saved file.
    ArchipelagoClient::resetSessionForTest();
    ArchipelagoClient client;
    client.markActive();
    ArchipelagoClient::ingestItemClearForTest();
    client.bindCheckedSession("seed", 1);
    REQUIRE(client.loadReceivedLedger(saved));
    ArchipelagoClient::ingestItemReceivedForTest(kAppleItem);
    client.pumpReceipts(client.connectedAtForTest() + 6s);
    CHECK(client.takePendingItems().empty());
    ArchipelagoClient::resetSessionForTest();
}

TEST_CASE("checkLevelLocation records an expected echo for the item it reports",
          "[archipelago][check][receipts]") {
    ReceiptClient rc;
    ArchipelagoClient::ingestSlotOptionForTest(ArchipelagoClient::kChestRandomizationKey, "true");
    ArchipelagoClient::ingestValidLocationsForTest("[1]");
    rc.client.cacheAssignmentForTest(1, "Apple");
    rc.client.setSendObserverForTest([](int64_t) {});
    gdl::game::checkLevelLocation("LEVELG1", 30); // location 1, as in the chest test above
    ArchipelagoClient::ingestItemReceivedForTest(kAppleItem);
    CHECK(rc.drain().empty());
}

TEST_CASE("findItemMappingById finds chest-content and progression items",
          "[archipelago][receipts]") {
    const ItemMapping* apple = ArchipelagoClient::findItemMappingById(kAppleItem);
    REQUIRE(apple != nullptr);
    CHECK(apple->name == "Apple");
    const ItemMapping* shard = ArchipelagoClient::findItemMappingById(kShardItemBase);
    REQUIRE(shard != nullptr);
    CHECK(shard->priority == ItemPriority::Progression);
    CHECK(ArchipelagoClient::findItemMappingById(999999) == nullptr);
}
```

The last two cases need `checkLevelLocation`; Task 3 makes the "records an expected echo" case pass. Leave it in now: it fails until Task 3 and is the red test for that task.

- [ ] **Step 2: Make all header changes**

In `src/engine/archipelago/ArchipelagoClient.h`:

1. Add `#include <chrono>` to the standard includes and `#include "engine/archipelago/ReceivedLedger.h"` after the `ProgressionState.h` include.
2. Replace the declaration and comment of `checkLocation`:

```cpp
    /**
     * The single guarded entry point for reporting a visited location. No-op unless Archipelago
     * mode is selected, the connection is authenticated (connectState() == Ready), and
     * locationId is a valid location in the seed. Sends at most once per session: a
     * CheckedLocations set (bound to the connection's seed/slot and persisted) dedupes, and the
     * id is recorded before the send so a checkpoint rewind cannot double-send. Game thread only.
     *
     * `obtained` is true only when the player was just handed this location's item in-game (it
     * was picked up, or a trap spawned). The first such check of a location whose assigned item
     * is one of ours records an expected echo of that item, before the send, so the server's
     * echo is not applied a second time. A check that does not hand over its item (a visit, a
     * beaten level) leaves `obtained` false and its item is applied when it arrives.
     */
    void checkLocation(int64_t locationId, bool obtained = false);
```

3. After `loadCheckedLocations` add:

```cpp
    /**
     * Loads the persisted received-items ledger. Only the first call per process counts (the
     * in-memory ledger is newer than any file), and it marks the ledger loaded even when the
     * file was missing or foreign, which releases the held receipts. An empty or foreign
     * payload leaves a fresh ledger. Returns true when a payload was applied. Call after the
     * session is bound. Game thread only.
     */
    bool loadReceivedLedger(const std::string& json);

    /** The received-items ledger as JSON, for the game layer to persist. Game thread only. */
    std::string receivedLedgerJson() const;

    /**
     * Feeds the receipts queued by the network thread through the ledger. Does nothing until
     * the connection's session is bound and the ledger is loaded, and, while the seed has
     * locations to scout, until their assignments have all arrived or five seconds have passed
     * since the connection started. Called once per frame from updateDebugInfo. Game thread only.
     */
    void pumpReceipts(std::chrono::steady_clock::time_point now);

    /** The items waiting to be applied to the party, in receipt order; empties the queue. They
     * stay queued (and persisted) while no scene asks for them. Game thread only. */
    std::vector<PendingItem> takePendingItems();

    /** The item mapping with Archipelago id itemId (chest-content or progression), or nullptr.
     * The pointer stays valid for the lifetime of the program. */
    static const ItemMapping* findItemMappingById(int64_t itemId);
```

4. Next to `ingestItemReceivedForTest` add:

```cpp
    /** TEST ONLY: when the current connection started, as pumpReceipts measures it. */
    std::chrono::steady_clock::time_point connectedAtForTest() const;
```

5. Private members, after `CheckedLocations m_checked;     // game thread only`:

```cpp
    ReceivedLedger m_received;   // game thread only
    bool m_ledgerLoaded = false; // game thread only
    // Receipts from the network thread, in server order. The position is counted since the
    // connection's item-clear, which reproduces the slot's append-only list.
    std::mutex m_inboxMutex;
    std::vector<Receipt> m_inbox;
    int64_t m_receiptCount = 0; // guarded by m_inboxMutex
    // Set on the game thread when the session is bound, reset on the network thread at every
    // (re)connection (onItemClear), like m_sessionBound.
    std::atomic<bool> m_receiptsBound{false};
    std::atomic<int64_t> m_connectedAtNs{0}; // steady-clock time of the last item-clear
```

6. Private helpers, before `static void onItemClear();`:

```cpp
    // Whether the location assignments needed to classify receipts are in, or waiting is over.
    bool echoInfoReady(std::chrono::steady_clock::time_point now) const;
    // Records the expected echo of the item this location holds, when it is one of ours.
    void noteLocalObtain(int64_t locationId);
```

- [ ] **Step 3: Run the build to verify it fails**

Run the build. Expected red: `LNK2019` / `LNK1120` naming `loadReceivedLedger`, `pumpReceipts`, `takePendingItems`, `findItemMappingById`, `connectedAtForTest` (declared, not defined), `exit=-1`.

- [ ] **Step 4: Implement in `ArchipelagoClient.cpp`**

Add `#include <chrono>` and `#include <unordered_map>` if absent. In the anonymous namespace (near `g_instance`) add:

```cpp
/** How long receipts wait for the location scouts before they are processed without them. */
constexpr std::chrono::seconds kEchoInfoWait{5};

std::chrono::steady_clock::time_point fromNs(int64_t ns) {
    return std::chrono::steady_clock::time_point{std::chrono::nanoseconds{ns}};
}
```

Replace `checkLocation` with:

```cpp
void ArchipelagoClient::checkLocation(int64_t locationId, bool obtained) {
    if (!m_archipelagoModeSelected || connectState() != ConnectState::Ready ||
        !isValidLocation(locationId)) {
        return;
    }
    if (!m_checked.add(locationId)) {
        return; // already sent this session
    }
    if (obtained) {
        noteLocalObtain(locationId); // before the send: the echo can never beat its credit
    }
    if (m_sendObserver) {
        m_sendObserver(locationId);
        return;
    }
    sendLocationCheck(locationId);
}

void ArchipelagoClient::noteLocalObtain(int64_t locationId) {
    const auto found = assignment(locationId);
    if (!found || found->player != ownSlot()) {
        return; // another player's item: nothing comes back to us
    }
    if (const ItemMapping* const mapping = getItemMapping(found->itemName)) {
        m_received.noteObtained(mapping->archipelagoId);
    }
}
```

Replace `bindCheckedSession` with:

```cpp
void ArchipelagoClient::bindCheckedSession(std::string seed, int slot) {
    m_received.bindSession(seed, slot);
    m_checked.bindSession(std::move(seed), slot);
    m_receiptsBound.store(true);
}
```

Add after `loadCheckedLocations`:

```cpp
bool ArchipelagoClient::loadReceivedLedger(const std::string& json) {
    if (m_ledgerLoaded) {
        return false; // the in-memory ledger is newer than the file
    }
    m_ledgerLoaded = true;
    return !json.empty() && m_received.loadJson(json);
}

std::string ArchipelagoClient::receivedLedgerJson() const {
    return m_received.toJson();
}

bool ArchipelagoClient::echoInfoReady(std::chrono::steady_clock::time_point now) const {
    if (validLocationsReceived()) {
        const auto ids = scoutableLocationIds();
        if (std::ranges::all_of(ids, [this](int64_t id) { return assignment(id).has_value(); })) {
            return true; // nothing to scout, or every scout answered
        }
    }
    return now - fromNs(m_connectedAtNs.load()) >= kEchoInfoWait;
}

void ArchipelagoClient::pumpReceipts(std::chrono::steady_clock::time_point now) {
    if (!m_receiptsBound.load() || !m_ledgerLoaded || !echoInfoReady(now)) {
        return;
    }
    std::vector<Receipt> batch;
    {
        const std::scoped_lock lock(m_inboxMutex);
        batch.swap(m_inbox);
    }
    for (const Receipt& receipt : batch) {
        m_received.process(receipt);
    }
}

std::vector<PendingItem> ArchipelagoClient::takePendingItems() {
    return m_received.takePending();
}

const ItemMapping* ArchipelagoClient::findItemMappingById(int64_t itemId) {
    static const std::unordered_map<int64_t, const ItemMapping*> byId = [] {
        std::unordered_map<int64_t, const ItemMapping*> table;
        for (const auto& [name, mapping] : getAllItemMappings()) {
            table.emplace(mapping.archipelagoId, &mapping);
        }
        for (const auto& [name, mapping] : getProgressionItemMappings()) {
            table.emplace(mapping.archipelagoId, &mapping);
        }
        return table;
    }();
    const auto found = byId.find(itemId);
    return found == byId.end() ? nullptr : found->second;
}

std::chrono::steady_clock::time_point ArchipelagoClient::connectedAtForTest() const {
    return fromNs(m_connectedAtNs.load());
}
```

In `shutdown()`, after `m_progression.reset();` add:

```cpp
    m_received = ReceivedLedger{};
    m_ledgerLoaded = false;
    m_receiptsBound.store(false);
    {
        const std::scoped_lock lock(m_inboxMutex);
        m_inbox.clear();
        m_receiptCount = 0;
    }
```

In `onItemClear()`, after `self->m_goalReported.store(false);` add:

```cpp
    // The server replays the whole item list from position one: restart the count and forget
    // receipts not yet pumped (they come again), and hold new ones until the session is rebound.
    self->m_receiptsBound.store(false);
    self->m_connectedAtNs.store(std::chrono::duration_cast<std::chrono::nanoseconds>(
                                    std::chrono::steady_clock::now().time_since_epoch())
                                    .count());
    {
        const std::scoped_lock lock(self->m_inboxMutex);
        self->m_inbox.clear();
        self->m_receiptCount = 0;
    }
```

In `onItemReceived`, directly after the `self == nullptr` guard add:

```cpp
    {
        const std::scoped_lock lock(self->m_inboxMutex);
        self->m_inbox.push_back({itemId, ++self->m_receiptCount});
    }
```

In `updateDebugInfo`, directly after `pollScouts();` add:

```cpp
    pumpReceipts(std::chrono::steady_clock::now());
```

Add `#include <algorithm>` if `std::ranges::all_of` is not already available in the file.

- [ ] **Step 5: Build and run**

Build (expect `exit=0`; this is the big header rebuild, several minutes). Then run each of:
```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[receipts]" 2>&1
"exit=$LASTEXITCODE"
$o | Select-String "FAILED|All tests passed|failed|test cases"
```
Expected: everything passes except `checkLevelLocation records an expected echo for the item it reports` (fixed in Task 3). The restart test is deliberately written to build its own loaded-from-file client; if `REQUIRE(restarted.client.receivedLedgerJson() != saved)` fails, the new client's empty ledger unexpectedly matches the saved text, which means `noteObtained` did not run: check `ownSlot()` (the test sets `kTestOwnSlot`, and `cacheAssignmentForTest` defaults to the same player).

- [ ] **Step 6: Run the archipelago regression and commit**

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[archipelago]" 2>&1
"exit=$LASTEXITCODE"
$o | Select-String "FAILED|All tests passed|failed|test cases"
```
Expected: only the one case above fails (it passes after Task 3). Then commit:

```powershell
git add src/engine/archipelago/ArchipelagoClient.h src/engine/archipelago/ArchipelagoClient.cpp tests/engine/archipelago/ArchipelagoLocationCheckTests.cpp
git commit -m "feat: queue and dedupe Archipelago received items in the client" -m "Jira: none"
```

---

## Task 3: Record an expected echo when a location hands over its item

Implements FR-021 (record on obtain) for every in-game route. `checkLevelLocation` is the one function the pickup, trap-chest and Death-statue paths already call.

**Files:**
- Modify: `src/game/level/ArchipelagoLocationChecks.cpp`, `src/game/level/ArchipelagoLocationChecks.h`
- Test: the case already added in Task 2 (`checkLevelLocation records an expected echo for the item it reports`)

- [ ] **Step 1: Confirm the red test**

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[check][receipts]" 2>&1
"exit=$LASTEXITCODE"
$o | Select-String "FAILED|All tests passed|failed|test cases"
```
Expected: `1 failed`, `exit=42` (the echo is queued because no credit was recorded).

- [ ] **Step 2: Implement**

In `src/game/level/ArchipelagoLocationChecks.cpp` change the send line:

```cpp
    if (location != nullptr && typeRandomizationOn(*client, *location)) {
        // Every caller hands the player the location's item (a pickup, a spawned trap), so the
        // server's echo of it must not be applied a second time.
        client->checkLocation(location->archipelagoId, /*obtained=*/true);
    }
```

In `src/game/level/ArchipelagoLocationChecks.h` extend the doc comment of `checkLevelLocation` with: `Callers report a location only when its item was just handed to the player in-game, so the check also records an expected echo of that item (see ArchipelagoClient::checkLocation).`

- [ ] **Step 3: Build, run, commit**

Build (expect `exit=0`; `.cpp` plus tests, fast). Run `"[check][receipts]"` (expect `All tests passed`, `exit=0`), then `"[archipelago]"` (expect `All tests passed`).

```powershell
git add src/game/level/ArchipelagoLocationChecks.cpp src/game/level/ArchipelagoLocationChecks.h
git commit -m "feat: expect the server echo of an item obtained in-game" -m "Jira: none"
```

---

## Task 4: Report a chest's location when its item is picked up

Implements FR-030 to FR-032 and FR-021b. Normal item chests report on pickup. Chests with nothing to pick up (a released Death, a bomb, an empty or gold chest) keep the open-time report.

**Files:**
- Modify: `src/game/level/Chests.h`, `src/game/level/Chests.cpp`, `src/game/level/LevelFixtures.cpp`, `src/game/party/PartyPickups.cpp`
- Test: `tests/game/level/ChestsArchipelagoTests.cpp` (already in CMake)

**Edit `Chests.h` once.**

- [ ] **Step 1: Write the failing tests**

Append to `tests/game/level/ChestsArchipelagoTests.cpp`:

```cpp
TEST_CASE("a chest is found by the dropped item it holds", "[archipelago][chests][receipts]") {
    Fixture fixture("chests-ap-held");
    CHECK_FALSE(fixture.chests.instanceHolding(7).has_value());
    fixture.chests.hold(0, 7); // chest 0 is the normal chest
    const auto found = fixture.chests.instanceHolding(7);
    REQUIRE(found.has_value());
    CHECK(*found == fixture.at(kNormal).instance);
    CHECK_FALSE(fixture.chests.instanceHolding(8).has_value());
}

TEST_CASE("only a chest with nothing to pick up reports its location when opened",
          "[archipelago][chests][receipts]") {
    Fixture fixture("chests-ap-report");
    Chests::Chest chest = fixture.at(kNormal);
    chest.held = -1;
    CHECK(Chests::reportsOnOpen(chest, /*explodes=*/false)); // nothing dropped: no pickup to wait for
    chest.held = 3;
    CHECK_FALSE(Chests::reportsOnOpen(chest, false)); // its item reports when picked up
    CHECK(Chests::reportsOnOpen(chest, /*explodes=*/true)); // a bomb chest has no pickup
}
```

- [ ] **Step 2: Run the build to verify it fails**

Build. Expected red: `C2039: 'instanceHolding': is not a member of 'gdl::game::Chests'` (`exit=2`).

- [ ] **Step 3: Add the Chests helpers**

In `src/game/level/Chests.h`, directly after the `void hold(usize chest, s32 item);` declaration add:

```cpp
    /** The layout instance of the open chest that holds dropped item number `item`, or nullopt
     * when no chest does. A picked-up chest item reports its chest's location through this. */
    std::optional<s32> instanceHolding(usize item) const;
    /** Whether a chest's location is reported the moment its lid is up: it holds nothing that
     * could be picked up (a released Death, a bomb, an empty or gold chest), so no pickup will
     * report it. Every other chest reports when its item is taken. */
    static bool reportsOnOpen(const Chest& chest, bool explodes) {
        return explodes || chest.held < 0;
    }
```

In `src/game/level/Chests.cpp`, after the `Chests::hold` definition add:

```cpp
std::optional<s32> Chests::instanceHolding(usize item) const {
    for (const Chest& chest : m_sim.chests) {
        if (chest.held >= 0 && static_cast<usize>(chest.held) == item) {
            return chest.instance;
        }
    }
    return std::nullopt;
}
```

- [ ] **Step 4: Use them in LevelFixtures**

In `src/game/level/LevelFixtures.cpp`, in `dispatchChestEvent`, replace the whole `case ChestEvent::Kind::Opened:` block with:

```cpp
    case ChestEvent::Kind::Opened: {
        // Decided before the chest is removed or detonated. A chest with an item in it reports
        // its location when that item is picked up (PartyPickups); this open-time report is
        // only for chests with nothing to pick up, trapped or not. dispatchChestEvent runs
        // only on the committed pass (the speculative rewind path calls publishChest instead),
        // so this never fires speculatively; the blast-chain detonation path never reaches
        // here either.
        const bool reportNow = Chests::reportsOnOpen(m_chests.chest(event.chest), event.explodes);
        if (event.explodes) {
            detonateChest(event.chest, event.visitor, players, events);
        } else if (m_chests.chest(event.chest).held < 0 &&
                   m_chests.chest(event.chest).subtype != Chests::kGoldChest) {
            // Native item_update checks the live pickup link, not the authored
            // contents record. A released Death leaves no pickup in the chest.
            m_chests.remove(event.chest);
        }
        if (reportNow) {
            checkLevelLocation(m_resources->world.ref().directoryName(),
                               m_chests.chest(event.chest).instance);
        }
        break;
    }
```

- [ ] **Step 5: Report a chest-held pickup as its chest in PartyPickups**

In `src/game/party/PartyPickups.cpp`, replace the `reportTakenLocation` helper (and its comment) with:

```cpp
/** Reports the location a taken pickup stands for: the chest it came out of, else the floor
 * location itself (barrel contents, runestone, legend, gargoyle key). checkLevelLocation
 * enforces the per-type toggle, seed validity and once-only dedupe, so a pickup that is not a
 * location, or whose toggle is off, sends nothing. */
void reportTakenLocation(const LevelWorld& world, const Chests& chests, const Pickup& pickup) {
    const std::string_view level = world.ref().directoryName();
    if (const auto chest = chests.instanceHolding(pickup.item)) {
        checkLevelLocation(level, *chest); // a chest's item reports the chest's location
        return;
    }
    checkLevelLocation(level, static_cast<int64_t>(world.placedItems().item(pickup.item).instance));
}
```

Update its two callers in `PartyPickups::take`:

```cpp
            reportTakenLocation(services.world, services.fixtures.chests(), pickup);
```
(the currency path, inside `if (decision.accepted && decision.left.has_value())`) and

```cpp
    reportTakenLocation(world, services.fixtures.chests(), pickup);
```
(the normal path, after `judgePickup` succeeded). `take` runs inside `world.collect(...)`, before `cleanupCollectedChests`, so the chest still holds the item when this runs.

- [ ] **Step 6: Build and run**

Build (expect `exit=0`; `Chests.h` has a moderate fan-out, so allow several minutes). Run:
```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[chests]" 2>&1
"exit=$LASTEXITCODE"
$o | Select-String "FAILED|All tests passed|failed|test cases"
```
then `"[archipelago]"` and `"[pickups]"` each separately. Expected: all pass. If any existing test fails, apply the "existing tests are the API contract" rule above (stop and ask).

- [ ] **Step 7: Manual check (cannot be automated without a full scene)**

The open-to-pickup flow crosses `LevelFixtures`, `PartyPickups` and a real scene. Verify once by hand after Task 6: in an Archipelago run, open a chest and walk away (no check sent: look for no `Sent location check` trace for it), then pick up the item (one check sent). Open a Death or bomb chest (check sent on open).

- [ ] **Step 8: Commit**

```powershell
git add src/game/level/Chests.h src/game/level/Chests.cpp src/game/level/LevelFixtures.cpp src/game/party/PartyPickups.cpp tests/game/level/ChestsArchipelagoTests.cpp
git commit -m "feat: report a chest location when its item is picked up" -m "Jira: none"
```

---

## Task 5: Apply pending items to the party

Implements FR-001 to FR-004, FR-010, FR-014, FR-015, FR-003 (food skips fallen members) and the scene wiring (FR-012, FR-013).

**Files:**
- Create: `src/game/party/ReceivedItemApplier.h`, `src/game/party/ReceivedItemApplier.cpp`
- Modify: `src/game/CMakeLists.txt`, `tests/CMakeLists.txt`, `src/game/scenes/PlayScene.cpp`
- Test: `tests/game/party/ReceivedItemApplierTests.cpp`

- [ ] **Step 1: Register the files**

In `src/game/CMakeLists.txt`, after the line `party/PartyPickups.cpp` add:

```cmake
    party/ReceivedItemApplier.h
    party/ReceivedItemApplier.cpp
```

In `tests/CMakeLists.txt`, after the line `game/party/PartyPickupsTests.cpp` add:

```cmake
    game/party/ReceivedItemApplierTests.cpp
```

- [ ] **Step 2: Write the failing tests**

Create `tests/game/party/ReceivedItemApplierTests.cpp`:

```cpp
#include <array>
#include <cstdint>

#include <catch2/catch_test_macros.hpp>

#include "engine/archipelago/ArchipelagoClient.h"
#include "engine/archipelago/ProgressionItems.h"
#include "engine/archipelago/ReceivedLedger.h"
#include "game/characters/CharacterSave.h"
#include "game/characters/ClassData.h"
#include "game/party/ReceivedItemApplier.h"

namespace {
using namespace gdl;
using namespace gdl::game;
using gdl::archipelago::ArchipelagoClient;
using gdl::archipelago::PendingItem;

int64_t idOf(const char* name) {
    const auto* mapping = ArchipelagoClient::getItemMapping(name);
    REQUIRE(mapping != nullptr);
    return mapping->archipelagoId;
}

/** Two characters, the first standing and the second fallen unless told otherwise. */
struct Pair {
    CharacterSave a;
    CharacterSave b;
    std::array<ReceivedRecipient, 2> recipients;
    ClassDataSet classes;
    explicit Pair(bool secondStanding = false) {
        a.progress().health = 100;
        b.progress().health = 100;
        recipients = {ReceivedRecipient{&a, 0, true}, ReceivedRecipient{&b, 1, secondStanding}};
    }
    ReceivedApplication apply(int64_t itemId, bool flagOnly = false) {
        return applyReceivedItem(recipients, PendingItem{itemId, flagOnly}, classes, true);
    }
};
} // namespace

TEST_CASE("the trap item ids match the item table", "[archipelago][receipts][applier]") {
    CHECK(idOf("Time Bomb") == 1070);
    CHECK(idOf("Death") == 1071);
    CHECK(idOf("Rotten Apple") == 1016);
}

TEST_CASE("a Key goes to every recipient, standing or fallen", "[archipelago][receipts][applier]") {
    Pair pair;
    const auto done = pair.apply(idOf("Key"));
    CHECK(pair.a.progress().inventory.keys == 1);
    CHECK(pair.b.progress().inventory.keys == 1);
    CHECK(done.applied == 2);
    CHECK(done.dropped == 0);
}

TEST_CASE("food reaches only standing recipients", "[archipelago][receipts][applier]") {
    Pair pair; // the second is fallen
    const auto done = pair.apply(idOf("Apple"));
    CHECK(pair.a.progress().health == 125);
    CHECK(pair.b.progress().health == 100);
    CHECK(done.applied == 1);
    CHECK(done.dropped == 1);
}

TEST_CASE("an item that cannot be taken is dropped for that recipient",
          "[archipelago][receipts][applier]") {
    Pair pair(/*secondStanding=*/true);
    pair.a.progress().inventory.keys = 9; // a full ring of keys
    const auto done = pair.apply(idOf("Key"));
    CHECK(pair.a.progress().inventory.keys == 9);
    CHECK(pair.b.progress().inventory.keys == 1);
    CHECK(done.applied == 1);
    CHECK(done.dropped == 1);
}

TEST_CASE("a Rotten Apple hurts but never takes the last point of health",
          "[archipelago][receipts][applier]") {
    Pair pair(true);
    pair.b.progress().health = 10;
    pair.apply(idOf("Rotten Apple"));
    CHECK(pair.a.progress().health < 100);
    CHECK(pair.a.progress().health >= 1);
    CHECK(pair.b.progress().health == 1);
}

TEST_CASE("a Death or Time Bomb from another player is a Rotten Apple",
          "[archipelago][receipts][applier]") {
    for (const char* trap : {"Death", "Time Bomb"}) {
        Pair pair(true);
        pair.apply(idOf(trap));
        CHECK(pair.a.progress().health < 100);
        CHECK(pair.a.progress().health >= 1);
        CHECK(pair.b.progress().health < 100);
    }
}

TEST_CASE("a fallen recipient takes no trap damage", "[archipelago][receipts][applier]") {
    Pair pair; // the second is fallen
    pair.apply(idOf("Death"));
    CHECK(pair.b.progress().health == 100);
}

TEST_CASE("only progression items show a card", "[archipelago][receipts][applier]") {
    Pair pair(true);
    const auto rune = pair.apply(idOf("Rune D1"));
    CHECK(rune.applied == 2);
    CHECK(rune.carded.size() == 2);
    CHECK_FALSE(rune.card.empty());

    Pair legend(true);
    const auto scimitar = legend.apply(idOf("Legend Scimitar"));
    CHECK(scimitar.applied == 2);
    CHECK(scimitar.carded.empty());

    Pair plain(true);
    CHECK(plain.apply(idOf("Key")).carded.empty());
}

TEST_CASE("a flag item shows a card to everyone and changes no save",
          "[archipelago][receipts][applier]") {
    Pair pair; // the second is fallen: the card goes to both
    const auto done = pair.apply(archipelago::kShardItemBase, /*flagOnly=*/true);
    CHECK(done.carded.size() == 2);
    CHECK_FALSE(done.card.empty());
    CHECK(done.applied == 0);
    CHECK(pair.a.progress().health == 100);
    CHECK(pair.a.progress().inventory.keys == 0);
}

TEST_CASE("an unknown item id does nothing", "[archipelago][receipts][applier]") {
    Pair pair(true);
    const auto done = pair.apply(999999);
    CHECK(done.applied == 0);
    CHECK(done.carded.empty());
    CHECK(pair.a.progress().inventory.keys == 0);
}
```

- [ ] **Step 3: Run the build to verify it fails**

Build. Expected red: `C1083: Cannot open include file: 'game/party/ReceivedItemApplier.h'` (`exit=2`).

- [ ] **Step 4: Write the applier**

Create `src/game/party/ReceivedItemApplier.h`:

```cpp
#pragma once

#include <span>
#include <string_view>
#include <vector>

#include "engine/archipelago/ReceivedLedger.h"
#include "engine/core/Types.h"

#include "game/characters/CharacterSave.h"
#include "game/characters/ClassData.h"
#include "game/hud/PartyHud.h"
#include "game/party/PlayerRuntime.h"

namespace gdl::game {

/** One character an Archipelago item can go to. */
struct ReceivedRecipient {
    CharacterSave* save = nullptr;
    s32 player = 0;        ///< the HUD box that shows the card
    bool standing = true;  ///< false for a fallen member
};

/** What applying one item did. */
struct ReceivedApplication {
    std::vector<usize> carded;  ///< indices of the recipients whose pickup card should show
    std::string_view card;      ///< the card texture, when `carded` is not empty
    usize applied = 0;          ///< recipients the item went to
    usize dropped = 0;          ///< recipients it could not go to: consumed and logged
};

/**
 * Applies one received item to every recipient by the pickup rules (takeItem). Food, a Death
 * or a Time Bomb (both come as a Rotten Apple) skip fallen members. A recipient who cannot take
 * the item (keys full, health full, a rune already held) loses it. Only progression-priority
 * items ask for a card; a flag-only item (shard, realm or level unlock) asks for one for
 * everyone and changes no save.
 */
ReceivedApplication applyReceivedItem(std::span<const ReceivedRecipient> recipients,
                                      const archipelago::PendingItem& item,
                                      const ClassDataSet& classes, bool autoActivate);

/** Drains the active Archipelago client's pending items and applies each to every member of
 * the party who has not departed, showing their cards. A no-op without a client or items. */
void applyPendingReceipts(std::span<PlayerRuntime> players, PartyHud& hud,
                          const ClassDataSet& classes, bool autoActivate);

} // namespace gdl::game
```

Create `src/game/party/ReceivedItemApplier.cpp`:

```cpp
#include "game/party/ReceivedItemApplier.h"

#include <optional>

#include "engine/archipelago/ArchipelagoClient.h"
#include "engine/core/Log.h"

#include "game/level/ArchipelagoItemTable.h"
#include "game/players/ItemPickup.h"

namespace gdl::game {

namespace {

constexpr int64_t kTimeBombItemId = 1070;
constexpr int64_t kDeathItemId = 1071;
constexpr std::string_view kPoisonApple = "GAPPLE"; ///< the Rotten Apple record
constexpr std::string_view kFlagItemCard = "FRUIT"; ///< the Apple art the flag items stand in as

/** The pickup a received item stands for, or nullopt when the table has no such record. A
 * Death or Time Bomb from another player is a Rotten Apple instead of a spawned trap. */
std::optional<ItemOffer> offerFor(const archipelago::ItemMapping& mapping) {
    const bool trap = mapping.archipelagoId == kTimeBombItemId || mapping.archipelagoId == kDeathItemId;
    const std::string_view record = trap ? kPoisonApple : std::string_view{mapping.recordName};
    const s32 index = findArchipelagoItem(record);
    if (index < 0) {
        return std::nullopt;
    }
    const ItemInfo& info = archipelagoItemInfos()[static_cast<usize>(index)];
    return ItemOffer{info.subtype, info.value, info.properties, static_cast<f32>(info.activeOn)};
}

bool skipsFallen(const ItemOffer& offer) {
    return offer.kind == static_cast<s32>(ItemKind::Food);
}

} // namespace

ReceivedApplication applyReceivedItem(std::span<const ReceivedRecipient> recipients,
                                      const archipelago::PendingItem& item,
                                      const ClassDataSet& classes, bool autoActivate) {
    ReceivedApplication result;
    const auto* const mapping = archipelago::ArchipelagoClient::findItemMappingById(item.itemId);
    if (mapping == nullptr) {
        log::warn("Archipelago: received unknown item {}; ignored", item.itemId);
        return result;
    }
    if (item.flagOnly) {
        result.card = kFlagItemCard; // the flag itself is already set; only the card is left
        for (usize i = 0; i < recipients.size(); ++i) {
            result.carded.push_back(i);
        }
        return result;
    }
    const auto offer = offerFor(*mapping);
    if (!offer) {
        log::warn("Archipelago: no pickup record for item {} ({}); ignored", item.itemId,
                  mapping->name);
        return result;
    }
    const bool showsCard = mapping->priority == archipelago::ItemPriority::Progression;
    for (usize i = 0; i < recipients.size(); ++i) {
        const ReceivedRecipient& recipient = recipients[i];
        if (recipient.save == nullptr || (skipsFallen(*offer) && !recipient.standing)) {
            ++result.dropped;
            continue;
        }
        const ClassStats* const stats = classes.stats(recipient.save->character);
        const ItemTaking taking = takeItem(*recipient.save, *offer,
                                           stats != nullptr ? stats->powerupTime : 1.0f,
                                           autoActivate);
        if (!taking.took()) {
            ++result.dropped;
            log::trace("Archipelago: {} could not take item {}", recipient.player, mapping->name);
            continue;
        }
        ++result.applied;
        if (showsCard) {
            result.carded.push_back(i);
            result.card = taking.card;
        }
    }
    return result;
}

void applyPendingReceipts(std::span<PlayerRuntime> players, PartyHud& hud,
                          const ClassDataSet& classes, bool autoActivate) {
    auto* const client = archipelago::ArchipelagoClient::current();
    if (client == nullptr) {
        return;
    }
    const auto pending = client->takePendingItems();
    if (pending.empty()) {
        return;
    }
    std::vector<ReceivedRecipient> recipients;
    for (PlayerRuntime& runtime : players) {
        if (!runtime.departed) {
            recipients.push_back({&runtime.actor.save(), static_cast<s32>(runtime.actor.player()),
                                  runtime.life == PlayerLife::Standing});
        }
    }
    for (const archipelago::PendingItem& item : pending) {
        const ReceivedApplication done = applyReceivedItem(recipients, item, classes, autoActivate);
        for (const usize index : done.carded) {
            hud.pickups().addCard(recipients[index].player, done.card);
        }
    }
}

} // namespace gdl::game
```

- [ ] **Step 5: Wire it into PlayScene**

In `src/game/scenes/PlayScene.cpp`, add the include after `#include "game/party/PlayerPowerups.h"`:

```cpp
#include "game/party/ReceivedItemApplier.h"
```

and directly after the `refreshProgression();` call (the line before `if (relicCeremonyOn()) {`) add:

```cpp
    applyPendingReceipts(m_players, m_hud, m_classes,
                         m_context.config == nullptr || m_context.config->combat.autoActivateItems);
```

(`m_players` is a `std::vector<PlayerRuntime>`, `m_hud` the `PartyHud`, `m_classes` the `ClassDataSet`; the `autoActivateItems` expression is the one `pickupServices()` already uses.)

- [ ] **Step 6: Build and run**

Build (expect `exit=0`). Run `"[applier]"` (expect all pass), `"[receipts]"`, and `"[archipelago]"`, each in its own command.

If `CharacterSave` is not default-constructible, or `ClassDataSet` is not, the tests will fail to compile; both are used that way in `tests/game/scenes/PartyPickupsArchipelagoTests.cpp` (`const ClassDataSet classes;`, `PlayerRuntime` default constructed), so use the same construction there. If the `Apple` expectation `125` fails, check the table row: `{1, 3, "APPLE", ... value 25 ...}` in `ArchipelagoItemTable.cpp` and the level-1 `mostHealth` of 500; the starting `health = 100` leaves room.

- [ ] **Step 7: Commit**

```powershell
git add src/game/party/ReceivedItemApplier.h src/game/party/ReceivedItemApplier.cpp src/game/CMakeLists.txt tests/CMakeLists.txt tests/game/party/ReceivedItemApplierTests.cpp src/game/scenes/PlayScene.cpp
git commit -m "feat: apply Archipelago received items to the party" -m "Jira: none"
```

---

## Task 6: Persist the ledger beside the checked locations

Implements FR-024, FR-025 (load on connect, save at the existing save points and on shutdown).

**Files:**
- Modify: `src/game/app/Gauntlet.cpp`

`Gauntlet.cpp` already loads `archipelago-checked.json` once per connection behind `m_archipelagoChecksLoaded`, and writes it in `persistArchipelagoChecks()` from `saveLocalParty` and `onShutdown`. The ledger rides the same hooks, so no `Gauntlet.h` edit is needed.

- [ ] **Step 1: Load**

In `Gauntlet::onUpdate`, inside `if (!m_archipelagoChecksLoaded) { ... }`, after the existing `try`/`catch` for the checked locations add:

```cpp
                try {
                    ap->loadReceivedLedger(
                        readTextFile(m_config.saveDirectory() / "archipelago-received.json"));
                } catch (const std::exception&) {
                    // No prior file (first run) or unreadable: start with a fresh ledger. A first
                    // call also releases the receipts held until the ledger is loaded.
                    ap->loadReceivedLedger({});
                }
```

- [ ] **Step 2: Save**

In `Gauntlet::persistArchipelagoChecks`, inside the `try`, after the `replaceTextFile` for the checked locations add:

```cpp
        replaceTextFile(m_config.saveDirectory() / "archipelago-received.json",
                        ap->receivedLedgerJson());
```

and change the warning to `"Archipelago: could not persist checked locations or received items: {}"`. Update the doc comment of `persistArchipelagoChecks` in `Gauntlet.h` only if you also change its declaration text; the declaration stays as it is, so leave `Gauntlet.h` alone.

- [ ] **Step 3: Build and run**

Build (expect `exit=0`; `Gauntlet.cpp` is one translation unit). Run `"[archipelago]"` (expect `All tests passed`).

- [ ] **Step 4: Manual end-to-end check**

This crosses the real client, the title flow and a save, so it cannot be a unit test. With a local Archipelago server and a seed that has chest randomization on:
1. Connect, enter a level, pick up a chest item that is your own. Confirm `archipelago-received.json` appears in the save directory after the next save or on quit, with one entry under `echoes` that is gone after the echo arrives on the next connect.
2. Have another slot send you a Key. Confirm every standing and fallen member gains one key, and no card shows (a Key is not a progression item).
3. Send a Death and a Time Bomb from another slot. Confirm each standing member takes Rotten Apple damage and stays at 1 health at minimum, and nothing spawns.
4. Quit and reconnect. Confirm no key or apple is applied again. Start a new character against the same seed and confirm nothing is re-applied.
5. Send an item while on the title screen. Confirm it applies when the party enters a level or the tower.
6. Open a normal chest and walk away: no location check is sent. Pick the item up: one check. Open a Death or bomb chest: the check is sent when it opens.

- [ ] **Step 5: Commit**

```powershell
git add src/game/app/Gauntlet.cpp
git commit -m "feat: persist the Archipelago received-items ledger" -m "Jira: none"
```

---

## Task 7: Regression gate, formatting, lint and QA review

- [ ] **Step 1: Regression runs**

Each in its own command (verification-reference §11), after a clean build with `exit=0`:
```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[archipelago]" 2>&1
"exit=$LASTEXITCODE"
$o | Select-String "FAILED|All tests passed|failed|test cases"
```
Repeat for `"[pickups]"`, `"[chests]"`, `"[levelworld]"`. Expected: all pass. A failure in `PlaySceneLocalRewindTests.cpp:109` is the documented pre-existing one: confirm it is the only failure.

- [ ] **Step 2: Format and lint**

Run the changed-lines format loop from "Verification setup", plus `& $cf -i` on the four new files. Then:
```powershell
$env:CLANG_TIDY = "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\Llvm\x64\bin\clang-tidy.exe"
python scripts/lint.py --changed origin/main --quick --profile fast
"exit=$LASTEXITCODE"
```
Fix everything it reports in the changed files.

- [ ] **Step 3: Documentation**

Mark this plan's steps done. Add to `Doc/verification-reference.md` any command that failed and the fix (it asks to be kept current).

- [ ] **Step 4: QA review (AGENTS.md: required before a PR)**

Run the `qa-review` skill. Give the reviewer: the acceptance criteria in `Spec.md` section 18 (AC-1 to AC-23), the diff (`git diff origin/HEAD...HEAD`), and the new test files. Resolve or accept in writing every `critical` and `high` finding.

- [ ] **Step 5: Open the PR**

Rebase on the default branch, then `gh pr create --fill`, with a QA Review section stating findings, resolved and accepted.

---

## Self-review against the spec

| Spec | Where |
|-|-|
| FR-001, FR-002 (apply, kinds, unknown ids) | Task 5 `applyReceivedItem`; unknown-id test |
| FR-003 (fallen skip food only) | Task 5 `skipsFallen`; tests "food reaches only standing", "fallen recipient takes no trap damage", Key to fallen |
| FR-004 (food immediate) | Task 5 uses `takeItem` |
| FR-005 (flag items: unchanged flags, card once) | Task 1 ledger `flagOnly`; Task 5 flag test; the flag handling in `ProgressionState::addItem` is untouched |
| FR-010, FR-011 (Rotten Apple; own traps still spawn) | Task 5 `offerFor`; own traps are untouched, their echo is swallowed in Task 2 |
| FR-012, FR-013 (next scene update, queue, game thread) | Task 2 inbox and pump; Task 5 wiring after `refreshProgression` |
| FR-014 (consume and log) | Task 5 dropped path |
| FR-015 (cards for progression items only, once) | Task 5; card test; ledger drops replays before anything shows |
| FR-020, FR-024, FR-025 | Task 1 ledger, Task 2 load and save, Task 6 file |
| FR-021, FR-021a, FR-021b, FR-021c, FR-022 | Task 2 `noteLocalObtain` (once per location through `m_checked.add`), Task 3, Task 4, Task 1 flag exclusion |
| FR-026 (session map from callbacks) | Satisfied by the same mechanism: the callbacks feed the inbox and the persisted checked-location set drives the credits. No separate map is built; see the note below |
| FR-030 to FR-032 | Task 4 |
| FR-041 | Task 2 `pumpReceipts` |

**Note on FR-026.** Expected echoes are recorded when the player gets an item and saved with the ledger, so the connection-time replay is classified correctly without waiting for the scouts. The scout wait was therefore dropped (spec FR-040 removed) and no separate session map is built.

**Out of scope, as the spec states:** online play (`takePendingItems` is not guarded against netplay scenes, so verify before enabling Archipelago in an online run), reconciling the ledger with existing saves, and any change to the vendored library.
