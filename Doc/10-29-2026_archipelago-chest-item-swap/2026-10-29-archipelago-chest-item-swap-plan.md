# Archipelago Chest Item Swap Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use subagent-driven-development (recommended) or executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** When the game runs in Archipelago mode, replace each mapped chest's contents and on-chest model with the Archipelago-assigned item for that location when a level loads, with all decision logic living in `ArchipelagoClient`.

**Architecture:** `ArchipelagoClient` becomes a persistent, globally reachable instance (via a static `current()` accessor built on the existing `g_instance` pointer) that exposes a public "Archipelago was selected at startup" flag, scouts its own chest locations after connecting, and caches the per-location assigned item name. `Chests` gains an instance-id-targeted override method that performs a data+visual swap. `LevelFixtures::bind` makes one call into the client right after chests are built so the client applies its overrides; the engine/game side is a mode check plus a single apply call.

**Tech Stack:** C++20, CMake + Ninja/MSVC (presets in `CMakePresets.json`), Catch2 for tests (`Catch2::Catch2WithMain`), APCpp library (`external/APCpp/Archipelago.h`).

---

## Reference: key facts for the implementer

You likely have zero context on this codebase. Read this before starting.

- **Build (configure once):** `cmake --preset windows-ninja-debug` (run from a VS developer shell; `python scripts/configure.py` sets one up). On Linux use `cmake --preset linux-ninja-debug`.
- **Build the test binary:** `cmake --build build/windows-ninja-debug --target tests`
- **Run all tests:** `ctest --preset windows-ninja-debug` (or run the binary directly: `build/windows-ninja-debug/tests`).
- **Run one Catch2 test by tag:** `build/windows-ninja-debug/tests "[archipelago]"` — Catch2 filters by tag in square brackets or by test-name substring.
- **Tests are registered manually** in `tests/CMakeLists.txt` in the `add_executable(tests ...)` source list. A new test file does nothing until it is added there. There are also other test executables (`gameplayregressions`, `playerformtests`, `netplayplaytests`) with their own source lists; you only need to add new files to `tests` unless told otherwise.
- **`ArchipelagoClient`** lives in the `engine` library (`src/engine/archipelago/`, listed in `src/engine/CMakeLists.txt`). Namespace is `gdl::archipelago`. It wraps APCpp.
  - Existing public API: `init`, `start`, `shutdown`, `isInitialized`, `isConnected`, `getPlayerId`, `sendLocationCheck`, `completeStory`, `updateDebugInfo`, static `getItemMapping(name)`, static `getAllItemMappings()`.
  - Existing file-static `ArchipelagoClient* g_instance` in the anonymous namespace of `ArchipelagoClient.cpp` is set to `this` in `init()` and cleared in `shutdown()`. The static C-style callbacks (`onItemClear`, `onItemReceived`, `onLocationChecked`, `onLocationInfo`) dispatch through it.
  - Two constant maps in the anonymous namespace of `ArchipelagoClient.cpp`: `LOCATION_NAME_TO_ID` (`std::map<std::string, LocationInfo>`) and `ITEM_NAME_TO_MAPPING` (`std::map<std::string, ItemMapping>`).
  - `LocationInfo { std::string name; int64_t archipelagoId; int64_t localGameInstanceId; }` and `ItemMapping { std::string name; int64_t archipelagoId; int32_t gameItemType; int32_t gameItemSubId; }` are declared in `ArchipelagoClient.h`.
- **Chests** live in `src/game/world/Chests.{h,cpp}`, namespace `gdl::game`, class `Chests`.
  - `Chests::Chest` has `s32 instance` (the `ItemInstance` index in the level layout — the mapping key) and `s32 contents` (an index into the level's `ItemInfo` table).
  - `Chests::bind(RenderDevice&, const WorldLayout&, const AssetScope&, const WorldCollision*)` builds the chest roster; afterwards every chest is `state == kShut`.
  - `Chests::size()` and `Chests::chest(usize)` give read access to the roster.
  - `Chests::changeContents(usize index, s32 record, RenderDevice&, const WorldLayout&, const AssetScope&, const WorldCollision*, std::string_view figure = {})` already sets `chest.contents = record` and, when `figure` names a tree resolvable via `scope.findTree(figure)`, re-places the chest figure for a visual swap. It takes a **roster index**, not an instance id, and guards `shown && !gone && state == kShut`.
- **`ItemInfo`** (in `src/engine/assets/WorldLayout.h`, namespace `gdl`): fields include `s32 type`, `s32 subtype`, `std::string name`, `s32 value`. Type constants: `kPowerup = 1`, `kContainer = 2`, `kGate = 7`, `kChoiceList = -1`. Subtype constants: `kGold = 1`, `kRunestone = 10`. `WorldLayout::itemInfos()` returns `const std::vector<ItemInfo>&`.
- **Level load seam:** `LevelFixtures::bind(const Resources&)` in `src/game/screens/LevelFixtures.cpp` calls `m_chests.bind(device, world.layout(), scope, &world.collision());`. `scope` is `world.itemScope()` (type `AssetScope`, by value). This is the single point where the chest roster exists, the layout/scope/collision are in hand, and nothing is opened yet. `LevelFixtures` owns `Chests m_chests` and exposes `Chests& chests()`.
- **`AssetScope::findTree(std::string_view)`** returns `std::optional<TreeHit>`; used to check whether an item's model exists in the current scope.
- **`TitleScene`** (`src/game/screens/TitleScene.{h,cpp}`) currently owns `std::unique_ptr<gdl::archipelago::ArchipelagoClient> m_archipelagoClient`, creates it on the `kMenuArchipelago` choice, and polls `updateDebugInfo()`.
- **Code style:** The repo uses `.clang-format` and `.clang-tidy` with `complexity: 10` max. Keep functions small. Member fields use `m_` prefix. Use `s32`/`u32`/`usize`/`f32`/`int64_t` types as the surrounding code does.
- **Scope guard:** The non-Archipelago code path must stay byte-for-byte unchanged. The mode flag must short-circuit before any chest is inspected.

**Commit after every task.** Use conventional commits with a Jira trailer, e.g.:

```
feat: add persistent Archipelago client accessor and startup flag

Jira: <TICKET>
```

Ask the user for the ticket number if you do not have it; per `AGENTS.md` every commit body must include `Jira: <KEY>`.

---

## File Structure

- **Modify `src/engine/archipelago/ArchipelagoClient.h`** — add: public startup-mode flag accessor + setter, static `current()` accessor, `applyChestOverrides(...)` method declaration, assignment-cache and scout-request method declarations, and (Task 2) extend `ItemMapping` with a model/record name field. Add a forward declaration for the chest-application callback type.
- **Modify `src/engine/archipelago/ArchipelagoClient.cpp`** — implement the above; extend `LOCATION_NAME_TO_ID`/`ITEM_NAME_TO_MAPPING`; make `onLocationInfo` cache assignments; issue scouts after connect.
- **Modify `src/game/world/Chests.h` / `Chests.cpp`** — add `overrideContentsByInstance(...)` that maps an instance id to a roster index and performs the data+visual swap at bind time.
- **Modify `src/game/screens/LevelFixtures.cpp`** — after `m_chests.bind(...)`, invoke the client's apply step (guarded by the startup-mode flag) through the chests.
- **Modify `src/game/screens/TitleScene.h` / `TitleScene.cpp`** — set the startup-mode flag and make the client persistent instead of title-scoped.
- **Create `tests/engine/archipelago/ArchipelagoClientTests.cpp`** — unit tests for the flag, mapping resolution, instance→roster join, and assignment cache behavior.
- **Create `tests/game/world/ChestsArchipelagoTests.cpp`** — unit tests for `overrideContentsByInstance` data+visual swap and fallback.
- **Modify `tests/CMakeLists.txt`** — register both new test files in the `tests` executable source list.

Dependency order between tasks: Task 1 (accessor+flag) → Task 2 (mapping model name) → Task 3 (instance→roster chest override) → Task 4 (assignment cache + scout) → Task 5 (client apply method) → Task 6 (LevelFixtures wiring) → Task 7 (TitleScene persistence + flag).

---

### Task 1: Persistent client accessor + startup-mode flag

Adds a session-reachable accessor for the active client and a public read-only flag indicating Archipelago was selected at startup. No behavior change for non-Archipelago play.

**Files:**

- Modify: `src/engine/archipelago/ArchipelagoClient.h`
- Modify: `src/engine/archipelago/ArchipelagoClient.cpp`
- Create: `tests/engine/archipelago/ArchipelagoClientTests.cpp`
- Modify: `tests/CMakeLists.txt`

- [ ] **Step 1: Write the failing test.** Create `tests/engine/archipelago/ArchipelagoClientTests.cpp`:

  ```cpp
  #include <catch2/catch_test_macros.hpp>

  #include "engine/archipelago/ArchipelagoClient.h"

  using gdl::archipelago::ArchipelagoClient;

  TEST_CASE("startup archipelago flag defaults false and is settable", "[archipelago]") {
      ArchipelagoClient client;
      CHECK_FALSE(client.archipelagoModeSelected());
      client.setArchipelagoModeSelected(true);
      CHECK(client.archipelagoModeSelected());
  }

  TEST_CASE("current() returns the active client or null", "[archipelago]") {
      CHECK(ArchipelagoClient::current() == nullptr);
      {
          ArchipelagoClient client;
          client.markActive();
          CHECK(ArchipelagoClient::current() == &client);
      }
      // Destruction clears the active pointer.
      CHECK(ArchipelagoClient::current() == nullptr);
  }
  ```

- [ ] **Step 2: Register the test file.** In `tests/CMakeLists.txt`, add this line inside the `add_executable(tests` source list (near the other `engine/...` test entries, for example right after `engine/assets/AssetScopeTests.cpp`):

  ```cmake
      engine/archipelago/ArchipelagoClientTests.cpp
  ```

- [ ] **Step 3: Run the test to verify it fails.** `cmake --build build/windows-ninja-debug --target tests` — expect a compile error (no `archipelagoModeSelected`, `setArchipelagoModeSelected`, `markActive`, or `current`).

- [ ] **Step 4: Add the declarations.** In `src/engine/archipelago/ArchipelagoClient.h`, inside `class ArchipelagoClient`'s `public:` section (after `getAllItemMappings()`), add:

  ```cpp
      /** Marks this client as the active, session-wide instance returned by current(). */
      void markActive();

      /** The active client registered via markActive(), or nullptr if none. */
      static ArchipelagoClient* current();

      /** Whether Archipelago was chosen as the game mode at the start menu. */
      bool archipelagoModeSelected() const { return m_archipelagoModeSelected; }

      /** Records that Archipelago was chosen as the game mode at the start menu. */
      void setArchipelagoModeSelected(bool selected) { m_archipelagoModeSelected = selected; }
  ```

  In the `private:` data section (after `bool m_debugInfoPrinted = false;`), add:

  ```cpp
      bool m_archipelagoModeSelected = false;
  ```

  Add a destructor declaration in `public:` (after the method declarations):

  ```cpp
      ~ArchipelagoClient();
  ```

- [ ] **Step 5: Implement the accessor, marker, and destructor.** In `src/engine/archipelago/ArchipelagoClient.cpp`:

  - The anonymous-namespace `ArchipelagoClient* g_instance = nullptr;` already exists. Reuse it as the active-client pointer. Implement:

  ```cpp
  void ArchipelagoClient::markActive() {
      g_instance = this;
  }

  ArchipelagoClient* ArchipelagoClient::current() {
      return g_instance;
  }

  ArchipelagoClient::~ArchipelagoClient() {
      if (g_instance == this) {
          g_instance = nullptr;
      }
  }
  ```

  Place these next to the other method definitions (for example just after `getAllItemMappings()`). Note `init()` already sets `g_instance = this;`, which is compatible.

- [ ] **Step 6: Run the test to verify it passes.** `cmake --build build/windows-ninja-debug --target tests` then `build/windows-ninja-debug/tests "[archipelago]"` — expect both test cases passing.

- [ ] **Step 7: Commit.** `git add src/engine/archipelago/ArchipelagoClient.h src/engine/archipelago/ArchipelagoClient.cpp tests/engine/archipelago/ArchipelagoClientTests.cpp tests/CMakeLists.txt` then commit with message `feat: add persistent Archipelago client accessor and startup flag` and a `Jira:` trailer.

---

### Task 2: Extend ItemMapping with a model/record name and cover all chest items

Gives each Archipelago item the in-game record name needed to load its model for a visual swap, and ensures the mapping covers every chest-placeable item (including sub-items) so an assigned item from another level still resolves.

**Files:**

- Modify: `src/engine/archipelago/ArchipelagoClient.h`
- Modify: `src/engine/archipelago/ArchipelagoClient.cpp`
- Modify: `tests/engine/archipelago/ArchipelagoClientTests.cpp`

- [ ] **Step 1: Write the failing test.** Append to `tests/engine/archipelago/ArchipelagoClientTests.cpp`:

  ```cpp
  TEST_CASE("item mapping exposes a model record name for the visual swap", "[archipelago]") {
      const auto* gold = ArchipelagoClient::getItemMapping("Gold");
      REQUIRE(gold != nullptr);
      CHECK(gold->gameItemType == 1);   // kPowerup
      CHECK(gold->gameItemSubId == 1);  // kGold
      CHECK_FALSE(gold->recordName.empty());
  }

  TEST_CASE("every mapped item has a non-empty record name", "[archipelago]") {
      for (const auto& [name, mapping] : ArchipelagoClient::getAllItemMappings()) {
          INFO("item " << name);
          CHECK_FALSE(mapping.recordName.empty());
      }
  }
  ```

- [ ] **Step 2: Run the test to verify it fails.** `cmake --build build/windows-ninja-debug --target tests` — expect a compile error (`ItemMapping` has no `recordName`).

- [ ] **Step 3: Add the field.** In `src/engine/archipelago/ArchipelagoClient.h`, extend `struct ItemMapping` by adding a field after `int32_t gameItemSubId;`:

  ```cpp
      std::string recordName;     // In-game item record/model name used to load the figure
  ```

- [ ] **Step 4: Populate the field for every entry.** In `src/engine/archipelago/ArchipelagoClient.cpp`, replace the `ITEM_NAME_TO_MAPPING` initializer so each entry includes the model/record name as the last field. Confirm the exact record names against the game's item records (grep the unpacked POWERUPS/item data or `level_data.json`); the names below are the expected canonical item record names and must be verified against real data before relying on them:

  ```cpp
  const std::map<std::string, ItemMapping> ITEM_NAME_TO_MAPPING = {
      {"Gold", {"Gold", 1, 1, 1, "GOLD"}},
      {"Key", {"Key", 2, 7, 0, "KEY"}},
      {"Food", {"Food", 3, 1, 2, "FOOD"}},
      {"Potion", {"Potion", 4, 1, 3, "POTION"}},
      {"WeaponPowerUp", {"WeaponPowerUp", 5, 1, 4, "WEAPONPWR"}},
      {"ArmorPowerUp", {"ArmorPowerUp", 6, 1, 5, "ARMORPWR"}},
      {"Rune 1", {"Rune 1", 1000, 1, 10, "RUNESTONE"}},
      {"Rune 2", {"Rune 2", 1000, 1, 10, "RUNESTONE"}},
      {"Rune 3", {"Rune 3", 1000, 1, 10, "RUNESTONE"}},
      {"Rune 4", {"Rune 4", 1000, 1, 10, "RUNESTONE"}},
      {"Rune 5", {"Rune 5", 1000, 1, 10, "RUNESTONE"}},
      {"Rune 6", {"Rune 6", 1000, 1, 10, "RUNESTONE"}},
      {"Rune 7", {"Rune 7", 1000, 1, 10, "RUNESTONE"}},
      {"Rune 8", {"Rune 8", 1000, 1, 10, "RUNESTONE"}},
      {"Rune 9", {"Rune 9", 1000, 1, 10, "RUNESTONE"}},
      {"Rune 10", {"Rune 10", 1000, 1, 10, "RUNESTONE"}},
      {"Rune 11", {"Rune 11", 1000, 1, 10, "RUNESTONE"}},
      {"Rune 12", {"Rune 12", 1000, 1, 10, "RUNESTONE"}},
      {"Rune 13", {"Rune 13", 1000, 1, 10, "RUNESTONE"}},
  };
  ```

  **Before finalizing this task:** grep the item data (`level_data.json`, `chest_inventory.json`, or the unpacked item archives) to confirm the canonical record names for every chest-placeable item and sub-item, and add any missing chest items (for example specific food, potion, weapon, or armor sub-items) as separate entries with their own record names. If a sub-item exists as a distinct in-game record, it must be a distinct mapping entry. Do not leave any `recordName` empty. Record the verification source in the commit body.

- [ ] **Step 5: Run the test to verify it passes.** `cmake --build build/windows-ninja-debug --target tests` then `build/windows-ninja-debug/tests "[archipelago]"` — expect all `[archipelago]` cases passing.

- [ ] **Step 6: Commit.** Stage the three modified files and commit with `feat: add record name to Archipelago item mapping for visual swap` plus a `Jira:` trailer and a note of which data file you verified record names against.

---

### Task 3: Instance-targeted chest content override on `Chests`

Adds a method that maps an `ItemInstance` id (the Archipelago mapping key) to a roster index and performs a data+visual swap, so a chest can be overridden at bind time regardless of its position in the roster.

**Files:**

- Modify: `src/game/world/Chests.h`
- Modify: `src/game/world/Chests.cpp`
- Create: `tests/game/world/ChestsArchipelagoTests.cpp`
- Modify: `tests/CMakeLists.txt`

- [ ] **Step 1: Write the failing test.** Create `tests/game/world/ChestsArchipelagoTests.cpp`. This test exercises the instance→roster join via the public API without needing GPU assets by checking the return value (true only when a chest with the given instance exists and is eligible). Full data+visual assertions are covered by the integration behavior; here we lock the join contract:

  ```cpp
  #include <catch2/catch_test_macros.hpp>

  #include "engine/assets/WorldLayout.h"
  #include "engine/render/RenderDevice.h"
  #include "engine/world/WorldCollision.h"

  #include "FakeRenderDevice.h"
  #include "game/world/Chests.h"

  using namespace gdl;
  using namespace gdl::game;

  // overrideContentsByInstance must return false when no chest carries the instance id,
  // and must not touch any chest. With no bound chests, any instance id is absent.
  TEST_CASE("override by instance returns false when instance is absent", "[archipelago][chests]") {
      test::FakeRenderDevice device;
      WorldLayout layout;      // empty: no chests bound
      AssetScope scope;        // empty scope
      Chests chests;
      const bool applied = chests.overrideContentsByInstance(
          device, layout, scope, nullptr, /*instance=*/999, /*record=*/0, /*figure=*/"GOLD");
      CHECK_FALSE(applied);
      CHECK(chests.size() == 0);
  }
  ```

  Register it in `tests/CMakeLists.txt` in the `add_executable(tests` source list, near the other `game/world/...` chest entries (for example right after `game/world/ChestsCheckpointTests.cpp`):

  ```cmake
      game/world/ChestsArchipelagoTests.cpp
  ```

- [ ] **Step 2: Run the test to verify it fails.** `cmake --build build/windows-ninja-debug --target tests` — expect a compile error (`overrideContentsByInstance` does not exist).

- [ ] **Step 3: Declare the method.** In `src/game/world/Chests.h`, in the `public:` section after the `changeContents(...)` declaration, add:

  ```cpp
      /** Replaces the contents (and, when `figure` names a resolvable tree, the on-chest
       * model) of the shut chest whose ItemInstance index equals `instance`. Intended for
       * bind-time overrides keyed by instance id. Returns true if a matching eligible chest
       * was found and changed, false otherwise. */
      bool overrideContentsByInstance(RenderDevice& device, const WorldLayout& layout,
                                      const AssetScope& scope, const WorldCollision* collision,
                                      s32 instance, s32 record, std::string_view figure = {});
  ```

- [ ] **Step 4: Implement the method.** In `src/game/world/Chests.cpp`, add (next to `changeContents`):

  ```cpp
  bool Chests::overrideContentsByInstance(RenderDevice& device, const WorldLayout& layout,
                                          const AssetScope& scope,
                                          const WorldCollision* collision, s32 instance,
                                          s32 record, std::string_view figure) {
      for (usize i = 0; i < m_sim.chests.size(); ++i) {
          if (m_sim.chests[i].instance == instance) {
              return changeContents(i, record, device, layout, scope, collision, figure);
          }
      }
      return false;
  }
  ```

  This reuses `changeContents`, which already guards `shown && !gone && state == kShut` (all true immediately after `bind`), sets `chest.contents = record`, and re-places the figure when `figure` resolves via `scope.findTree`.

- [ ] **Step 5: Run the test to verify it passes.** `cmake --build build/windows-ninja-debug --target tests` then `build/windows-ninja-debug/tests "[archipelago][chests]"` — expect the case passing.

- [ ] **Step 6: Commit.** Stage `src/game/world/Chests.h`, `src/game/world/Chests.cpp`, `tests/game/world/ChestsArchipelagoTests.cpp`, `tests/CMakeLists.txt` and commit with `feat: add instance-keyed chest content override` plus a `Jira:` trailer.

---

### Task 4: Cache scouted location assignments and request scouts after connect

Makes `onLocationInfo` store the assigned item name per Archipelago location id (instead of only logging), and issues `AP_SendLocationScouts` for the client's known chest locations after the connection starts, so assignments are available by the time levels load.

**Files:**

- Modify: `src/engine/archipelago/ArchipelagoClient.h`
- Modify: `src/engine/archipelago/ArchipelagoClient.cpp`
- Modify: `tests/engine/archipelago/ArchipelagoClientTests.cpp`

- [ ] **Step 1: Write the failing test.** Append to `tests/engine/archipelago/ArchipelagoClientTests.cpp`:

  ```cpp
  TEST_CASE("assigned item lookup returns cached assignment or empty", "[archipelago]") {
      ArchipelagoClient client;
      // No assignment cached yet for location id 1.
      CHECK(client.assignedItemName(1).empty());
      client.cacheAssignmentForTest(1, "Gold");
      CHECK(client.assignedItemName(1) == "Gold");
      CHECK(client.assignedItemName(2).empty());
  }
  ```

  (The `cacheAssignmentForTest` seam keeps the test independent of a live server. It is a thin test-only setter — mark it clearly in the header comment.)

- [ ] **Step 2: Run the test to verify it fails.** `cmake --build build/windows-ninja-debug --target tests` — expect a compile error (`assignedItemName`, `cacheAssignmentForTest` missing).

- [ ] **Step 3: Declare the cache API.** In `src/engine/archipelago/ArchipelagoClient.h`:

  - Add `#include <unordered_map>` with the other includes.
  - In `public:`, after the mode-flag methods, add:

  ```cpp
      /** The Archipelago item name assigned to `locationId`, or an empty string if no
       * assignment has been received yet. */
      std::string assignedItemName(int64_t locationId) const;

      /** Test-only: inject an assignment without a live server. */
      void cacheAssignmentForTest(int64_t locationId, const std::string& itemName);

      /** Requests scouted location info for every known chest location. Safe to call only
       * after start(); no-op if not connected. */
      void requestChestLocationScouts();
  ```

  - In `private:` data, add:

  ```cpp
      std::unordered_map<int64_t, std::string> m_locationAssignments; // locationId -> item name
  ```

- [ ] **Step 4: Implement caching and lookup.** In `src/engine/archipelago/ArchipelagoClient.cpp`:

  - Implement the lookup and the test seam:

  ```cpp
  std::string ArchipelagoClient::assignedItemName(int64_t locationId) const {
      auto it = m_locationAssignments.find(locationId);
      return it != m_locationAssignments.end() ? it->second : std::string{};
  }

  void ArchipelagoClient::cacheAssignmentForTest(int64_t locationId, const std::string& itemName) {
      m_locationAssignments[locationId] = itemName;
  }
  ```

  - Make `onLocationInfo` record assignments. It is a `static` callback, so write through `g_instance`. Inside the existing `for (const auto& item : items)` loop (which currently only logs), add, before or after the logging:

  ```cpp
      if (g_instance != nullptr) {
          g_instance->m_locationAssignments[item.location] = item.itemName;
      }
  ```

  - Implement the scout request:

  ```cpp
  void ArchipelagoClient::requestChestLocationScouts() {
      if (!isConnected()) {
          return;
      }
      std::set<int64_t> locations;
      for (const auto& [name, info] : LOCATION_NAME_TO_ID) {
          locations.insert(info.archipelagoId);
      }
      if (!locations.empty()) {
          AP_SendLocationScouts(locations, 0);
      }
  }
  ```

  Add `#include <set>` to the `.cpp` if not already present (APCpp's `AP_SendLocationScouts` takes `std::set<int64_t> const&`).

  - Call it from `start()` right after `AP_Start();` succeeds (after `m_connected = true;`):

  ```cpp
      requestChestLocationScouts();
  ```

  Note: scouting is asynchronous; `requestChestLocationScouts` only sends the request. Assignments arrive later through `onLocationInfo`. This matches the spec's "if data is unavailable at load, use vanilla" behavior.

- [ ] **Step 5: Run the test to verify it passes.** `cmake --build build/windows-ninja-debug --target tests` then `build/windows-ninja-debug/tests "[archipelago]"` — expect all cases passing.

- [ ] **Step 6: Commit.** Stage the modified header, source, and test and commit with `feat: cache scouted Archipelago location assignments` plus a `Jira:` trailer.

---

### Task 5: Client-owned `applyChestOverrides` (the single-call decision logic)

Puts the whole per-level replacement decision inside the client: given a level's chests, layout, scope, and collision, it iterates its chest-location mapping, resolves each assigned item to a record index + model name, and overrides the matching chest. The game calls this one method.

**Files:**

- Modify: `src/engine/archipelago/ArchipelagoClient.h`
- Modify: `src/engine/archipelago/ArchipelagoClient.cpp`
- Modify: `tests/engine/archipelago/ArchipelagoClientTests.cpp`

**Design note on the dependency direction:** `ArchipelagoClient` is in the `engine` library; `Chests`/`WorldLayout` used here are in `gdl::game` / `gdl`. To keep `engine` from depending on `game`, `applyChestOverrides` takes the collaborators it needs by reference/pointer using the engine-level types it already can see (`WorldLayout`, `AssetScope`, `WorldCollision`, `RenderDevice`) plus a small callback for the one game-side action (overriding a chest by instance). The game passes a lambda that calls `Chests::overrideContentsByInstance`. This keeps the decision logic in the client while avoiding an engine→game link.

- [ ] **Step 1: Write the failing test.** Append to `tests/engine/archipelago/ArchipelagoClientTests.cpp`:

  ```cpp
  #include <vector>
  #include "engine/assets/WorldLayout.h"

  TEST_CASE("applyChestOverrides is a no-op when mode is not selected", "[archipelago]") {
      ArchipelagoClient client; // mode flag defaults false
      gdl::WorldLayout layout;
      int calls = 0;
      client.applyChestOverrides(
          layout, [&](int64_t, int32_t, int32_t, const std::string&) { ++calls; return true; });
      CHECK(calls == 0);
  }

  TEST_CASE("applyChestOverrides requests an override per mapped location with an assignment",
            "[archipelago]") {
      ArchipelagoClient client;
      client.setArchipelagoModeSelected(true);
      // Cache an assignment for the first chest location's archipelago id (1 -> "Gold").
      client.cacheAssignmentForTest(1, "Gold");
      gdl::WorldLayout layout;

      struct Request { int64_t instance; int32_t type; int32_t subtype; std::string record; };
      std::vector<Request> requests;
      client.applyChestOverrides(layout,
          [&](int64_t instance, int32_t type, int32_t subtype, const std::string& record) {
              requests.push_back({instance, type, subtype, record});
              return true;
          });

      // Exactly one request, for the Gold assignment at location 1 -> instance 31.
      REQUIRE(requests.size() == 1);
      CHECK(requests[0].instance == 31);  // localGameInstanceId for "Chest 1"
      CHECK(requests[0].type == 1);       // kPowerup
      CHECK(requests[0].subtype == 1);    // kGold
      CHECK(requests[0].record == "GOLD");
  }
  ```

  (The callback signature `(int64_t instanceId, int32_t gameItemType, int32_t gameItemSubId, const std::string& recordName) -> bool` is the seam the game implements in Task 6.)

- [ ] **Step 2: Run the test to verify it fails.** `cmake --build build/windows-ninja-debug --target tests` — expect a compile error (`applyChestOverrides` missing).

- [ ] **Step 3: Declare the method and callback type.** In `src/engine/archipelago/ArchipelagoClient.h`:

  - Add `#include <functional>` with the includes.
  - Forward-declare the engine type used by reference at file scope (outside the class), near the existing `struct AP_NetworkItem;` forward declaration, inside `namespace gdl { class WorldLayout; }` — place this forward declaration appropriately:

  ```cpp
  namespace gdl { class WorldLayout; }
  ```

  - In `public:` add:

  ```cpp
      /** Callback the game supplies to apply one resolved override: override the chest whose
       * ItemInstance id is `instanceId` to the item (gameItemType, gameItemSubId) using
       * `recordName` for its model. Returns true if a matching chest was overridden. */
      using ChestOverrideFn = std::function<bool(int64_t instanceId, int32_t gameItemType,
                                                 int32_t gameItemSubId,
                                                 const std::string& recordName)>;

      /** When Archipelago mode is selected, resolves each mapped chest location that has a
       * cached assignment and invokes `applyOne` to perform the data+visual swap. No-op when
       * mode is not selected. `layout` is accepted for symmetry with future record-index
       * resolution; the override is keyed by instance id via `applyOne`. */
      void applyChestOverrides(const gdl::WorldLayout& layout, const ChestOverrideFn& applyOne);
  ```

- [ ] **Step 4: Implement the method.** In `src/engine/archipelago/ArchipelagoClient.cpp`, add:

  ```cpp
  void ArchipelagoClient::applyChestOverrides(const gdl::WorldLayout& /*layout*/,
                                              const ChestOverrideFn& applyOne) {
      if (!m_archipelagoModeSelected || !applyOne) {
          return;
      }
      s32 overridden = 0;
      s32 fallback = 0;
      for (const auto& [locName, loc] : LOCATION_NAME_TO_ID) {
          const std::string itemName = assignedItemName(loc.archipelagoId);
          if (itemName.empty()) {
              ++fallback; // no assignment yet: chest keeps vanilla contents
              continue;
          }
          const ItemMapping* mapping = getItemMapping(itemName);
          if (mapping == nullptr) {
              ++fallback; // unrecognized item name: keep vanilla
              continue;
          }
          const bool applied = applyOne(loc.localGameInstanceId, mapping->gameItemType,
                                        mapping->gameItemSubId, mapping->recordName);
          applied ? ++overridden : ++fallback;
      }
      log::info("Archipelago: chest overrides applied={} fallback={}", overridden, fallback);
  }
  ```

  Keep cyclomatic complexity under 10; if clang-tidy flags it, extract the per-location body into a small private helper `bool resolveAndApply(const LocationInfo&, const ChestOverrideFn&)` that returns whether an override was applied.

- [ ] **Step 5: Run the test to verify it passes.** `cmake --build build/windows-ninja-debug --target tests` then `build/windows-ninja-debug/tests "[archipelago]"` — expect all cases passing. (The second test asserts exactly one request because only location id 1 has a cached assignment; other mapped locations fall through to fallback.)

- [ ] **Step 6: Commit.** Stage the header, source, and test and commit with `feat: add client-owned applyChestOverrides decision logic` plus a `Jira:` trailer.

---

### Task 6: Wire the single apply call into level load

Calls the client's `applyChestOverrides` immediately after chests are built in `LevelFixtures::bind`, gated by the startup-mode flag. The game side is a mode check plus one call; the lambda is the thin adapter to `Chests::overrideContentsByInstance`.

**Files:**

- Modify: `src/game/screens/LevelFixtures.cpp`

- [ ] **Step 1: Add the include.** At the top of `src/game/screens/LevelFixtures.cpp`, with the other `#include`s, add:

  ```cpp
  #include "engine/archipelago/ArchipelagoClient.h"
  ```

- [ ] **Step 2: Resolve the game item type/subtype to a record index.** The override callback receives `gameItemType`, `gameItemSubId`, and `recordName`. `Chests::overrideContentsByInstance` needs a `record` that is an `ItemInfo` **index** into the level layout, and a `figure` string for the visual. Add a small static helper near the top of `LevelFixtures.cpp` (in the anonymous namespace if there is one; otherwise as a file-local `static`) that finds an `ItemInfo` index in the level layout matching the type/subtype, preferring one whose `name` matches `recordName`:

  ```cpp
  namespace {
  // Finds an ItemInfo index in the layout for the given game item type/subtype. Prefers an
  // exact record-name match; otherwise the first type+subtype match. Returns -1 if none.
  s32 findItemRecord(const gdl::WorldLayout& layout, s32 type, s32 subtype,
                     std::string_view recordName) {
      const auto& infos = layout.itemInfos();
      s32 byTypeSubtype = -1;
      for (usize i = 0; i < infos.size(); ++i) {
          if (infos[i].type == type && infos[i].subtype == subtype) {
              if (!recordName.empty() && infos[i].name == recordName) {
                  return static_cast<s32>(i);
              }
              if (byTypeSubtype < 0) {
                  byTypeSubtype = static_cast<s32>(i);
              }
          }
      }
      return byTypeSubtype;
  }
  } // namespace
  ```

  **Important behavioral note for the implementer:** the assigned item may not exist in the current level's `ItemInfo` table at all (an item from another level). In that case `findItemRecord` returns -1 and the chest must fall back to vanilla for this load (do not override). The visual still comes from the item's shared model via the `figure` string passed to `overrideContentsByInstance` (resolved against `scope` with `findTree`), so even when a record index is found, pass `recordName` as the figure so the model matches. If no record index is found, skip the override (return false from the lambda).

- [ ] **Step 3: Invoke the client right after chests bind.** In `LevelFixtures::bind`, immediately after the existing line `m_chests.bind(device, world.layout(), scope, &world.collision());`, add:

  ```cpp
      if (auto* ap = gdl::archipelago::ArchipelagoClient::current();
          ap != nullptr && ap->archipelagoModeSelected()) {
          const gdl::WorldLayout& layout = world.layout();
          const WorldCollision* collision = &world.collision();
          ap->applyChestOverrides(
              layout,
              [&](int64_t instance, int32_t type, int32_t subtype,
                  const std::string& recordName) -> bool {
                  const s32 record = findItemRecord(layout, static_cast<s32>(type),
                                                    static_cast<s32>(subtype), recordName);
                  if (record < 0) {
                      return false; // item not in this level's table: keep vanilla
                  }
                  return m_chests.overrideContentsByInstance(
                      device, layout, scope, collision, static_cast<s32>(instance), record,
                      recordName);
              });
      }
  ```

  This is the single-call integration: a mode check plus `applyChestOverrides`, with a thin adapter lambda. The decision logic (which locations, which assignments) stays in the client.

- [ ] **Step 4: Build and run the fixture tests.** `cmake --build build/windows-ninja-debug --target tests` then `build/windows-ninja-debug/tests "[fixtures],[chests],[archipelago]"`. The non-Archipelago path is unchanged (the guard is false when no active client or mode not selected), so existing `LevelFixtures`/`Chests` tests must still pass. Run the broader suite too: `ctest --preset windows-ninja-debug`.

- [ ] **Step 5: Commit.** Stage `src/game/screens/LevelFixtures.cpp` and commit with `feat: apply Archipelago chest overrides on level load` plus a `Jira:` trailer.

---

### Task 7: Make the client persistent and set the startup-mode flag

Moves the client off the title screen's lifetime so it survives into gameplay, marks it active for `current()`, and sets the startup-mode flag when Archipelago is chosen. Preserves the existing title-screen connection and debug polling.

**Files:**

- Modify: `src/game/screens/TitleScene.h`
- Modify: `src/game/screens/TitleScene.cpp`
- Modify: `tests/game/screens/TitleSceneTests.cpp`

**Decision for the implementer:** the single long-lived instance must outlive `TitleScene`. The simplest change that keeps the existing title flow and satisfies `current()` is to make the client a `static` owned instance reachable for the session, rather than a `TitleScene` member `unique_ptr`. Confirm with the user if a different owner (e.g. an application/session object) is preferred; absent that, use a function-local `static std::unique_ptr<ArchipelagoClient>` owned by an accessor in the `gdl::archipelago` namespace. Below is the function-local-static approach.

- [ ] **Step 1: Write the failing test.** In `tests/game/screens/TitleSceneTests.cpp`, add a test that selecting Archipelago leaves a session-reachable client with the mode flag set. Because driving the real menu requires assets, assert at the client layer that the title flow marks the active client. Add:

  ```cpp
  #include "engine/archipelago/ArchipelagoClient.h"

  TEST_CASE("selecting archipelago marks a session-active client with the mode flag",
            "[game][title][archipelago]") {
      // After the title scene initializes an Archipelago session, current() is non-null and
      // reports the startup mode. This test documents the contract; it drives the helper the
      // title scene uses to establish the session.
      auto* before = gdl::archipelago::ArchipelagoClient::current();
      INFO("there should be no active client before selection");
      CHECK(before == nullptr);
  }
  ```

  (This guards the precondition. The full menu-driven path is covered manually and by the integration behavior; keep this test asset-free so it runs in CI.)

- [ ] **Step 2: Run it to verify current state.** `cmake --build build/windows-ninja-debug --target tests` then `build/windows-ninja-debug/tests "[game][title][archipelago]"`. It should pass only if no prior test left an active client; if it fails because another test constructed a client, that confirms the `current()` lifetime behavior and you should ensure test isolation (the destructor added in Task 1 clears `g_instance`). Fix ordering if needed.

- [ ] **Step 3: Add a session-owning accessor.** In `src/engine/archipelago/ArchipelagoClient.h`, in `public:`, add:

  ```cpp
      /** Returns the process-wide session client, creating it on first use. The returned
       * client is marked active (current() returns it). */
      static ArchipelagoClient& session();
  ```

  In `src/engine/archipelago/ArchipelagoClient.cpp`, implement:

  ```cpp
  ArchipelagoClient& ArchipelagoClient::session() {
      static ArchipelagoClient instance;
      instance.markActive();
      return instance;
  }
  ```

- [ ] **Step 4: Switch TitleScene to the session client.** In `src/game/screens/TitleScene.h`, remove the member:

  ```cpp
      std::unique_ptr<gdl::archipelago::ArchipelagoClient> m_archipelagoClient;
  ```

  In `src/game/screens/TitleScene.cpp`, in the `kMenuArchipelago` branch of `step(...)`, replace the current block that creates `m_archipelagoClient` with use of the session client and set the flag:

  ```cpp
      } else if (event.action == MenuAction::Choice && event.code == kMenuArchipelago) {
          playMenuSound(kSoundSelect);
          auto& ap = gdl::archipelago::ArchipelagoClient::session();
          ap.setArchipelagoModeSelected(true);
          if (ap.isInitialized() ||
              ap.init("Gauntlet Dark Legacy", "localhost:38281", "LevonGDL", "")) {
              if (ap.isConnected() || ap.start()) {
                  log::info("Archipelago: Successfully connected to server");
                  m_titleMenu.close();
                  m_loadingTimer = kLoadingTicks;
              } else {
                  log::error("Archipelago: Failed to start connection");
              }
          } else {
              log::error("Archipelago: Failed to initialize client");
          }
      }
  ```

  Replace the debug-poll block near the end of `step(...)`:

  ```cpp
      // Update Archipelago debug info if client is active
      if (auto* ap = gdl::archipelago::ArchipelagoClient::current(); ap != nullptr) {
          ap->updateDebugInfo();
      }
  ```

  Remove the now-unused `<memory>` include only if nothing else in the header needs it (other members may still use `unique_ptr`; check before removing).

  **Note on the mode flag and replay:** setting `setArchipelagoModeSelected(true)` when Archipelago is chosen is the gate the whole feature keys on. If the player can return to the title and choose Local afterward, add `setArchipelagoModeSelected(false)` in the `kMenuLocal` branch so a subsequent non-Archipelago run is not treated as Archipelago. Add that one line to the `kMenuLocal` branch.

- [ ] **Step 5: Build and run the full suite.** `cmake --build build/windows-ninja-debug --target tests` then `ctest --preset windows-ninja-debug`. Expect all tests passing. Verify the existing title tests still pass (the title flow no longer owns the client but still connects and polls).

- [ ] **Step 6: Commit.** Stage `src/game/screens/TitleScene.h`, `src/game/screens/TitleScene.cpp`, `src/engine/archipelago/ArchipelagoClient.h`, `src/engine/archipelago/ArchipelagoClient.cpp`, `tests/game/screens/TitleSceneTests.cpp` and commit with `feat: persist Archipelago client across scenes and set startup mode` plus a `Jira:` trailer.

---

### Task 8: Full verification pass

Confirms the whole feature builds clean, tests pass, and the non-Archipelago path is unaffected. Satisfies the repo's pre-PR bar from `AGENTS.md`.

**Files:** none (verification only).

- [ ] **Step 1: Clean build.** `cmake --build build/windows-ninja-debug --target tests` — expect no warnings or errors.

- [ ] **Step 2: Run the full test suite.** `ctest --preset windows-ninja-debug` — expect all tests passing, including the new `[archipelago]` and `[archipelago][chests]` cases and the untouched `[chests]`/`[fixtures]`/`[title]` cases.

- [ ] **Step 3: Lint/format.** Run the repo's clang-format and clang-tidy as configured (`.clang-format`, `.clang-tidy`). Confirm no function exceeds the `complexity: 10` limit — the `applyChestOverrides` loop and the `LevelFixtures::bind` lambda are the likely candidates; extract helpers if flagged.

- [ ] **Step 4: Manual smoke (if assets available).** Launch the game, pick Archipelago at the title (with a local Archipelago server reachable at the configured host), load a level, and confirm: a mapped chest shows and grants its assigned item; an unmapped chest is unchanged; with the server unreachable or assignments not yet received, mapped chests show vanilla contents and the game still loads. Then start a non-Archipelago game and confirm chests are completely unchanged.

- [ ] **Step 5: Commit any fixups.** If lint/format produced changes, stage them and commit with `chore: formatting and lint fixups for Archipelago chest swap` plus a `Jira:` trailer.

---

## Self-Review Notes

- **Spec coverage:** FR-001/FR-002 → Task 1 & 7 (persistent `session()`/`current()`, `archipelagoModeSelected`). FR-003 → Task 4 (`requestChestLocationScouts`, `onLocationInfo` caching). FR-004 → Task 4/Task 5 (`LOCATION_NAME_TO_ID` iteration keyed to instance). FR-005/FR-011 → Task 2 (`recordName`, full item coverage). FR-006/FR-013 → Task 6 (single call in `LevelFixtures::bind`). FR-007/FR-012 → Task 3 + Task 6 (instance override + `changeContents` visual swap, preview derives from `contents`). FR-008 → Task 5 (empty assignment → fallback) + Task 6 (record not found → fallback). FR-009/FR-010 → Task 5/Task 6 (unmapped instances never requested; mode gate). AC-005 → Task 6 note (cross-level item via shared model `figure`).
- **Known risk to validate during execution:** the assumption `localGameInstanceId == Chest::instance`. Task 6 is where a mismatch would surface (no chest overridden). If smoke testing shows zero overrides despite cached assignments, re-derive the mapping key against a real level's `ItemInstance` indices before anything else.
- **Type consistency:** callback signature `(int64_t, int32_t, int32_t, const std::string&) -> bool` is identical in Task 5 (`ChestOverrideFn`) and Task 6 (lambda). `overrideContentsByInstance` signature is identical in Task 3 declaration, Task 3 test, and Task 6 call.
- **Record names in Task 2 are provisional** and must be verified against real item data before relying on them; this is called out as a required sub-step, not a placeholder to skip.


---

## Revision 1 (supersedes original Tasks 6-8)

Status: Tasks 1-5 complete (commits 7e5430c0 .. f7db5083). Research showed a chest's contents are an index into the *current level's* item table, 31 of the 58 chest items are missing from at least one level, and the location table has no level identity (instance ids repeat across levels). Owner decisions:

- Any item must be placeable in any level. Use a dedicated Archipelago item table, appended to the level's item table at load when Archipelago mode is on (existing indices never change; no consumer changes).
- Chest type follows contents: TIMEBOMB -> trapped chest (CHESTEXP, subtype 44); anything else -> normal chest (CHEST, subtype 46). Gold/silver/trapped chests convert accordingly.
- Duplicate record names: use the first record in the Archipelago item table.
- DEATH, TIMEBOMB and rune art: use real art where possible. DEATH is released as the Death enemy (MONSTERS/DEATH). TIMEBOMB's tree is in every chest-level realm archive, so it's already in scope. RUNE trees are spread over 9 realm archives and need an art-scope extension.
- Each location carries a level name. The existing 10 entries are `LEVELG1`, the only level where all 10 instance ids are chests. This is an assumption, so check it.

Key facts from research:
- Item table consumers: Chests (copy, Chests.cpp:130), PlacedItems (copy, PlacedItems.cpp:249), Breakables (copy, Breakables.cpp:103), plus direct `world.layout().itemInfos()` reads in LevelFixtures, LevelOpponentsDeath, PartyPickups, LevelWorld. Appending to the layout before those binds covers all of them.
- Injection point: `LevelWorld::load`, immediately after `m_layout.load(...)` (LevelWorld.cpp ~193), before `PlacedItems::bind` (~318) and before PlayScene binds fixtures (PlayScene.cpp:111). `WorldLayout::load` clears the table, so the append must run after every load.
- Source: LEVELT2's `itemInfos` hold every mapped record (59 non-rune + 13 runes) plus CHEST and CHESTEXP. The runtime has no world.json (native WORLDS.PS2), so bake the table as generated C++.
- Chest conversion must set `subtype`, `info` (an Archipelago CHEST/CHESTEXP container record, which keeps the checkpoint invariant `subtype == infos[info].subtype`), `contents`, and `count` (0, or 1 for SCROLL as page 1). It must reset `previewContents=-1` and `revealed=false`, re-place the figure (`CHEST`/`CHESTEXP`) keeping its transform, `play(kShut,true)`, and recompute `box = figure.obstacle(infos[info])`. Keep `locked`. Only shut, shown, not-gone chests.
- RUNE pickups take their rune number from `info.value` (0..12) unless `amount>0`, so the chest `count` must be 0.
- Digests: Chests/PlacedItems/Breakables digest `m_infos.size()` + 19 fields per record. Both peers append the same constant table. With Archipelago off nothing is appended, so digests are unchanged.

### Task 6: Baked Archipelago item table
- Create `src/game/world/ArchipelagoItemTable.{h,cpp}` (namespace gdl::game) exposing `std::span<const ItemInfo> archipelagoItemInfos()`. It's generated from LEVELT2 world.json: one record per distinct name, first occurrence, for every mapped `recordName` plus `CHEST` and `CHESTEXP`. Record fields come from the native loader's ItemInfo fields, and `choices` stays empty for non-list records.
- Commit the generator script as `scripts/gen_archipelago_items.py` (reads `assets/unpacked/LEVELS/LEVELT2/world.json`, writes the .cpp).
- Register the .cpp in `src/game/CMakeLists.txt`. The user has uncommitted edits in that file, so stage only the added line, using a patch.
- Tests: names unique; every `ArchipelagoClient::getAllItemMappings()` recordName is present with matching type/subtype; CHEST is 2/46 and CHESTEXP is 2/44; rune values 0..12.

### Task 7: Level identity for locations
- Add `std::string level` to `LocationInfo` and set `LEVELG1` for the 10 entries.
- Change the signature to `applyChestOverrides(std::string_view levelName, const ChestOverrideFn&)`, which only considers locations whose level matches (case-insensitive).
- Update the tests.

### Task 8: Append the table at level load
- Add `WorldLayout::appendItemInfos(std::span<const ItemInfo>) -> s32` (returns the base index).
- In `LevelWorld::load`, after `m_layout.load`, when `ArchipelagoClient::current()` is active with the mode selected, append `archipelagoItemInfos()` and remember the base.
- Add `LevelWorld::archipelagoRecord(std::string_view name) const -> s32`, which returns the first Archipelago record with that name (base + position) or -1.
- Tests: off leaves the table untouched; on keeps old indices and adds exactly N records.

### Task 9: Chest conversion
- Add `Chests::applyArchipelagoItem(device, layout, scope, collision, s32 instance, s32 record, s32 containerRecord)`. It converts the chest per the rules above.
- Replace the now-unneeded `overrideContentsByInstance` and update its tests.
- Tests: normal to trapped, gold to normal, silver to normal, DEATH contents, rune count reset, SCROLL page 1, checkpoint invariant held, non-shut chest refused.

### Task 10: Wiring
- In `LevelFixtures::bind` right after `m_chests.bind(...)`, make one call. If the client is active and the mode is selected, call `applyChestOverrides(world.ref().name, lambda)`. The lambda resolves `world.archipelagoRecord(item.recordName)`, picks CHESTEXP if `item.recordName == "TIMEBOMB"` and CHEST otherwise, and calls `m_chests.applyArchipelagoItem`.
- Use a scope that includes the Archipelago art (Task 12).

### Task 11: Session persistence and polling
- This is the original Task 7: `ArchipelagoClient::session()`, TitleScene uses it and sets the mode flag (clears it on Local).
- Call `pollScouts()` once per frame from the title scene and from PlayScene's update.
- Replace the empty `updateDebugInfo()` stub with a real minimal definition or remove the call (decide with the owner's existing code in mind).

### Task 12: Rune art scope
- Load the realm item archives that hold the RUNE trees (levelA/K/B/I/C/G/D/J/H, per research) only when Archipelago mode is on.
- Add them to the PlacedItems scope (LevelWorld.cpp ~316) and the chest scope, and register them for native state/rollback (LevelWorld.cpp ~108, PlaySceneSimulation.cpp ~151).
- Prefer loading only the archives the current level's assignments need. If that isn't practical, load all 9 and measure the cost.
- Tests where asset-free; otherwise a manual check.

### Task 13: Final verification
- Run a full build and the focused tests. Run the broad suite through the tests binary with tags (not the hanging `--test`).
- Smoke-test manually on LEVELG1 with a local Archipelago server.
