# Item Collection Text Enhancements Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Replace the name-only item receipt lines with one shared, 1/4-width panel whose messages read "{sender} sent {item} to {receiver}", with the item name colored by priority.

**Architecture:** A new `ItemMessagePanel` HUD class (beside the untouched `ItemReceiptLog`) holds up to 5 messages and draws them in fixed 2-line blocks. Two small pure builders (`pickupMessage`, `receivedMessage`) turn game data into messages. The two existing feeders (the pickup path and the received-item applier) call the builders. The sender slot travels from the in-house library's `ItemTransfer` through the receipt queue and `ReceivedLedger` to the applier; the scout reply's flags travel through `LocationAssignment` to the pickup path.

**Tech Stack:** C++ (project standard), Catch2, CMake/Ninja via `python scripts/build.py`, clang-format, clang-tidy via `python scripts/lint.py`.

**Spec:** `Doc/12-15-2026_item-collection-text-enhancements/Spec.md` (same folder). **Ticket:** Plane GAUNTLETDA-3.

---

> **Status:** Tasks 0 to 9 are done (except the manual in-game check, Task 9 Step 6) and the QA review ran (Task 10 Step 1); its fixes are in the branch. The work was squashed into one commit on `feat/item-collection-text`, stacked on `fix/clang-tidy-ci-parity` (the lint fix the push needed), which targets the fork's `feat/archipelago`.

## Ground rules

- **Base branch.** The library this work reads (`ap::Session`, `ap::ItemTransfer`, `ap::ScoutedLocation`) exists only on `feat/custom-archipelago-library` (worktree `C:\Users\levon\Documents\Repos\gdl-ap-library`). Branch from it.
- **Existing tests are the API contract.** Do not edit, delete, skip or weaken any existing test. Every new test goes in a **new** file. If a step below seems to need an existing test changed, stop and ask the developer for "I UNDERSTAND — this is a breaking change."
- **The old `ItemReceiptLog` and `PartyHud::receipts()` stay as they are**, and both feeders keep writing to them, so the existing tests in `ItemReceiptLogTests.cpp`, `PartyHudTests.cpp`, `ReceivedItemApplierTests.cpp` and `ArchipelagoTakenPickupTests.cpp` keep passing. The HUD stops *drawing* the old log. Removing it is a separate, later change that needs the confirmation above.
- **Commit trailer.** This repo's history uses a `Plane: <KEY>` trailer (see `git log`). Use `Plane: GAUNTLETDA-3`. The workspace rules ask for `Jira: <KEY>`. If the developer wants that form, replace the trailer in every commit message below.
- **Commands run from the new worktree root** unless a step says otherwise. Shell is PowerShell.
- **Focused test run:** `build\windows-ninja-debug\bin\tests.exe "<tag>"`. Build first with `python scripts/build.py`.

## Acceptance-criteria test matrix

| Spec criterion | Test (file, `[tag]`) | Type |
|-|-|-|
| Message format, wrap, fixed 2-line block, "..." cut | `tests/game/hud/ItemMessagePanelTests.cpp` `[item-message]` | Automated |
| Item name colors per priority; rest of text unchanged | same | Automated |
| Panel is 1/4 width, top-right; same height for short and long messages | same | Automated |
| Scale 0.30, lifetime, fade, cap of 5, newest first | same | Automated |
| Flags map to priority (trap, progression, useful, filler) | `tests/engine/archipelago/ItemPriorityTests.cpp` `[item-priority]` | Automated |
| Names: alias, then name, then "Player N", then "Another player" | `tests/game/hud/ReceiptMessagesTests.cpp` `[item-message]` | Automated |
| Own item -> Gauntlet player both ends; other's item -> other as receiver; priority from table vs flags | same | Automated |
| Sender slot kept through the ledger, saved and loaded; old ledger loads | `tests/engine/archipelago/ReceivedLedgerSenderTests.cpp` `[item-message]` | Automated |
| Sender slot and scout flags reach the game client from the library | `tests/engine/archipelago/ArchipelagoClientSenderTests.cpp` `[item-message]` | Automated |
| One message per received item in co-op; none when nobody takes it; replay/echo gives none | `tests/game/party/ReceivedItemMessageTests.cpp` `[item-message]` | Automated |
| Pickup path adds a message with the right names and priority; none when nothing changed hands | `tests/game/level/ArchipelagoPickupMessageTests.cpp` `[item-message]` | Automated |
| HUD clears and ages the panel with the receipt log | `tests/game/hud/PartyHudMessagesTests.cpp` `[item-message]` | Automated |
| Vanilla session shows no panel | Existing: the panel is only written from the Archipelago paths. Covered by an empty-panel draw test | Automated |
| Readability of dark blue on the backdrop, visual layout | Manual check (Task 9) | Manual |

## File structure

**Create**
- `src/engine/archipelago/ItemPriority.h`: the `ItemPriority` enum (moved) and `priorityFromFlags`.
- `src/game/hud/ItemMessagePanel.h` / `.cpp`: the shared panel (storage, aging, layout, drawing).
- `src/game/hud/ReceiptMessages.h` / `.cpp`: `playerLabel`, `pickupMessage`, `receivedMessage`.
- Tests: `tests/engine/archipelago/ItemPriorityTests.cpp`, `ReceivedLedgerSenderTests.cpp`, `ArchipelagoClientSenderTests.cpp`; `tests/game/hud/ItemMessagePanelTests.cpp`, `ReceiptMessagesTests.cpp`, `PartyHudMessagesTests.cpp`; `tests/game/party/ReceivedItemMessageTests.cpp`; `tests/game/level/ArchipelagoPickupMessageTests.cpp`.

**Modify**
- `src/engine/archipelago/ArchipelagoClient.h` / `.cpp`: use `ItemPriority.h`; `LocationAssignment::flags`; sender slot on received items; `localSlot()`, `playerList()`.
- `src/engine/archipelago/ReceivedLedger.h` / `.cpp`: `senderSlot` on `Receipt` and `PendingItem`; saved as an optional field.
- `src/game/party/ReceivedItemApplier.h` / `.cpp`: `ReceivedApplication::priority`; record one message per received item.
- `src/game/level/ArchipelagoLocationChecks.cpp`: record a message in `logTakenPickupReceipt`.
- `src/game/hud/PartyHud.h` / `.cpp`: own an `ItemMessagePanel`; step, clear and draw it.
- `src/engine/CMakeLists.txt`, `src/game/CMakeLists.txt`, `tests/CMakeLists.txt`: register files.

---

### Task 0: Worktree, spec files and a green baseline

**Files:**
- Create: worktree `C:\Users\levon\Documents\Repos\gdl-item-messages` on branch `feat/item-collection-text`
- Create: `Doc/12-15-2026_item-collection-text-enhancements/{intent.md,Spec.md,Plan.md}` (copied)

- [x] **Step 1: Create the worktree off the library branch**

```powershell
cd C:\Users\levon\Documents\Repos\gdl-ap-library
git worktree add ..\gdl-item-messages -b feat/item-collection-text feat/custom-archipelago-library
```

Expected: `Preparing worktree (new branch 'feat/item-collection-text')`.

- [x] **Step 2: Copy the intent, spec and plan into the worktree and commit them**

```powershell
Copy-Item -Recurse C:\Users\levon\Documents\Repos\Gauntlet-Dark-Legacy-PC-Port\Doc\12-15-2026_item-collection-text-enhancements C:\Users\levon\Documents\Repos\gdl-item-messages\Doc\
cd C:\Users\levon\Documents\Repos\gdl-item-messages
git add Doc/12-15-2026_item-collection-text-enhancements
git commit -m "docs: add intent, spec and plan for item collection text enhancements" -m "Plane: GAUNTLETDA-3"
```

- [x] **Step 3: Build and run the existing receipt tests as a baseline**

```powershell
python scripts/build.py
build\windows-ninja-debug\bin\tests.exe "[receipt-log],[receipts]"
```

Expected: the first build configures and builds everything (vcpkg restores packages, so it takes a while). The run ends with `All tests passed`. If anything fails here, stop: the base branch is broken.

---

### Task 1: `ItemPriority.h` with the flags mapping

**Files:**
- Create: `src/engine/archipelago/ItemPriority.h`
- Modify: `src/engine/archipelago/ArchipelagoClient.h` (remove the enum, include the new header)
- Modify: `src/engine/CMakeLists.txt`
- Test: `tests/engine/archipelago/ItemPriorityTests.cpp`, `tests/CMakeLists.txt`

- [x] **Step 1: Write the failing test**

Create `tests/engine/archipelago/ItemPriorityTests.cpp`:

```cpp
#include <catch2/catch_test_macros.hpp>
#include "engine/archipelago/ItemPriority.h"

using gdl::archipelago::ItemPriority;
using gdl::archipelago::kFlagProgression;
using gdl::archipelago::kFlagTrap;
using gdl::archipelago::kFlagUseful;
using gdl::archipelago::priorityFromFlags;

TEST_CASE("no classification flag is a filler item", "[archipelago][item-priority]") {
    CHECK(priorityFromFlags(0) == ItemPriority::Filler);
}

TEST_CASE("each single flag maps to its priority", "[archipelago][item-priority]") {
    CHECK(priorityFromFlags(kFlagProgression) == ItemPriority::Progression);
    CHECK(priorityFromFlags(kFlagUseful) == ItemPriority::Useful);
    CHECK(priorityFromFlags(kFlagTrap) == ItemPriority::Trap);
}

TEST_CASE("trap wins over progression, progression over useful", "[archipelago][item-priority]") {
    CHECK(priorityFromFlags(kFlagTrap | kFlagProgression | kFlagUseful) == ItemPriority::Trap);
    CHECK(priorityFromFlags(kFlagTrap | kFlagUseful) == ItemPriority::Trap);
    CHECK(priorityFromFlags(kFlagProgression | kFlagUseful) == ItemPriority::Progression);
}

TEST_CASE("unknown high bits do not change the priority", "[archipelago][item-priority]") {
    CHECK(priorityFromFlags(0b1000) == ItemPriority::Filler);
    CHECK(priorityFromFlags(0b1010) == ItemPriority::Useful);
}

TEST_CASE("the priority numbers match archipelago_items.json", "[archipelago][item-priority]") {
    CHECK(static_cast<int>(ItemPriority::Filler) == 0);
    CHECK(static_cast<int>(ItemPriority::Useful) == 1);
    CHECK(static_cast<int>(ItemPriority::Progression) == 2);
    CHECK(static_cast<int>(ItemPriority::Trap) == 3);
}
```

In `tests/CMakeLists.txt`, add the file after `engine/archipelago/ArchipelagoClientSessionTests.cpp`:

```cmake
    engine/archipelago/ArchipelagoClientSessionTests.cpp
    engine/archipelago/ItemPriorityTests.cpp
```

- [x] **Step 2: Run the build to verify it fails**

```powershell
python scripts/build.py
```

Expected: FAIL with `cannot open include file: 'engine/archipelago/ItemPriority.h'`.

- [x] **Step 3: Create the header**

Create `src/engine/archipelago/ItemPriority.h`:

```cpp
#pragma once
#include <cstdint>

namespace gdl::archipelago {

/**
 * How the Archipelago world classifies an item. The values are this project's priority numbers
 * (0 = filler, 1 = useful, 2 = progression, 3 = trap) and match archipelago_items.json; they are
 * not Archipelago's ItemClassification bit flags.
 */
enum class ItemPriority : int32_t {
    Filler = 0,      // non-bad food, treasure, keys, potions
    Useful = 1,      // power-ups, scroll and everything else that helps
    Progression = 2, // runestones
    Trap = 3,        // Death, bad or rotten food, time bomb
};

/** Archipelago's item classification bits, as the server reports them in a scout reply. */
inline constexpr int kFlagProgression = 0b001;
inline constexpr int kFlagUseful = 0b010;
inline constexpr int kFlagTrap = 0b100;

/** The priority of an item that belongs to another player, from the flags the server sent for
 * it. Trap wins over progression, and progression over useful; no flag is filler. */
constexpr ItemPriority priorityFromFlags(int flags) {
    if ((flags & kFlagTrap) != 0) {
        return ItemPriority::Trap;
    }
    if ((flags & kFlagProgression) != 0) {
        return ItemPriority::Progression;
    }
    if ((flags & kFlagUseful) != 0) {
        return ItemPriority::Useful;
    }
    return ItemPriority::Filler;
}

} // namespace gdl::archipelago
```

In `src/engine/CMakeLists.txt`, add `archipelago/ItemPriority.h` after `archipelago/ArchipelagoClient.cpp`:

```cmake
    archipelago/ArchipelagoClient.cpp
    archipelago/ItemPriority.h
```

In `src/engine/archipelago/ArchipelagoClient.h`:
1. Add `#include "engine/archipelago/ItemPriority.h"` to the include block, after `#include "engine/archipelago/ApSession.h"`.
2. Delete this block (the same text now lives in `ItemPriority.h`):

```cpp
/**
 * How the Archipelago world classifies an item. The values are this project's priority numbers
 * (0 = filler, 1 = useful, 2 = progression, 3 = trap) and match archipelago_items.json; they are
 * not Archipelago's ItemClassification bit flags.
 */
enum class ItemPriority : int32_t {
    Filler = 0,      // non-bad food, treasure, keys, potions
    Useful = 1,      // power-ups, scroll and everything else that helps
    Progression = 2, // runestones
    Trap = 3,        // Death, bad or rotten food, time bomb
};
```

- [x] **Step 4: Build and run the tests**

```powershell
python scripts/build.py
build\windows-ninja-debug\bin\tests.exe "[item-priority]"
```

Expected: `All tests passed (... assertions in 5 test cases)`. Then run `build\windows-ninja-debug\bin\tests.exe "[archipelago]"` and expect `All tests passed`, which proves the enum move broke nothing.

- [x] **Step 5: Commit**

```powershell
git add src/engine/archipelago/ItemPriority.h src/engine/archipelago/ArchipelagoClient.h src/engine/CMakeLists.txt tests/engine/archipelago/ItemPriorityTests.cpp tests/CMakeLists.txt
git commit -m "feat(archipelago): map server item flags to an item priority" -m "Plane: GAUNTLETDA-3"
```

---

### Task 2: Keep the sender slot in the received-items ledger

**Files:**
- Modify: `src/engine/archipelago/ReceivedLedger.h`, `src/engine/archipelago/ReceivedLedger.cpp`
- Test: `tests/engine/archipelago/ReceivedLedgerSenderTests.cpp`, `tests/CMakeLists.txt`

- [x] **Step 1: Write the failing test**

Create `tests/engine/archipelago/ReceivedLedgerSenderTests.cpp`:

```cpp
#include <catch2/catch_test_macros.hpp>
#include "engine/archipelago/ProgressionItems.h"
#include "engine/archipelago/ReceivedLedger.h"

using namespace gdl::archipelago;

namespace {
constexpr int64_t kApple = 1010;

ReceivedLedger bound() {
    ReceivedLedger ledger;
    ledger.bindSession("seed", 1);
    return ledger;
}
} // namespace

TEST_CASE("a pending item keeps the slot of the player who sent it",
          "[archipelago][receipts][item-message]") {
    ReceivedLedger ledger = bound();
    REQUIRE(ledger.process({kApple, 1, 3}));
    const auto pending = ledger.takePending();
    REQUIRE(pending.size() == 1);
    CHECK(pending[0].senderSlot == 3);
}

TEST_CASE("a receipt without a sender has sender slot -1", "[archipelago][receipts][item-message]") {
    ReceivedLedger ledger = bound();
    REQUIRE(ledger.process({kApple, 1}));
    CHECK(ledger.takePending()[0].senderSlot == -1);
}

TEST_CASE("a flag item keeps its sender too", "[archipelago][receipts][item-message]") {
    ReceivedLedger ledger = bound();
    REQUIRE(ledger.process({kShardItemBase, 1, 2}));
    const auto pending = ledger.takePending();
    REQUIRE(pending.size() == 1);
    CHECK(pending[0].flagOnly);
    CHECK(pending[0].senderSlot == 2);
}

TEST_CASE("the sender slot survives saving and loading", "[archipelago][receipts][item-message]") {
    ReceivedLedger saved = bound();
    REQUIRE(saved.process({kApple, 1, 3}));
    ReceivedLedger loaded = bound();
    REQUIRE(loaded.loadJson(saved.toJson()));
    const auto pending = loaded.takePending();
    REQUIRE(pending.size() == 1);
    CHECK(pending[0].itemId == kApple);
    CHECK(pending[0].senderSlot == 3);
}

TEST_CASE("a ledger saved before senders were kept still loads", "[archipelago][receipts][item-message]") {
    ReceivedLedger loaded = bound();
    REQUIRE(loaded.loadJson(R"({"seed":"seed","slot":1,"processed":1,"echoes":[],)"
                            R"("pending":[{"item":1010,"flagOnly":false}]})"));
    const auto pending = loaded.takePending();
    REQUIRE(pending.size() == 1);
    CHECK(pending[0].itemId == kApple);
    CHECK(pending[0].senderSlot == -1);
}
```

In `tests/CMakeLists.txt`, after the line added in Task 1:

```cmake
    engine/archipelago/ItemPriorityTests.cpp
    engine/archipelago/ReceivedLedgerSenderTests.cpp
```

- [x] **Step 2: Run to verify it fails**

```powershell
python scripts/build.py
```

Expected: FAIL to compile: `'senderSlot': is not a member of 'gdl::archipelago::PendingItem'`.

- [x] **Step 3: Implement**

In `src/engine/archipelago/ReceivedLedger.h` replace the two structs with:

```cpp
/** One item the server sent: its id and its place in the slot's received-item list, from one. */
struct Receipt {
    int64_t itemId = 0;
    int64_t position = 0;
    /** The slot that owns the location the item was found at; -1 when not known. */
    int senderSlot = -1;
};

/** A receipt that passed the ledger and waits to be applied to the party. */
struct PendingItem {
    int64_t itemId = 0;
    /** A shard, realm unlock or level unlock: the flag is already set elsewhere, so only the
     * pickup card is left to show. */
    bool flagOnly = false;
    /** As Receipt::senderSlot. Kept (and saved) so the item's message can name the sender. */
    int senderSlot = -1;
    bool operator==(const PendingItem&) const = default;
};
```

In `src/engine/archipelago/ReceivedLedger.cpp`:

Replace
```cpp
        m_pending.push_back({receipt.itemId, true});
```
with
```cpp
        m_pending.push_back({receipt.itemId, true, receipt.senderSlot});
```

Replace
```cpp
    m_pending.push_back({receipt.itemId, false});
```
with
```cpp
    m_pending.push_back({receipt.itemId, false, receipt.senderSlot});
```

In `toJson`, replace
```cpp
        pending.push_back({{"item", entry.itemId}, {"flagOnly", entry.flagOnly}});
```
with
```cpp
        pending.push_back({{"item", entry.itemId},
                           {"flagOnly", entry.flagOnly},
                           {"sender", entry.senderSlot}});
```

In `loadJson`, replace
```cpp
            pending.push_back({entry.at("item").get<int64_t>(), entry.value("flagOnly", false)});
```
with
```cpp
            pending.push_back({entry.at("item").get<int64_t>(), entry.value("flagOnly", false),
                               entry.value("sender", -1)});
```

- [x] **Step 4: Build and run**

```powershell
python scripts/build.py
build\windows-ninja-debug\bin\tests.exe "[receipts]"
```

Expected: `All tests passed`, including the existing `ReceivedLedgerTests` cases and the five new ones.

- [x] **Step 5: Commit**

```powershell
git add src/engine/archipelago/ReceivedLedger.h src/engine/archipelago/ReceivedLedger.cpp tests/engine/archipelago/ReceivedLedgerSenderTests.cpp tests/CMakeLists.txt
git commit -m "feat(archipelago): keep the sender slot of each received item" -m "Plane: GAUNTLETDA-3"
```

---

### Task 3: Carry sender, flags, local slot and player list through `ArchipelagoClient`

**Files:**
- Modify: `src/engine/archipelago/ArchipelagoClient.h`, `src/engine/archipelago/ArchipelagoClient.cpp`
- Test: `tests/engine/archipelago/ArchipelagoClientSenderTests.cpp`, `tests/CMakeLists.txt`

- [x] **Step 1: Write the failing test**

Create `tests/engine/archipelago/ArchipelagoClientSenderTests.cpp`:

```cpp
#include <filesystem>
#include <memory>
#include <system_error>
#include <catch2/catch_test_macros.hpp>
#include "engine/archipelago/ApTestSupport.h"
#include "engine/archipelago/ArchipelagoClient.h"

using gdl::archipelago::ArchipelagoClient;
using gdl::archipelago::ap::testing::connectedPacket;
using gdl::archipelago::ap::testing::dataPackagePacket;
using gdl::archipelago::ap::testing::FakeTransport;
using gdl::archipelago::ap::testing::roomInfoPacket;

namespace {
/** The same fake-server fixture ArchipelagoClientSessionTests.cpp uses (it is file-local there). */
struct FakeServer {
    FakeTransport* transport = nullptr;
    std::filesystem::path cacheDir = gdl::archipelago::ap::testing::makeTempDir();
    FakeServer() {
        ArchipelagoClient::resetSessionForTest();
        ArchipelagoClient::setDataPackageDirForTest(cacheDir);
        const auto fake =
            std::make_shared<std::unique_ptr<FakeTransport>>(std::make_unique<FakeTransport>());
        transport = fake->get();
        ArchipelagoClient::setTransportFactoryForTest(
            [fake] -> std::unique_ptr<gdl::archipelago::ap::Transport> {
                return std::move(*fake);
            });
    }
    FakeServer(const FakeServer&) = delete;
    FakeServer& operator=(const FakeServer&) = delete;
    FakeServer(FakeServer&&) = delete;
    FakeServer& operator=(FakeServer&&) = delete;
    // NOLINTNEXTLINE(bugprone-exception-escape): only a failed allocation throws here
    ~FakeServer() {
        ArchipelagoClient::setTransportFactoryForTest({});
        ArchipelagoClient::setDataPackageDirForTest({});
        std::error_code ec;
        std::filesystem::remove_all(cacheDir, ec);
    }
};

/** Connects a client to the fake server up to Authenticated with both data packages loaded. */
void connect(ArchipelagoClient& client, const FakeServer& server) {
    REQUIRE(client.init("Gauntlet", "127.0.0.1:38281", "tester", ""));
    REQUIRE(client.start());
    server.transport->openSocket();
    server.transport->receive(roomInfoPacket(R"({"Gauntlet":"g1","Other":"o1"})"));
    server.transport->receive(connectedPacket());
    server.transport->receive(dataPackagePacket());
}
} // namespace

TEST_CASE("a received item reaches the ledger with the slot of its sender",
          "[archipelago][ap][client][item-message]") {
    const FakeServer server;
    ArchipelagoClient client;
    connect(client, server);
    client.bindCheckedSession("seed", 2);
    client.loadReceivedLedger("");
    server.transport->receive(
        R"([{"cmd":"ReceivedItems","index":0,"items":[{"item":1008,"location":7000,"player":1,"flags":1}]}])");
    client.pumpReceipts();
    const auto pending = client.takePendingItems();
    REQUIRE(pending.size() == 1);
    CHECK(pending[0].itemId == 1008);
    CHECK(pending[0].senderSlot == 1);
}

TEST_CASE("the test hook can name a sender", "[archipelago][client][item-message]") {
    ArchipelagoClient::resetSessionForTest();
    ArchipelagoClient client;
    client.markActive();
    ArchipelagoClient::ingestItemClearForTest();
    client.bindCheckedSession("seed", 1);
    client.loadReceivedLedger("");
    ArchipelagoClient::ingestItemReceivedForTest(1010, 4);
    ArchipelagoClient::ingestItemReceivedForTest(1010);
    client.pumpReceipts();
    const auto pending = client.takePendingItems();
    REQUIRE(pending.size() == 2);
    CHECK(pending[0].senderSlot == 4);
    CHECK(pending[1].senderSlot == -1);
    ArchipelagoClient::resetSessionForTest();
}

TEST_CASE("a scout answer keeps the item's classification flags",
          "[archipelago][ap][client][item-message]") {
    const FakeServer server;
    ArchipelagoClient client;
    connect(client, server);
    server.transport->receive(
        R"([{"cmd":"LocationInfo","locations":[{"item":5000,"location":100,"player":1,"flags":2}]}])");
    const auto assignment = client.assignment(100);
    REQUIRE(assignment.has_value());
    CHECK(assignment->itemName == "Sword");
    CHECK(assignment->player == 1);
    CHECK(assignment->flags == 2);
}

TEST_CASE("the client reports the local slot and the player list",
          "[archipelago][ap][client][item-message]") {
    const FakeServer server;
    ArchipelagoClient client;
    CHECK(client.localSlot() == -1);
    CHECK(client.playerList().empty());
    connect(client, server);
    CHECK(client.localSlot() == 2);
    const auto players = client.playerList();
    REQUIRE(players.size() == 2);
    CHECK(players.at(1).alias == "Alice");
    CHECK(players.at(2).alias == "Tester");
    client.shutdown();
    CHECK(client.playerList().empty());
}

TEST_CASE("the local slot honors the test override", "[archipelago][client][item-message]") {
    ArchipelagoClient::resetSessionForTest();
    ArchipelagoClient client;
    client.setOwnSlotForTest(5);
    CHECK(client.localSlot() == 5);
    ArchipelagoClient::resetSessionForTest();
}

TEST_CASE("a cached test assignment can carry flags", "[archipelago][client][item-message]") {
    ArchipelagoClient::resetSessionForTest();
    ArchipelagoClient client;
    client.cacheAssignmentForTest(10, "Sword", 3, 4);
    client.cacheAssignmentForTest(11, "Apple");
    CHECK(client.assignment(10)->flags == 4);
    CHECK(client.assignment(11)->flags == 0);
    CHECK(client.assignment(11)->player == ArchipelagoClient::kTestOwnSlot);
    ArchipelagoClient::resetSessionForTest();
}
```

In `tests/CMakeLists.txt` add after the ledger sender test:

```cmake
    engine/archipelago/ReceivedLedgerSenderTests.cpp
    engine/archipelago/ArchipelagoClientSenderTests.cpp
```

- [x] **Step 2: Run to verify it fails**

```powershell
python scripts/build.py
```

Expected: FAIL to compile: `localSlot`, `playerList`, `LocationAssignment::flags` and the two-argument `ingestItemReceivedForTest` do not exist.

- [x] **Step 3: Implement in `ArchipelagoClient.h`**

1. In `struct LocationAssignment`, add a field after `player`:

```cpp
struct LocationAssignment {
    std::string itemName;
    int player = -1; // slot that owns the item; -1 = unknown
    int flags = 0;   // the server's classification bits for the item (see ItemPriority.h)
};
```

2. After the `int getPlayerId() const;` declaration add:

```cpp
    /** The local slot while the connection is Authenticated (or the test override); -1
     * otherwise. Game thread only. */
    int localSlot() const { return ownSlot(); }

    /** The players of this connection by slot; empty when not initialized. A copy; thread-safe. */
    std::map<int, ap::Player> playerList() const;
```

3. Replace the `cacheAssignmentForTest` declaration:

```cpp
    void cacheAssignmentForTest(int64_t locationId, const std::string& itemName,
                                int player = kTestOwnSlot, int flags = 0);
```

4. Replace `static void ingestItemReceivedForTest(int64_t itemId);` with:

```cpp
    static void ingestItemReceivedForTest(int64_t itemId, int senderSlot = -1);
```

5. Replace `static void onItemReceived(int64_t itemId, bool notifyPlayer);` with:

```cpp
    static void onItemReceived(int64_t itemId, bool notifyPlayer, int senderSlot = -1);
```

- [x] **Step 4: Implement in `ArchipelagoClient.cpp`**

1. In `init()`, replace the item-received callback:

```cpp
        callbacks.onItemReceived = [](const ap::ItemTransfer& transfer, bool notify) {
            ArchipelagoClient::onItemReceived(transfer.itemId, notify, transfer.sender.slot);
        };
```

2. After `ArchipelagoClient::serverData()` add:

```cpp
std::map<int, ap::Player> ArchipelagoClient::playerList() const {
    if (!m_session) {
        return {};
    }
    return m_session->snapshot().players;
}
```

3. In `storeAssignments`, replace the assignment line:

```cpp
        m_locationAssignments[item.locationId] =
            LocationAssignment{item.itemName, item.receiver.slot, item.flags};
```

4. Replace `cacheAssignmentForTest`:

```cpp
void ArchipelagoClient::cacheAssignmentForTest(int64_t locationId, const std::string& itemName,
                                               int player, int flags) {
    const std::lock_guard<std::mutex> lock(m_assignmentsMutex);
    m_locationAssignments[locationId] = LocationAssignment{itemName, player, flags};
}
```

5. Replace the head of `onItemReceived` and its inbox push:

```cpp
void ArchipelagoClient::onItemReceived(int64_t itemId, bool notifyPlayer, int senderSlot) {
    ArchipelagoClient* const self = g_instance.load();
    if (self == nullptr) {
        return;
    }
    {
        const std::scoped_lock lock(self->m_inboxMutex);
        self->m_inbox.push_back({itemId, ++self->m_receiptCount, senderSlot});
    }
```
(the rest of the function is unchanged).

6. Replace `ingestItemReceivedForTest`:

```cpp
void ArchipelagoClient::ingestItemReceivedForTest(int64_t itemId, int senderSlot) {
    onItemReceived(itemId, false, senderSlot);
}
```

`pumpReceipts()` already passes each inbox `Receipt` to `m_received.process(receipt)`, so the sender reaches the ledger with no further change.

- [x] **Step 5: Build and run**

```powershell
python scripts/build.py
build\windows-ninja-debug\bin\tests.exe "[item-message]"
build\windows-ninja-debug\bin\tests.exe "[archipelago]"
```

Expected: both `All tests passed`.

- [x] **Step 6: Commit**

```powershell
git add src/engine/archipelago/ArchipelagoClient.h src/engine/archipelago/ArchipelagoClient.cpp tests/engine/archipelago/ArchipelagoClientSenderTests.cpp tests/CMakeLists.txt
git commit -m "feat(archipelago): expose sender slot, scout flags, local slot and player list" -m "Plane: GAUNTLETDA-3"
```

---

### Task 4: The `ItemMessagePanel`

**Files:**
- Create: `src/game/hud/ItemMessagePanel.h`, `src/game/hud/ItemMessagePanel.cpp`
- Modify: `src/game/CMakeLists.txt`
- Test: `tests/game/hud/ItemMessagePanelTests.cpp`, `tests/CMakeLists.txt`

- [x] **Step 1: Write the failing test**

Create `tests/game/hud/ItemMessagePanelTests.cpp`:

```cpp
#include <algorithm>
#include <span>
#include <string>
#include <vector>
#include <catch2/catch_test_macros.hpp>
#include "engine/assets/BitmapFont.h"
#include "engine/core/Types.h"
#include "engine/math/Math.h"
#include "engine/ui/Canvas.h"
#include "engine/ui/TextPainter.h"
#include "FakeRenderDevice.h"
#include "game/hud/ItemMessagePanel.h"

namespace {
using namespace gdl;
using namespace gdl::game;
using gdl::archipelago::ItemPriority;

/** Every glyph the messages use is 10 wide, so each character, and each space, advances 3 px at
 * the panel's text scale of 0.30. A panel 512 wide gives a text width of 120 px (40 characters). */
struct Stage {
    test::FakeRenderDevice device;
    BitmapFont font = BitmapFont::fromGlyphs(10, 10, glyphs());
    test::FakeTexture sheet{128, 16};
    TextPainter text;

    Stage() { text.setFont(&font, &sheet); }

    static std::vector<BitmapGlyph> glyphs() {
        std::vector<BitmapGlyph> out;
        s32 x = 0;
        for (const char c : std::string("ABsento.")) {
            out.push_back({c, 10, x, 0});
            x += 10;
        }
        return out;
    }

    void paint(const ItemMessagePanel& panel, f32 width) {
        device.draws.clear();
        Canvas canvas;
        canvas.begin(device, Mat4{1.0f});
        panel.draw(canvas, width, text);
        canvas.end();
    }

    const test::RecordedDraw* backdrop() const {
        const auto found = std::ranges::find_if(device.draws, [this](const test::RecordedDraw& d) {
            return d.texture == &device.whiteTexture();
        });
        return found == device.draws.end() ? nullptr : &*found;
    }

    /** The vertices of every glyph quad. */
    std::vector<ImmediateVertex> glyphVertices() const {
        std::vector<ImmediateVertex> out;
        for (const auto& draw : device.draws) {
            if (draw.texture == &sheet) {
                out.insert(out.end(), draw.vertices.begin(), draw.vertices.end());
            }
        }
        return out;
    }
};

f32 minX(const test::RecordedDraw& d) {
    f32 v = 1.0e9f;
    for (const auto& vertex : d.vertices) { v = std::min(v, vertex.position.x); }
    return v;
}
f32 maxX(const test::RecordedDraw& d) {
    f32 v = -1.0e9f;
    for (const auto& vertex : d.vertices) { v = std::max(v, vertex.position.x); }
    return v;
}
f32 minY(const test::RecordedDraw& d) {
    f32 v = 1.0e9f;
    for (const auto& vertex : d.vertices) { v = std::min(v, vertex.position.y); }
    return v;
}
f32 maxY(const test::RecordedDraw& d) {
    f32 v = -1.0e9f;
    for (const auto& vertex : d.vertices) { v = std::max(v, vertex.position.y); }
    return v;
}

bool hasColor(const std::vector<ImmediateVertex>& vertices, Color want) {
    return std::ranges::any_of(vertices, [&](const ImmediateVertex& v) {
        return v.color.r == want.r && v.color.g == want.g && v.color.b == want.b;
    });
}

ItemMessagePanel::Message message(std::string sender, std::string item, std::string receiver,
                                  ItemPriority priority = ItemPriority::Filler) {
    return {std::move(sender), std::move(receiver), std::move(item), priority};
}
} // namespace

// ---- storage ---------------------------------------------------------------------------------

TEST_CASE("a message joins the panel at full lifetime, newest first", "[item-message]") {
    ItemMessagePanel panel;
    REQUIRE(panel.count() == 0);
    panel.record(message("A", "B", "A"));
    panel.record(message("B", "A", "B", ItemPriority::Trap));
    REQUIRE(panel.count() == 2);
    CHECK(panel.entry(0).message.item == "A");
    CHECK(panel.entry(0).message.priority == ItemPriority::Trap);
    CHECK(panel.entry(1).message.item == "B");
    CHECK(panel.entry(0).ticksLeft == ItemMessagePanel::kLifetime);
}

TEST_CASE("the panel holds five messages and the oldest gives way", "[item-message]") {
    ItemMessagePanel panel;
    for (int i = 0; i < 6; ++i) {
        panel.record(message("A", "Item" + std::to_string(i), "B"));
    }
    REQUIRE(panel.count() == ItemMessagePanel::kMaxEntries);
    CHECK(panel.entry(0).message.item == "Item5");
    CHECK(panel.entry(ItemMessagePanel::kMaxEntries - 1).message.item == "Item1");
}

TEST_CASE("long names are cut where they are stored", "[item-message]") {
    ItemMessagePanel panel;
    const std::string longName(ItemMessagePanel::kNameCap + 10, 'A');
    panel.record(message(longName, longName, longName));
    CHECK(panel.entry(0).message.sender.size() == ItemMessagePanel::kNameCap);
    CHECK(panel.entry(0).message.item.size() == ItemMessagePanel::kNameCap);
    CHECK(panel.entry(0).message.receiver.size() == ItemMessagePanel::kNameCap);
}

TEST_CASE("messages count down and expire, keeping the newer ones in order", "[item-message]") {
    ItemMessagePanel panel;
    panel.record(message("A", "Old", "B"));
    panel.tick(ItemMessagePanel::kLifetime - 30);
    panel.record(message("A", "New", "B"));
    REQUIRE(panel.count() == 2);
    panel.tick(31);
    REQUIRE(panel.count() == 1);
    CHECK(panel.entry(0).message.item == "New");
    panel.tick(ItemMessagePanel::kLifetime + 1);
    CHECK(panel.count() == 0);
}

TEST_CASE("a message fades only over its last second", "[item-message]") {
    ItemMessagePanel panel;
    panel.record(message("A", "B", "A"));
    CHECK(panel.fade(0) == 1.0f);
    panel.tick(ItemMessagePanel::kLifetime - ItemMessagePanel::kFadeTicks);
    CHECK(panel.fade(0) == 1.0f);
    panel.tick(ItemMessagePanel::kFadeTicks / 2);
    CHECK(panel.fade(0) == 0.5f);
    CHECK(panel.fade(9) == 0.0f);
}

TEST_CASE("clearing empties the panel", "[item-message]") {
    ItemMessagePanel panel;
    panel.record(message("A", "B", "A"));
    panel.clear();
    CHECK(panel.count() == 0);
}

// ---- layout ----------------------------------------------------------------------------------

TEST_CASE("a short message sits on one line, with only the item run colored", "[item-message]") {
    const Stage stage;
    const auto lines = ItemMessagePanel::layout(stage.text, message("A", "B", "A"), 120);
    CHECK(lines[0].plain == "A sent B to A");
    CHECK(lines[1].plain.empty());
    REQUIRE(lines[0].runs.size() == 3);
    CHECK(lines[0].runs[0].text == "A sent");
    CHECK_FALSE(lines[0].runs[0].item);
    CHECK(lines[0].runs[1].text == " B");
    CHECK(lines[0].runs[1].item);
    CHECK(lines[0].runs[2].text == " to A");
    CHECK_FALSE(lines[0].runs[2].item);
}

TEST_CASE("a message wraps onto a second line at a word boundary", "[item-message]") {
    const Stage stage;
    // 24 px is 8 characters: "A sent B" fits, "A sent B to" does not.
    const auto lines = ItemMessagePanel::layout(stage.text, message("A", "B", "A"), 24);
    CHECK(lines[0].plain == "A sent B");
    CHECK(lines[1].plain == "to A");
}

TEST_CASE("text past the second line is cut with an ellipsis", "[item-message]") {
    const Stage stage;
    const auto lines = ItemMessagePanel::layout(stage.text, message("AAAA", "BBBB", "AAAA"), 24);
    CHECK(lines[0].plain == "AAAA");
    CHECK(lines[1].plain == "sent...");
}

TEST_CASE("a word longer than a line is broken, and the end is cut with an ellipsis",
          "[item-message]") {
    const Stage stage;
    const auto lines = ItemMessagePanel::layout(stage.text, message(std::string(10, 'A'), "B", "A"), 24);
    CHECK(lines[0].plain == "AAAAAAAA");
    CHECK(lines[1].plain == "AA se...");
}

TEST_CASE("a layout never exceeds its width", "[item-message]") {
    const Stage stage;
    for (const s32 limit : {24, 30, 45, 60, 120}) {
        const auto lines = ItemMessagePanel::layout(
            stage.text, message("AAAAAAA", "BBBBBBBBBBBB", "AAAAAAAAAAAAAA"), limit);
        for (const auto& line : lines) {
            CHECK(stage.text.measure(line.plain, ItemMessagePanel::kTextScale) <= limit);
        }
    }
}

// ---- drawing ---------------------------------------------------------------------------------

TEST_CASE("the panel is a quarter of the width, in the top-right corner", "[item-message]") {
    Stage stage;
    ItemMessagePanel panel;
    panel.record(message("A", "B", "A"));
    stage.paint(panel, 512.0f);
    const test::RecordedDraw* backdrop = stage.backdrop();
    REQUIRE(backdrop != nullptr);
    CHECK(maxX(*backdrop) == 512.0f - ItemMessagePanel::kEdgeMargin);
    CHECK(maxX(*backdrop) - minX(*backdrop) == 128.0f);
    CHECK(minY(*backdrop) == ItemMessagePanel::kTopMargin);
}

TEST_CASE("a short and a long message take the same height", "[item-message]") {
    Stage stage;
    ItemMessagePanel shortPanel;
    shortPanel.record(message("A", "B", "A"));
    stage.paint(shortPanel, 512.0f);
    const f32 shortHeight = maxY(*stage.backdrop()) - minY(*stage.backdrop());

    ItemMessagePanel longPanel;
    longPanel.record(message("A", std::string(30, 'B'), "A"));
    stage.paint(longPanel, 512.0f);
    const f32 longHeight = maxY(*stage.backdrop()) - minY(*stage.backdrop());

    // Two lines of 3 px plus the padding top and bottom.
    CHECK(shortHeight == 2.0f * 3.0f + 2.0f * ItemMessagePanel::kPadding);
    CHECK(longHeight == shortHeight);
}

TEST_CASE("each message adds one fixed block of height", "[item-message]") {
    Stage stage;
    ItemMessagePanel panel;
    panel.record(message("A", "B", "A"));
    panel.record(message("A", std::string(30, 'B'), "A"));
    stage.paint(panel, 512.0f);
    CHECK(maxY(*stage.backdrop()) - minY(*stage.backdrop()) ==
          2.0f * (2.0f * 3.0f) + 2.0f * ItemMessagePanel::kPadding);
}

TEST_CASE("the item name is drawn in its priority color and the rest in white", "[item-message]") {
    Stage stage;
    for (const ItemPriority priority :
         {ItemPriority::Filler, ItemPriority::Useful, ItemPriority::Progression, ItemPriority::Trap}) {
        ItemMessagePanel panel;
        panel.record(message("A", "B", "A", priority));
        stage.paint(panel, 512.0f);
        const auto vertices = stage.glyphVertices();
        CHECK(hasColor(vertices, ItemMessagePanel::colorFor(priority)));
        CHECK(hasColor(vertices, Color::white()));
    }
}

TEST_CASE("the four priority colors are distinct", "[item-message]") {
    const Color filler = ItemMessagePanel::colorFor(ItemPriority::Filler);
    const Color useful = ItemMessagePanel::colorFor(ItemPriority::Useful);
    const Color progression = ItemMessagePanel::colorFor(ItemPriority::Progression);
    const Color trap = ItemMessagePanel::colorFor(ItemPriority::Trap);
    // Light blue: blue-dominant and bright. Dark blue: blue-dominant and darker.
    CHECK(filler.b > filler.r);
    CHECK(useful.b > useful.r);
    CHECK(filler.g > useful.g);
    // Purple: red and blue both high, green low. Red: red-dominant.
    CHECK(progression.r > progression.g);
    CHECK(progression.b > progression.g);
    CHECK(trap.r > trap.g);
    CHECK(trap.r > trap.b);
    const auto same = [](Color a, Color b) { return a.r == b.r && a.g == b.g && a.b == b.b; };
    CHECK_FALSE(same(filler, useful));
    CHECK_FALSE(same(progression, trap));
}

TEST_CASE("the backdrop and the text fade together", "[item-message]") {
    Stage stage;
    ItemMessagePanel panel;
    panel.record(message("A", "B", "A"));
    stage.paint(panel, 512.0f);
    CHECK(stage.backdrop()->vertices[0].color.a == ItemMessagePanel::kBackdropAlpha);
    CHECK(stage.glyphVertices()[0].color.a == 255);
    panel.tick(ItemMessagePanel::kLifetime - ItemMessagePanel::kFadeTicks / 2);
    stage.paint(panel, 512.0f);
    CHECK(stage.backdrop()->vertices[0].color.a == ItemMessagePanel::kBackdropAlpha / 2);
    CHECK(stage.glyphVertices()[0].color.a < 255);
}

TEST_CASE("the backdrop stays solid while a newer message is fresh", "[item-message]") {
    Stage stage;
    ItemMessagePanel panel;
    panel.record(message("A", "B", "A"));
    panel.tick(ItemMessagePanel::kLifetime - ItemMessagePanel::kFadeTicks / 2);
    panel.record(message("B", "A", "B"));
    stage.paint(panel, 512.0f);
    CHECK(stage.backdrop()->vertices[0].color.a == ItemMessagePanel::kBackdropAlpha);
}

TEST_CASE("an empty panel draws nothing", "[item-message]") {
    Stage stage;
    ItemMessagePanel panel;
    stage.paint(panel, 512.0f);
    CHECK(stage.device.draws.empty());
    panel.record(message("A", "B", "A"));
    panel.tick(ItemMessagePanel::kLifetime + 1);
    stage.paint(panel, 512.0f);
    CHECK(stage.device.draws.empty());
}

TEST_CASE("a panel drawn before the font is bound draws nothing", "[item-message]") {
    test::FakeRenderDevice device;
    TextPainter unbound;
    ItemMessagePanel panel;
    panel.record(message("A", "B", "A"));
    Canvas canvas;
    canvas.begin(device, Mat4{1.0f});
    panel.draw(canvas, 512.0f, unbound);
    canvas.end();
    CHECK(device.draws.empty());
}
```

In `tests/CMakeLists.txt`, add after `game/hud/ItemReceiptLogTests.cpp`:

```cmake
    game/hud/ItemReceiptLogTests.cpp
    game/hud/ItemMessagePanelTests.cpp
```

- [x] **Step 2: Run to verify it fails**

```powershell
python scripts/build.py
```

Expected: FAIL: `cannot open include file: 'game/hud/ItemMessagePanel.h'`.

- [x] **Step 3: Create the header**

Create `src/game/hud/ItemMessagePanel.h`:

```cpp
#pragma once
#include <array>
#include <string>
#include <vector>
#include "engine/archipelago/ItemPriority.h"
#include "engine/core/Types.h"
#include "engine/math/Math.h"
#include "engine/ui/Canvas.h"
#include "engine/ui/TextPainter.h"

namespace gdl::game {

/**
 * The shared top-right panel of "{sender} sent {item} to {receiver}" messages: at most a few,
 * newest first, each living a while and fading as it goes. One panel serves every local player.
 * Presentation only: nothing reads it back and it changes nothing. Written only from the
 * Archipelago receipt paths, so a vanilla session never shows a message.
 *
 * Every message takes a fixed block of kLinesPerMessage lines, so all messages have the same
 * height. Text wraps within the panel and is cut with "..." past the last line. Only the item
 * name is colored (by priority); the rest is white.
 */
class ItemMessagePanel {
public:
    static constexpr usize kMaxEntries = 5;  ///< the oldest gives way
    static constexpr u16 kLifetime = 600;    ///< ~10 s at 60 fps
    static constexpr u16 kFadeTicks = 60;    ///< the last ~1 s, fading out
    static constexpr usize kNameCap = 32;    ///< each stored name is cut to this many characters
    static constexpr usize kLinesPerMessage = 2;
    // Layout, in virtual pixels of the 512 x 384 canvas. The panel is a quarter of the canvas
    // wide. Its top clears the boss meter and the auto-save icon, as the receipt log's did.
    static constexpr f32 kWidthFraction = 0.25f;
    static constexpr f32 kTopMargin = 44.0f;
    static constexpr f32 kEdgeMargin = 4.0f;
    static constexpr f32 kPadding = 4.0f;
    static constexpr f32 kTextScale = 0.30f;
    static constexpr u8 kBackdropAlpha = 140;

    /** What a message says. */
    struct Message {
        std::string sender;
        std::string receiver;
        std::string item;
        archipelago::ItemPriority priority = archipelago::ItemPriority::Filler;
    };

    struct Entry {
        Message message;
        u16 ticksLeft = kLifetime;
    };

    /** A stretch of one line drawn in one color: the item name's or the normal one. */
    struct Run {
        std::string text;
        bool item = false;
    };

    struct Line {
        std::vector<Run> runs;
        std::string plain; ///< the runs' text joined, for measuring
    };

    using Layout = std::array<Line, kLinesPerMessage>;

    /** The newest message, at full lifetime. The oldest gives way at the cap. */
    void record(const Message& message);

    /** Ages every message by `ticks`, dropping the ones that expire. */
    void tick(u32 ticks);

    /** 1.0 while the message has more than kFadeTicks left, then down to 0 as it runs out. */
    f32 fade(usize index) const;

    usize count() const { return m_count; }

    /** The message at `index`, newest first; `index` must be below count(). */
    const Entry& entry(usize index) const { return m_entries[index]; }

    void clear();

    /** A translucent backdrop and the live messages, anchored to the top-right of a virtual
     * canvas `width` wide. Draws nothing when empty or before the font is bound. */
    void draw(Canvas& canvas, f32 width, const TextPainter& text) const;

    /** The color of an item name of the given priority. */
    static Color colorFor(archipelago::ItemPriority priority);

    /** `message` laid out in kLinesPerMessage lines no wider than `limit` pixels at kTextScale. */
    static Layout layout(const TextPainter& text, const Message& message, s32 limit);

private:
    void drawMessage(Canvas& canvas, const TextPainter& text, usize index, f32 left, s32 limit,
                     s32 lineHeight) const;

    std::array<Entry, kMaxEntries> m_entries{};
    usize m_count = 0; ///< live entries, newest at index 0
};

} // namespace gdl::game
```

- [x] **Step 4: Create the implementation**

Create `src/game/hud/ItemMessagePanel.cpp`:

```cpp
#include "game/hud/ItemMessagePanel.h"
#include <algorithm>
#include <string_view>
#include <utility>

namespace gdl::game {
namespace {

using archipelago::ItemPriority;
using Line = ItemMessagePanel::Line;
using Layout = ItemMessagePanel::Layout;

constexpr usize kLines = ItemMessagePanel::kLinesPerMessage;
constexpr std::string_view kEllipsis = "...";

struct Token {
    std::string text;
    bool item = false;
};

std::string capped(const std::string& name) {
    return name.substr(0, ItemMessagePanel::kNameCap);
}

s32 widthOf(const TextPainter& text, const std::string& line) {
    return text.measure(line, ItemMessagePanel::kTextScale);
}

/** Adds the space-separated words of `part` to `tokens`. */
void splitInto(std::vector<Token>& tokens, std::string_view part, bool item) {
    usize start = 0;
    while (start < part.size()) {
        const usize end = part.find(' ', start);
        const usize stop = end == std::string_view::npos ? part.size() : end;
        if (stop > start) {
            tokens.push_back({std::string(part.substr(start, stop - start)), item});
        }
        start = stop + 1;
    }
}

std::vector<Token> tokensOf(const ItemMessagePanel::Message& message) {
    std::vector<Token> tokens;
    splitInto(tokens, message.sender, false);
    splitInto(tokens, "sent", false);
    splitInto(tokens, message.item, true);
    splitInto(tokens, "to", false);
    splitInto(tokens, message.receiver, false);
    return tokens;
}

/** Adds `word` to the end of `line`, after a space unless the line is empty, in the run of its
 * kind. */
void append(Line& line, std::string_view word, bool item) {
    std::string piece = line.plain.empty() ? std::string(word) : " " + std::string(word);
    line.plain += piece;
    if (!line.runs.empty() && line.runs.back().item == item) {
        line.runs.back().text += piece;
    } else {
        line.runs.push_back({std::move(piece), item});
    }
}

/** How many leading characters of `word` still fit `limit` after `line` (and `suffix`). */
usize fittingPrefix(const TextPainter& text, const Line& line, std::string_view word, s32 limit,
                    std::string_view suffix) {
    const std::string lead = line.plain.empty() ? std::string() : std::string(" ");
    usize count = word.size();
    while (count > 0) {
        const std::string candidate =
            line.plain + lead + std::string(word.substr(0, count)) + std::string(suffix);
        if (widthOf(text, candidate) <= limit) {
            break;
        }
        --count;
    }
    return count;
}

void trimLast(Line& line) {
    line.plain.pop_back();
    line.runs.back().text.pop_back();
    if (line.runs.back().text.empty()) {
        line.runs.pop_back();
    }
}

/** Ends `line` with "...": as much of `word` as fits, or, when none does, the line's own end
 * is trimmed to make room. */
void ellipsize(const TextPainter& text, Line& line, std::string_view word, bool item, s32 limit) {
    const usize count = fittingPrefix(text, line, word, limit, kEllipsis);
    if (count > 0) {
        append(line, std::string(word.substr(0, count)) + std::string(kEllipsis), item);
        return;
    }
    while (!line.plain.empty() && widthOf(text, line.plain + std::string(kEllipsis)) > limit) {
        trimLast(line);
    }
    if (line.runs.empty()) {
        line.runs.push_back({std::string(kEllipsis), item});
    } else {
        line.runs.back().text += kEllipsis;
    }
    line.plain += kEllipsis;
}

/** Fills the lines of one message word by word. */
class Filler {
public:
    Filler(const TextPainter& text, s32 limit) : m_text(text), m_limit(limit) {}

    void add(std::string_view word, bool item) {
        std::string rest(word);
        while (!rest.empty() && !m_full) {
            Line& line = m_lines[m_index];
            if (fits(line, rest)) {
                append(line, rest, item);
                return;
            }
            if (m_index + 1 == kLines) {
                ellipsize(m_text, line, rest, item, m_limit);
                m_full = true;
                return;
            }
            if (!line.plain.empty()) {
                ++m_index; // the whole word moves to the next line
                continue;
            }
            // Alone on a line and still too long: break it where the line ends.
            const usize count =
                std::max<usize>(fittingPrefix(m_text, line, rest, m_limit, {}), 1);
            append(line, std::string_view(rest).substr(0, count), item);
            rest.erase(0, count);
            ++m_index;
        }
    }

    const Layout& lines() const { return m_lines; }

private:
    bool fits(const Line& line, const std::string& word) const {
        const std::string candidate = line.plain.empty() ? word : line.plain + " " + word;
        return widthOf(m_text, candidate) <= m_limit;
    }

    const TextPainter& m_text;
    s32 m_limit;
    Layout m_lines{};
    usize m_index = 0;
    bool m_full = false;
};

} // namespace

void ItemMessagePanel::record(const Message& message) {
    // Newest at the front; at the cap the shift writes over the oldest instead of growing.
    const usize count = std::min(m_count + 1, kMaxEntries);
    for (usize i = count - 1; i > 0; --i) {
        m_entries[i] = std::move(m_entries[i - 1]);
    }
    Entry fresh;
    fresh.message = {capped(message.sender), capped(message.receiver), capped(message.item),
                     message.priority};
    m_entries[0] = std::move(fresh);
    m_count = count;
}

void ItemMessagePanel::tick(u32 ticks) {
    usize kept = 0;
    for (usize i = 0; i < m_count; ++i) {
        Entry& entry = m_entries[i];
        entry.ticksLeft = static_cast<u16>(
            static_cast<u32>(entry.ticksLeft) > ticks ? entry.ticksLeft - ticks : 0);
        if (entry.ticksLeft == 0) {
            continue;
        }
        if (kept != i) {
            m_entries[kept] = std::move(entry);
        }
        ++kept;
    }
    m_count = kept;
}

f32 ItemMessagePanel::fade(usize index) const {
    if (index >= m_count) {
        return 0.0f;
    }
    const u16 left = m_entries[index].ticksLeft;
    return left > kFadeTicks ? 1.0f : static_cast<f32>(left) / static_cast<f32>(kFadeTicks);
}

void ItemMessagePanel::clear() {
    m_entries = {};
    m_count = 0;
}

Color ItemMessagePanel::colorFor(ItemPriority priority) {
    switch (priority) {
    case ItemPriority::Useful: return Color{50, 80, 230, 255};        // dark blue
    case ItemPriority::Progression: return Color{190, 90, 255, 255};  // purple
    case ItemPriority::Trap: return Color{255, 60, 60, 255};          // red
    case ItemPriority::Filler: break;
    }
    return Color{140, 200, 255, 255}; // light blue
}

Layout ItemMessagePanel::layout(const TextPainter& text, const Message& message, s32 limit) {
    Filler filler(text, limit);
    for (const Token& token : tokensOf(message)) {
        filler.add(token.text, token.item);
    }
    return filler.lines();
}

void ItemMessagePanel::draw(Canvas& canvas, f32 width, const TextPainter& text) const {
    if (m_count == 0 || !text.ready()) {
        return; // TextPainter::draw verifies readiness; a HUD drawn before the font is bound
                // must not reach it.
    }
    const s32 lineHeight = text.lineHeight(kTextScale);
    const f32 panelWidth = width * kWidthFraction;
    const f32 left = width - kEdgeMargin - panelWidth;
    const f32 blockHeight = static_cast<f32>(lineHeight) * static_cast<f32>(kLinesPerMessage);
    const f32 panelHeight = static_cast<f32>(m_count) * blockHeight + 2.0f * kPadding;
    // Entries age together and the newest is always index 0, so its fade is the strongest one in
    // the panel: the backdrop dims only once every message is on its way out.
    canvas.fill(Rect{left, kTopMargin, panelWidth, panelHeight},
                Color{0, 0, 0, static_cast<u8>(static_cast<f32>(kBackdropAlpha) * fade(0))});
    const s32 limit = static_cast<s32>(panelWidth - 2.0f * kPadding);
    for (usize i = 0; i < m_count; ++i) {
        drawMessage(canvas, text, i, left, limit, lineHeight);
    }
}

void ItemMessagePanel::drawMessage(Canvas& canvas, const TextPainter& text, usize index,
                                   f32 left, s32 limit, s32 lineHeight) const {
    const Entry& entry = m_entries[index];
    const Layout lines = layout(text, entry.message, limit);
    const auto alpha = static_cast<u8>(255.0f * fade(index));
    const s32 top = static_cast<s32>(kTopMargin + kPadding) +
                    static_cast<s32>(index * kLinesPerMessage) * lineHeight;
    TextStyle style;
    style.scale = kTextScale;
    for (usize row = 0; row < kLinesPerMessage; ++row) {
        s32 x = static_cast<s32>(left + kPadding);
        const s32 y = top + static_cast<s32>(row) * lineHeight;
        for (const Run& run : lines[row].runs) {
            style.color = (run.item ? colorFor(entry.message.priority) : Color::white())
                              .withAlpha(alpha);
            x = text.draw(canvas, x, y, run.text, style);
        }
    }
}

} // namespace gdl::game
```

In `src/game/CMakeLists.txt`, add after `hud/ItemReceiptLog.cpp`:

```cmake
    hud/ItemReceiptLog.cpp
    hud/ItemMessagePanel.h
    hud/ItemMessagePanel.cpp
```

- [x] **Step 5: Build and run**

```powershell
python scripts/build.py
build\windows-ninja-debug\bin\tests.exe "[item-message]"
```

Expected: `All tests passed`. If a layout test fails on an exact string, print `lines[0].plain` and `lines[1].plain` and compare against the walk-through in the test comments (each character is 3 px, the limit is in pixels). Fix the code, not the expectation, unless the expectation arithmetic is wrong.

- [x] **Step 6: Format and commit**

```powershell
clang-format -i src/game/hud/ItemMessagePanel.h src/game/hud/ItemMessagePanel.cpp tests/game/hud/ItemMessagePanelTests.cpp
git add src/game/hud/ItemMessagePanel.h src/game/hud/ItemMessagePanel.cpp src/game/CMakeLists.txt tests/game/hud/ItemMessagePanelTests.cpp tests/CMakeLists.txt
git commit -m "feat(hud): add the shared item message panel" -m "Plane: GAUNTLETDA-3"
```

---

### Task 5: Message builders and player names

**Files:**
- Create: `src/game/hud/ReceiptMessages.h`, `src/game/hud/ReceiptMessages.cpp`
- Modify: `src/game/CMakeLists.txt`
- Test: `tests/game/hud/ReceiptMessagesTests.cpp`, `tests/CMakeLists.txt`

- [x] **Step 1: Write the failing test**

Create `tests/game/hud/ReceiptMessagesTests.cpp`:

```cpp
#include <catch2/catch_test_macros.hpp>
#include "engine/archipelago/ArchipelagoClient.h"
#include "engine/archipelago/ItemPriority.h"
#include "game/hud/ReceiptMessages.h"

namespace {
using namespace gdl::game;
using gdl::archipelago::ArchipelagoClient;
using gdl::archipelago::ItemPriority;
using gdl::archipelago::kFlagProgression;
using gdl::archipelago::kFlagTrap;
using gdl::archipelago::kFlagUseful;
using gdl::archipelago::LocationAssignment;
using gdl::archipelago::ap::Player;

constexpr int kOwn = 2;

PlayerRoster roster() {
    PlayerRoster players;
    players[1] = Player{0, 1, "alice-slot", "Alice", "Other"};
    players[2] = Player{0, 2, "tester", "Tester", "Gauntlet"};
    players[3] = Player{0, 3, "carol", "", "Other"};
    return players;
}
} // namespace

TEST_CASE("a player is named by alias, then slot name, then slot number", "[item-message]") {
    const PlayerRoster players = roster();
    CHECK(playerLabel(players, 1) == "Alice");
    CHECK(playerLabel(players, 3) == "carol");
    CHECK(playerLabel(players, 9) == "Player 9");
    CHECK(playerLabel({}, 4) == "Player 4");
}

TEST_CASE("a player with no slot is another player", "[item-message]") {
    CHECK(playerLabel(roster(), -1) == "Another player");
}

TEST_CASE("collecting an item of our own world names the Gauntlet player on both ends",
          "[item-message]") {
    const auto* apple = ArchipelagoClient::getItemMapping("Apple");
    REQUIRE(apple != nullptr);
    // Flags that would say trap: the item table must win for our own items.
    const LocationAssignment assignment{"Apple", kOwn, kFlagTrap};
    const auto message = pickupMessage(assignment, kOwn, roster());
    CHECK(message.sender == "Tester");
    CHECK(message.receiver == "Tester");
    CHECK(message.item == "Apple");
    CHECK(message.priority == apple->priority);
}

TEST_CASE("collecting an item for another player names them as the receiver", "[item-message]") {
    const LocationAssignment assignment{"Sword", 1, kFlagProgression | kFlagUseful};
    const auto message = pickupMessage(assignment, kOwn, roster());
    CHECK(message.sender == "Tester");
    CHECK(message.receiver == "Alice");
    CHECK(message.item == "Sword");
    CHECK(message.priority == ItemPriority::Progression);
}

TEST_CASE("another player's item is colored from its flags", "[item-message]") {
    const PlayerRoster players = roster();
    CHECK(pickupMessage({"Sword", 1, 0}, kOwn, players).priority == ItemPriority::Filler);
    CHECK(pickupMessage({"Sword", 1, kFlagUseful}, kOwn, players).priority == ItemPriority::Useful);
    CHECK(pickupMessage({"Sword", 1, kFlagTrap | kFlagProgression}, kOwn, players).priority ==
          ItemPriority::Trap);
}

TEST_CASE("an item of our own world that the table does not know uses its flags",
          "[item-message]") {
    const auto message = pickupMessage({"Mystery Item", kOwn, kFlagUseful}, kOwn, roster());
    CHECK(message.priority == ItemPriority::Useful);
    CHECK(message.receiver == "Tester");
}

TEST_CASE("a received item names its sender and the Gauntlet player", "[item-message]") {
    const auto message = receivedMessage(1, "Key", ItemPriority::Useful, kOwn, roster());
    CHECK(message.sender == "Alice");
    CHECK(message.receiver == "Tester");
    CHECK(message.item == "Key");
    CHECK(message.priority == ItemPriority::Useful);
}

TEST_CASE("a received item from our own world names the Gauntlet player as sender",
          "[item-message]") {
    const auto message = receivedMessage(kOwn, "Key", ItemPriority::Filler, kOwn, roster());
    CHECK(message.sender == "Tester");
    CHECK(message.receiver == "Tester");
}

TEST_CASE("a received item with no known sender says another player sent it", "[item-message]") {
    const auto message = receivedMessage(-1, "Key", ItemPriority::Filler, kOwn, roster());
    CHECK(message.sender == "Another player");
    CHECK(message.receiver == "Tester");
}

TEST_CASE("a sender missing from the player list is named by slot number", "[item-message]") {
    const auto message = receivedMessage(7, "Key", ItemPriority::Filler, kOwn, roster());
    CHECK(message.sender == "Player 7");
}
```

In `tests/CMakeLists.txt` add after `game/hud/ItemMessagePanelTests.cpp`:

```cmake
    game/hud/ReceiptMessagesTests.cpp
```

- [x] **Step 2: Run to verify it fails**

```powershell
python scripts/build.py
```

Expected: FAIL: `cannot open include file: 'game/hud/ReceiptMessages.h'`.

- [x] **Step 3: Implement**

Create `src/game/hud/ReceiptMessages.h`:

```cpp
#pragma once
#include <map>
#include <string>
#include <string_view>
#include "engine/archipelago/ApTypes.h"
#include "engine/archipelago/ArchipelagoClient.h"
#include "engine/archipelago/ItemPriority.h"
#include "game/hud/ItemMessagePanel.h"

namespace gdl::game {

/** The players of the multiworld by slot, as ArchipelagoClient::playerList() returns them. */
using PlayerRoster = std::map<int, archipelago::ap::Player>;

/** How a message names a slot: the player's alias, else their slot name, else "Player {slot}"
 * when the slot is not listed, and "Another player" when there is no slot at all (-1). */
std::string playerLabel(const PlayerRoster& players, int slot);

/**
 * The message for an item the local party just collected: the Gauntlet player (`ownSlot`) is the
 * sender, the owner of the item (`assignment.player`) the receiver. The priority of an item of
 * our own world comes from the game's item table, and any other from the scout flags.
 */
ItemMessagePanel::Message pickupMessage(const archipelago::LocationAssignment& assignment,
                                        int ownSlot, const PlayerRoster& players);

/** The message for an item the server sent the Gauntlet player (`ownSlot`) from `senderSlot`. */
ItemMessagePanel::Message receivedMessage(int senderSlot, std::string_view itemName,
                                          archipelago::ItemPriority priority, int ownSlot,
                                          const PlayerRoster& players);

} // namespace gdl::game
```

Create `src/game/hud/ReceiptMessages.cpp`:

```cpp
#include "game/hud/ReceiptMessages.h"

namespace gdl::game {

std::string playerLabel(const PlayerRoster& players, int slot) {
    if (slot < 0) {
        return "Another player";
    }
    const auto found = players.find(slot);
    if (found != players.end()) {
        if (!found->second.alias.empty()) {
            return found->second.alias;
        }
        if (!found->second.name.empty()) {
            return found->second.name;
        }
    }
    return "Player " + std::to_string(slot);
}

ItemMessagePanel::Message pickupMessage(const archipelago::LocationAssignment& assignment,
                                        int ownSlot, const PlayerRoster& players) {
    archipelago::ItemPriority priority = archipelago::priorityFromFlags(assignment.flags);
    if (assignment.player == ownSlot) {
        if (const auto* const mapping =
                archipelago::ArchipelagoClient::getItemMapping(assignment.itemName)) {
            priority = mapping->priority;
        }
    }
    return {playerLabel(players, ownSlot), playerLabel(players, assignment.player),
            assignment.itemName, priority};
}

ItemMessagePanel::Message receivedMessage(int senderSlot, std::string_view itemName,
                                          archipelago::ItemPriority priority, int ownSlot,
                                          const PlayerRoster& players) {
    return {playerLabel(players, senderSlot), playerLabel(players, ownSlot),
            std::string(itemName), priority};
}

} // namespace gdl::game
```

In `src/game/CMakeLists.txt` add after the panel files:

```cmake
    hud/ItemMessagePanel.cpp
    hud/ReceiptMessages.h
    hud/ReceiptMessages.cpp
```

- [x] **Step 4: Build and run**

```powershell
python scripts/build.py
build\windows-ninja-debug\bin\tests.exe "[item-message]"
```

Expected: `All tests passed`.

- [x] **Step 5: Format and commit**

```powershell
clang-format -i src/game/hud/ReceiptMessages.h src/game/hud/ReceiptMessages.cpp tests/game/hud/ReceiptMessagesTests.cpp
git add src/game/hud/ReceiptMessages.h src/game/hud/ReceiptMessages.cpp src/game/CMakeLists.txt tests/game/hud/ReceiptMessagesTests.cpp tests/CMakeLists.txt
git commit -m "feat(hud): build item messages from pickups and received items" -m "Plane: GAUNTLETDA-3"
```

---

### Task 6: `PartyHud` owns, steps, clears and draws the panel

**Files:**
- Modify: `src/game/hud/PartyHud.h`, `src/game/hud/PartyHud.cpp`
- Test: `tests/game/hud/PartyHudMessagesTests.cpp`, `tests/CMakeLists.txt`

- [x] **Step 1: Write the failing test**

Create `tests/game/hud/PartyHudMessagesTests.cpp`:

```cpp
#include <catch2/catch_test_macros.hpp>
#include "game/hud/ItemMessagePanel.h"
#include "game/hud/PartyHud.h"

using namespace gdl::game;
using gdl::archipelago::ItemPriority;

namespace {
ItemMessagePanel::Message sample() {
    return {"Tester", "Alice", "Sword", ItemPriority::Trap};
}
} // namespace

TEST_CASE("the message panel ages on the receipt step and clears with the hud",
          "[game][party-hud][item-message]") {
    PartyHud hud;
    hud.messages().record(sample());
    REQUIRE(hud.messages().count() == 1);
    hud.stepReceipts(ItemMessagePanel::kLifetime - 1);
    REQUIRE(hud.messages().count() == 1);
    hud.stepReceipts(1);
    REQUIRE(hud.messages().count() == 0);

    hud.messages().record(sample());
    hud.clear();
    REQUIRE(hud.messages().count() == 0);
}

TEST_CASE("a negative or oversized step cannot wrap the message countdown",
          "[game][party-hud][item-message]") {
    PartyHud hud;
    hud.messages().record(sample());
    hud.stepReceipts(-4);
    REQUIRE(hud.messages().entry(0).ticksLeft == ItemMessagePanel::kLifetime);
    hud.stepReceipts(ItemMessagePanel::kLifetime + 1000);
    REQUIRE(hud.messages().count() == 0);
}

TEST_CASE("the old receipt log still ages beside the message panel",
          "[game][party-hud][item-message]") {
    PartyHud hud;
    hud.receipts().record(0, "Key", 1);
    hud.messages().record(sample());
    hud.stepReceipts(ItemReceiptLog::kLifetime + 1);
    REQUIRE(hud.receipts().log(0).count == 0);
    REQUIRE(hud.messages().count() == 0);
}
```

In `tests/CMakeLists.txt` add after `game/hud/ReceiptMessagesTests.cpp`:

```cmake
    game/hud/PartyHudMessagesTests.cpp
```

- [x] **Step 2: Run to verify it fails**

```powershell
python scripts/build.py
```

Expected: FAIL: `'messages': is not a member of 'gdl::game::PartyHud'`.

- [x] **Step 3: Implement**

In `src/game/hud/PartyHud.h`:

1. Add `#include "game/hud/ItemMessagePanel.h"` before `#include "game/hud/ItemReceiptLog.h"`.

2. Replace

```cpp
    /** Ages every box by `ticks`; call it once per frame with the frame's ticks. */
    void stepReceipts(s32 ticks) { m_receipts.tickAll(static_cast<u32>(std::max(ticks, 0))); }
    /** Draws every box with something up, in the top-right of a `width`-wide canvas. */
    void drawReceipts(Canvas& canvas, const TextPainter& text, f32 width) const;
```

with

```cpp
    /**
     * The shared "{sender} sent {item} to {receiver}" panel. Like the receipt log it is
     * presentation, not party state, so a local rewind and the native-state digest leave it
     * alone. Only the Archipelago receipt paths write it.
     */
    ItemMessagePanel& messages() { return m_messages; }
    const ItemMessagePanel& messages() const { return m_messages; }
    /** Ages the receipt log and the message panel by `ticks`; call it once per frame with the
     * frame's ticks. */
    void stepReceipts(s32 ticks) {
        const auto aged = static_cast<u32>(std::max(ticks, 0));
        m_receipts.tickAll(aged);
        m_messages.tick(aged);
    }
    /** Draws the message panel, in the top-right of a `width`-wide canvas. The per-player
     * receipt log is still kept (see receipts()) but is no longer drawn. */
    void drawReceipts(Canvas& canvas, const TextPainter& text, f32 width) const;
```

3. Next to `ItemReceiptLog m_receipts;` add:

```cpp
    ItemMessagePanel m_messages;
```

In `src/game/hud/PartyHud.cpp`:

1. After `m_receipts.clear();` in `PartyHud::clear()` add:

```cpp
    m_messages.clear();
```

2. Replace the body of `drawReceipts`:

```cpp
void PartyHud::drawReceipts(Canvas& canvas, const TextPainter& text, f32 width) const {
    m_messages.draw(canvas, width, text);
}
```

- [x] **Step 4: Build and run**

```powershell
python scripts/build.py
build\windows-ninja-debug\bin\tests.exe "[party-hud],[receipt-log],[item-message]"
```

Expected: `All tests passed`, including the existing party HUD and receipt log tests.

- [x] **Step 5: Commit**

```powershell
git add src/game/hud/PartyHud.h src/game/hud/PartyHud.cpp tests/game/hud/PartyHudMessagesTests.cpp tests/CMakeLists.txt
git commit -m "feat(hud): draw the shared item message panel instead of the per-player log" -m "Plane: GAUNTLETDA-3"
```

---

### Task 7: Received items add one message each

**Files:**
- Modify: `src/game/party/ReceivedItemApplier.h`, `src/game/party/ReceivedItemApplier.cpp`
- Test: `tests/game/party/ReceivedItemMessageTests.cpp`, `tests/CMakeLists.txt`

- [x] **Step 1: Write the failing test**

Create `tests/game/party/ReceivedItemMessageTests.cpp`:

```cpp
#include <array>
#include <cstdint>
#include <catch2/catch_test_macros.hpp>
#include "engine/archipelago/ArchipelagoClient.h"
#include "engine/archipelago/ProgressionItems.h"
#include "game/characters/CharacterSave.h"
#include "game/characters/ClassData.h"
#include "game/hud/ItemMessagePanel.h"
#include "game/party/ReceivedItemApplier.h"

namespace {
using namespace gdl;
using namespace gdl::game;
using gdl::archipelago::ArchipelagoClient;
using gdl::archipelago::ItemPriority;
using gdl::archipelago::PendingItem;

constexpr int kOwn = 2;

int64_t idOf(const char* name) {
    const auto* mapping = ArchipelagoClient::getItemMapping(name);
    REQUIRE(mapping != nullptr);
    return mapping->archipelagoId;
}

/** A client one connection in, holding one received item from `senderSlot`. */
struct Session {
    ArchipelagoClient client;
    explicit Session(const char* item, int senderSlot) {
        ArchipelagoClient::resetSessionForTest();
        client.markActive();
        client.setOwnSlotForTest(kOwn);
        ArchipelagoClient::ingestItemClearForTest();
        client.bindCheckedSession("seed", kOwn);
        client.loadReceivedLedger("");
        ArchipelagoClient::ingestItemReceivedForTest(idOf(item), senderSlot);
        client.pumpReceipts();
    }
    ~Session() { ArchipelagoClient::resetSessionForTest(); }
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;
};

void spawnBoth(std::array<PlayerRuntime, 2>& players) {
    players[0].actor.spawn(0, players[0].actor.save(), nullptr, Vec3{0.0f}, 0.0f);
    players[1].actor.spawn(1, players[1].actor.save(), nullptr, Vec3{0.0f}, 0.0f);
}
} // namespace

TEST_CASE("applying an item reports its priority from the item table",
          "[archipelago][receipts][applier][item-message]") {
    CharacterSave save;
    save.progress().health = 100;
    std::array<ReceivedRecipient, 1> recipients{ReceivedRecipient{&save, 0, true}};
    const ClassDataSet classes;
    const auto done = applyReceivedItem(recipients, PendingItem{idOf("Key"), false}, classes, true);
    CHECK(done.priority == ArchipelagoClient::getItemMapping("Key")->priority);
    // A flag item is a progression mapping.
    const auto shard = applyReceivedItem(recipients, PendingItem{archipelago::kShardItemBase, true},
                                         classes, true);
    CHECK(shard.priority == ItemPriority::Progression);
}

TEST_CASE("one message names the sender, whoever in the party took the item",
          "[archipelago][receipts][applier][item-message]") {
    Session s("Key", 1);
    std::array<PlayerRuntime, 2> players;
    spawnBoth(players);
    PartyHud hud;
    const ClassDataSet classes;
    applyPendingReceipts(players, hud, classes, true);
    REQUIRE(hud.receipts().log(1).count == 1); // both members took it (the old log is per player)
    REQUIRE(hud.messages().count() == 1);      // the shared panel says it once
    const auto& message = hud.messages().entry(0).message;
    CHECK(message.item == "Key");
    CHECK(message.sender == "Player 1"); // no live session here, so no names: the slot number
    CHECK(message.receiver == "Player 2");
    CHECK(message.priority == ArchipelagoClient::getItemMapping("Key")->priority);
}

TEST_CASE("an item from nobody known says another player sent it",
          "[archipelago][receipts][applier][item-message]") {
    Session s("Key", -1);
    std::array<PlayerRuntime, 2> players;
    spawnBoth(players);
    PartyHud hud;
    const ClassDataSet classes;
    applyPendingReceipts(players, hud, classes, true);
    REQUIRE(hud.messages().count() == 1);
    CHECK(hud.messages().entry(0).message.sender == "Another player");
}

TEST_CASE("an item from our own world names the Gauntlet player as sender",
          "[archipelago][receipts][applier][item-message]") {
    Session s("Key", kOwn);
    std::array<PlayerRuntime, 2> players;
    spawnBoth(players);
    PartyHud hud;
    const ClassDataSet classes;
    applyPendingReceipts(players, hud, classes, true);
    REQUIRE(hud.messages().count() == 1);
    CHECK(hud.messages().entry(0).message.sender == hud.messages().entry(0).message.receiver);
}

TEST_CASE("an item nobody could take adds no message, and neither does a departed party",
          "[archipelago][receipts][applier][item-message]") {
    Session s("Key", 1);
    std::array<PlayerRuntime, 1> players;
    players[0].departed = true; // nobody to give it to: the item stays queued
    PartyHud hud;
    const ClassDataSet classes;
    applyPendingReceipts(players, hud, classes, true);
    CHECK(hud.messages().count() == 0);
    // Now a member who cannot take it: the key ring is full, so it is dropped and not announced.
    players[0].departed = false;
    players[0].actor.save().progress().inventory.keys = 9;
    applyPendingReceipts(players, hud, classes, true);
    CHECK(hud.messages().count() == 0);
}

TEST_CASE("an item the server replays is announced once", "[archipelago][receipts][applier][item-message]") {
    Session s("Key", 1);
    std::array<PlayerRuntime, 1> players;
    players[0].actor.spawn(0, players[0].actor.save(), nullptr, Vec3{0.0f}, 0.0f);
    PartyHud hud;
    const ClassDataSet classes;
    applyPendingReceipts(players, hud, classes, true);
    REQUIRE(hud.messages().count() == 1);
    // The server replays the whole list from position one on a reconnect: the ledger already
    // processed position 1, so the replayed Key queues nothing and the panel stays at one message.
    ArchipelagoClient::ingestItemClearForTest();
    s.client.bindCheckedSession("seed", kOwn);
    ArchipelagoClient::ingestItemReceivedForTest(idOf("Key"), 1);
    s.client.pumpReceipts();
    applyPendingReceipts(players, hud, classes, true);
    CHECK(hud.messages().count() == 1);
}
```

In `tests/CMakeLists.txt` add after `game/party/ReceivedItemApplierTests.cpp`:

```cmake
    game/party/ReceivedItemMessageTests.cpp
```

- [x] **Step 2: Run to verify it fails**

```powershell
python scripts/build.py
```

Expected: FAIL: `'priority': is not a member of 'gdl::game::ReceivedApplication'`.

- [x] **Step 3: Implement**

In `src/game/party/ReceivedItemApplier.h`:

1. Add `#include "engine/archipelago/ItemPriority.h"` after `#include "engine/archipelago/ReceivedLedger.h"`.
2. In `struct ReceivedApplication`, after the `name` member add:

```cpp
    /** The item's priority from the item table; Filler for an id the table does not know. */
    archipelago::ItemPriority priority = archipelago::ItemPriority::Filler;
```

In `src/game/party/ReceivedItemApplier.cpp`:

1. Add `#include "game/hud/ReceiptMessages.h"` after `#include "game/level/ArchipelagoItemTable.h"`.
2. In `applyReceivedItem`, directly after `result.name = mapping->name; // the name the receipt log shows` add:

```cpp
    result.priority = mapping->priority;
```

3. In `applyPendingReceipts`, replace

```cpp
    const auto pending = client->takePendingItems();
    for (const archipelago::PendingItem& item : pending) {
        const ReceivedApplication done = applyReceivedItem(recipients, item, classes, autoActivate);
        for (const usize index : done.carded) {
            hud.pickups().addCard(recipients[index].player, done.card);
        }
        for (const usize index : done.taken) {
            hud.receipts().record(recipients[index].player, done.name, 1);
        }
    }
```

with

```cpp
    const auto pending = client->takePendingItems();
    // One copy of the player list serves every item taken this frame.
    const PlayerRoster roster = pending.empty() ? PlayerRoster{} : client->playerList();
    for (const archipelago::PendingItem& item : pending) {
        const ReceivedApplication done = applyReceivedItem(recipients, item, classes, autoActivate);
        for (const usize index : done.carded) {
            hud.pickups().addCard(recipients[index].player, done.card);
        }
        for (const usize index : done.taken) {
            hud.receipts().record(recipients[index].player, done.name, 1);
        }
        if (!done.taken.empty()) {
            // The shared panel says it once, however many members took it.
            hud.messages().record(receivedMessage(item.senderSlot, done.name, done.priority,
                                                  client->localSlot(), roster));
        }
    }
```

- [x] **Step 4: Build and run**

```powershell
python scripts/build.py
build\windows-ninja-debug\bin\tests.exe "[applier],[item-message]"
```

Expected: `All tests passed`, including the existing `ReceivedItemApplierTests`.

- [x] **Step 5: Format and commit**

```powershell
clang-format -i src/game/party/ReceivedItemApplier.h src/game/party/ReceivedItemApplier.cpp tests/game/party/ReceivedItemMessageTests.cpp
git add src/game/party/ReceivedItemApplier.h src/game/party/ReceivedItemApplier.cpp tests/game/party/ReceivedItemMessageTests.cpp tests/CMakeLists.txt
git commit -m "feat(archipelago): announce each received item once with its sender" -m "Plane: GAUNTLETDA-3"
```

---

### Task 8: Collected items add a message

**Files:**
- Modify: `src/game/level/ArchipelagoLocationChecks.cpp`
- Test: `tests/game/level/ArchipelagoPickupMessageTests.cpp`, `tests/CMakeLists.txt`

- [x] **Step 1: Write the failing test**

Create `tests/game/level/ArchipelagoPickupMessageTests.cpp`. The `Session` and `OneBarrel` fixtures below are copies of the file-local ones in `ArchipelagoTakenPickupTests.cpp`, trimmed to what these tests need.

```cpp
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>
#include <catch2/catch_test_macros.hpp>
#include "engine/archipelago/ArchipelagoClient.h"
#include "../../engine/world/SampleLevel.h"
#include "FakeRenderDevice.h"
#include "game/hud/PartyHud.h"
#include "game/level/ArchipelagoLocationChecks.h"
#include "game/level/Breakables.h"
#include "game/level/Chests.h"

namespace {
using namespace gdl;
using namespace gdl::game;
using gdl::archipelago::ArchipelagoClient;
using gdl::archipelago::ItemPriority;

constexpr s32 kBarrelInstance = 14; // "Town - Fields - Barrel 1", location 29 of LEVELG1
constexpr s32 kBarrelLocation = 29;
constexpr usize kDroppedItem = 5;
constexpr s32 kSomeRecord = 1;
constexpr int kTrapFlag = 4;

/** A client one connection in, with the Apple the seed put at the barrel's location. */
struct Session {
    ArchipelagoClient client;
    Session() {
        ArchipelagoClient::resetSessionForTest();
        client.markActive();
        client.setArchipelagoModeSelected(true);
        client.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready);
        client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
        ArchipelagoClient::ingestItemClearForTest();
        client.bindCheckedSession("seed", 1);
        client.loadReceivedLedger("");
        ArchipelagoClient::ingestValidLocationsForTest("[29,62]");
        client.cacheAssignmentForTest(kBarrelLocation, "Apple");
        ArchipelagoClient::ingestSlotOptionForTest(ArchipelagoClient::kBarrelRandomizationKey,
                                                   "true");
    }
    ~Session() { ArchipelagoClient::resetSessionForTest(); }
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;
};

/** One item-holding barrel at ItemInstance index 14, in a level of fourteen fillers. */
struct OneBarrel {
    test::FakeRenderDevice device;
    WorldLayout layout;
    ItemArchive items;
    Breakables barrels;
    Chests chests;
    explicit OneBarrel(std::string_view name) {
        const auto directory = test::sampleLevel(name);
        std::string instances;
        for (s32 i = 0; i < kBarrelInstance; ++i) {
            instances += R"({"info":1,"position":[500,0,0],"params":[0,0,0,0,0,0,0,0,0,0,0,0]},)";
        }
        instances += R"({"info":0,"position":[0,0,0],"params":[1,0,0,0,0,0,0,0,0,0,0,0]})";
        writeTextFile(directory / "world.json",
                      R"({"objects":[{"name":"WALL","position":[0,0,0],"flags":4100}],
          "itemInfos":[
            {"type":2,"subtype":43,"name":"BARREL","radius":1,"height":3,"armor":1,"hitPoints":5},
            {"type":1,"subtype":2,"name":"KEY","radius":1,"value":1}],
          "itemInstances":[)" +
                          instances + "]}");
        writeTextFile(directory / "animations.json", R"({"trees":[
          {"name":"BARREL","nodes":[{"name":"ROOT","object":"WALL","parent":-1,"position":[0,0,0]}],
           "sequences":[{"name":"WHOLE","frames":2,"rate":30},
             {"name":"ACTIVE","frames":45,"rate":30,
              "tracks":[{"node":0,"flags":2,"frames":[0,44],"values":[0,1.3]}]},
             {"name":"DONE","frames":0}]}]})");
        REQUIRE(layout.load(directory));
        REQUIRE(items.load(directory));
        REQUIRE(barrels.bind(device, layout, AssetScope(items), nullptr));
        barrels.setPlayerCount(1);
        REQUIRE(barrels.size() == 1);
    }
    /** The barrel's seeded item was released and the player took it. */
    void release() {
        REQUIRE(barrels.applyArchipelagoItem(kBarrelInstance, kSomeRecord, 0));
        barrels.noteReleased(0, kDroppedItem);
    }
};
} // namespace

TEST_CASE("taking an item of our own world adds a message naming the Gauntlet player twice",
          "[archipelago][barrel][taken-pickup][item-message]") {
    Session s;
    OneBarrel level("pickup-message-own");
    level.release();
    PartyHud hud;
    logTakenPickupReceipt(hud, 1, "LEVELG1", level.chests, level.barrels, kDroppedItem, -1);
    REQUIRE(hud.messages().count() == 1);
    const auto& message = hud.messages().entry(0).message;
    CHECK(message.item == "Apple");
    CHECK(message.sender == message.receiver);
    CHECK(message.sender == "Player 1"); // no live session here, so no names: the slot number
    CHECK(message.priority == ArchipelagoClient::getItemMapping("Apple")->priority);
    CHECK(hud.receipts().log(1).count == 1); // the old log is still written
}

TEST_CASE("taking an item that belongs to another player names them as the receiver",
          "[archipelago][barrel][taken-pickup][item-message]") {
    Session s;
    s.client.cacheAssignmentForTest(kBarrelLocation, "Sword", 3, kTrapFlag);
    OneBarrel level("pickup-message-other");
    level.release();
    PartyHud hud;
    logTakenPickupReceipt(hud, 0, "LEVELG1", level.chests, level.barrels, kDroppedItem, -1);
    REQUIRE(hud.messages().count() == 1);
    const auto& message = hud.messages().entry(0).message;
    CHECK(message.item == "Sword");
    CHECK(message.sender == "Player 1");
    CHECK(message.receiver == "Player 3");
    CHECK(message.priority == ItemPriority::Trap);
}

TEST_CASE("a pickup that handed nothing over adds no message", "[archipelago][barrel][taken-pickup][item-message]") {
    Session s;
    OneBarrel level("pickup-message-vanilla"); // the barrel kept its vanilla contents
    PartyHud hud;
    logTakenPickupReceipt(hud, 0, "LEVELG1", level.chests, level.barrels, kDroppedItem, -1);
    CHECK(hud.messages().count() == 0);
}

TEST_CASE("a pickup whose item was not scouted adds no message",
          "[archipelago][barrel][taken-pickup][item-message]") {
    Session s;
    s.client.cacheAssignmentForTest(kBarrelLocation, "");
    OneBarrel level("pickup-message-unscouted");
    level.release();
    PartyHud hud;
    logTakenPickupReceipt(hud, 0, "LEVELG1", level.chests, level.barrels, kDroppedItem, -1);
    CHECK(hud.messages().count() == 0);
}
```

In `tests/CMakeLists.txt`, add after `game/level/ArchipelagoTakenPickupTests.cpp` (search for it; it is in the same `add_executable(tests ...)` list):

```cmake
    game/level/ArchipelagoPickupMessageTests.cpp
```

- [x] **Step 2: Run to verify it fails**

```powershell
python scripts/build.py
build\windows-ninja-debug\bin\tests.exe "[taken-pickup][item-message]"
```

Expected: the build passes (the API already exists). The first two tests FAIL with `hud.messages().count() == 0` (REQUIRE `1`). The last two pass. If the fixtures do not compile, compare them line by line with `ArchipelagoTakenPickupTests.cpp` (includes and `OneBarrel`); they must match.

- [x] **Step 3: Implement**

In `src/game/level/ArchipelagoLocationChecks.cpp`:

1. Add `#include "game/hud/ReceiptMessages.h"` after `#include "game/hud/PartyHud.h"`.
2. At the end of `logTakenPickupReceipt`, replace

```cpp
    const std::string name =
        archipelago::ArchipelagoClient::current()->assignedItemName(location->archipelagoId);
    if (name.empty()) {
        return; // not scouted yet, so not randomized from this client's knowledge either
    }
    hud.receipts().record(player, name, 1);
}
```

with

```cpp
    auto* const client = archipelago::ArchipelagoClient::current();
    const auto assigned = client->assignment(location->archipelagoId);
    if (!assigned || assigned->itemName.empty()) {
        return; // not scouted yet, so not randomized from this client's knowledge either
    }
    hud.receipts().record(player, assigned->itemName, 1);
    hud.messages().record(pickupMessage(*assigned, client->localSlot(), client->playerList()));
}
```

- [x] **Step 4: Build and run**

```powershell
python scripts/build.py
build\windows-ninja-debug\bin\tests.exe "[taken-pickup],[item-message],[receipt-log]"
```

Expected: `All tests passed`, including the existing `ArchipelagoTakenPickupTests` and the four new cases.

- [x] **Step 5: Format and commit**

```powershell
clang-format -i src/game/level/ArchipelagoLocationChecks.cpp tests/game/level/ArchipelagoPickupMessageTests.cpp
git add src/game/level/ArchipelagoLocationChecks.cpp tests/game/level/ArchipelagoPickupMessageTests.cpp tests/CMakeLists.txt
git commit -m "feat(archipelago): announce each collected item with its receiver" -m "Plane: GAUNTLETDA-3"
```

---

### Task 9: Whole-project verification and a manual check

**Files:** none (fixes go in the file that owns the failure).

- [x] **Step 1: Format the whole project and confirm it is clean**

```powershell
Get-ChildItem -Recurse src,tests -Include *.h,*.cpp | ForEach-Object { clang-format --dry-run --Werror $_.FullName }
```

Expected: no output. Fix any file it names with `clang-format -i <file>`, then re-run. (If the repo has a different format script, such as one under `scripts/`, use it and its check mode instead.)

- [x] **Step 2: Run the complete unit test suite**

```powershell
python scripts/build.py --test
```

Expected: ctest ends with `100% tests passed`. Any failure in a pre-existing test means a regression: fix the source, never the test.

- [x] **Step 3: Run the script tests the repo also runs**

```powershell
python -m unittest discover -s tests/scripts
```

Expected: `OK`.

- [x] **Step 4: Lint what changed**

```powershell
python scripts/lint.py --changed feat/custom-archipelago-library
```

Expected: no findings. Fix any finding in the new code (no `NOLINT` without a stated reason).

- [x] **Step 5: Confirm no existing test was touched**

```powershell
git diff --stat feat/custom-archipelago-library -- tests | Select-String -NotMatch "ItemPriorityTests|ReceivedLedgerSenderTests|ArchipelagoClientSenderTests|ItemMessagePanelTests|ReceiptMessagesTests|PartyHudMessagesTests|ReceivedItemMessageTests|ArchipelagoPickupMessageTests|CMakeLists"
```

Expected: only the summary line (`N files changed ...`) remains. `tests/CMakeLists.txt` may only gain lines. Run `git diff feat/custom-archipelago-library -- tests/CMakeLists.txt` and confirm every changed line starts with `+`.

- [ ] **Step 6: Manual check in the game**

Build the release preset (`python scripts/build.py --run -- --title`), connect to an Archipelago test server or use a scenario with an Archipelago seed, and check each item below. Record the result in the PR description.

1. Collect an item from your own world: the panel reads "{your name} sent {item} to {your name}".
2. Collect an item that belongs to another player: "{your name} sent {item} to {their name}".
3. Have another player send you an item: "{their name} sent {item} to {your name}".
4. Item name colors: Filler light blue, Useful dark blue (**check it is readable on the dark backdrop**), Progression purple, Trap red. Rest of the text white.
5. The panel is about a quarter of the screen wide, top-right, with smaller text than before.
6. A long item or player name wraps to a second line and ends in "..." if still too long. A short and a long message take the same height.
7. Two local players share one panel. An item sent to the party makes one message.
8. Messages fade after about 10 seconds. Five messages at most.
9. A vanilla (non-Archipelago) session shows no panel.

If the dark blue is hard to read, adjust the `Useful` color in `ItemMessagePanel::colorFor` (the test only requires it to stay blue-dominant and darker than Filler), then re-run Step 2.

- [x] **Step 7: Commit any fixes**

```powershell
git status --short
git add -A src tests
git commit -m "fix(hud): address verification findings for the item message panel" -m "Plane: GAUNTLETDA-3"
```

Skip the commit when nothing changed.

---

### Task 10: QA review and pull request

- [x] **Step 1: Independent QA review**

Run the `qa-review` skill. Give the reviewer:
- the acceptance criteria from `Spec.md` section 18,
- the diff: `git diff feat/custom-archipelago-library...HEAD`,
- the new test files listed in the matrix above.

Resolve every `critical` and `high` finding, or record written rationale for accepting it.

- [ ] **Step 2: Rebase and open the pull request**

The library branch is not on the default branch yet. Ask the developer which base to target:
- If `feat/custom-archipelago-library` has merged, rebase onto the updated default branch first (`git fetch origin; git rebase origin/main`), then re-run Task 9 Steps 2 and 4.
- If not, open the PR against `feat/custom-archipelago-library` and say so in the description.

```powershell
git push -u Fork feat/item-collection-text
gh pr create --fill --base <the base the developer chose>
```

Put the QA Review section into the PR body: findings count, resolved count, accepted risks. Note in the description that the old per-player `ItemReceiptLog` is still written but no longer drawn, and that removing it is a separate change that needs the "I UNDERSTAND — this is a breaking change." confirmation.

- [ ] **Step 3: Update the ticket**

Add a comment on Plane GAUNTLETDA-3 with the PR link and a short summary of the change.

---

## Self-review against the spec

| Spec requirement | Task |
|-|-|
| FR-001 format | 4 (layout), 5 (builders) |
| FR-002, FR-003 own and other items | 5, 8 |
| FR-004 received item sender | 2, 3, 5, 7 |
| FR-005 no message for non-local pairs | Nothing records for such items: only the two feeders write (7, 8) |
| FR-006 colors | 4 |
| FR-007 priority rules | 1 (flags), 5 (table vs flags), 7 (table) |
| FR-008 to FR-010 size, scale, 2-line block | 4 |
| FR-011 one panel, one message per item | 4, 6, 7 |
| FR-012 lifetime, fade, cap, order | 4, 6 |
| FR-013 never outside Archipelago | Only the Archipelago feeders write the panel (7, 8); empty-panel draw test (4) |
| FR-014 sender kept across restart, old ledger loads | 2 |
| Names: alias, name, "Player N", "Another player" | 5 |
| Data model changes (ledger sender, assignment flags) | 2, 3 |

Placeholder scan: no `TBD`/`TODO`, and no step that says "write tests for the above". The replay test in Task 7 follows the reconnect pattern of the existing `ArchipelagoLocationCheckTests.cpp` (clear, rebind, re-ingest position 1).

Known limits, stated so they are not a surprise:
- Plan code was written against a read of the library branch, not compiled. Task steps that build will surface small signature mismatches. Fix the new code to match the real signature, not the tests.
- The panel's Useful (dark blue) color is a first choice. Task 9 Step 6 checks it by eye.
- The old `ItemReceiptLog::draw` is no longer called by the game. It stays because its existing tests are the API contract.

Type consistency: `ItemMessagePanel::Message{sender, receiver, item, priority}`, `Entry{message, ticksLeft}`, `Run`, `Line{runs, plain}`, `Layout`, `record`, `tick`, `fade`, `count`, `entry`, `clear`, `draw`, `colorFor`, `layout` are used with these names in Tasks 4 to 8. `PendingItem::senderSlot`, `Receipt::senderSlot`, `LocationAssignment::flags`, `ArchipelagoClient::localSlot`, `playerList`, `PlayerRoster`, `playerLabel`, `pickupMessage`, `receivedMessage` match across tasks.
