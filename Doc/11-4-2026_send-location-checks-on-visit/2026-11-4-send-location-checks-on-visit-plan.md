# Send Archipelago Location Checks on Visit — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use subagent-driven-development (recommended) or executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** In Archipelago mode, send a location check to the server the moment any randomized location is visited (chest open, bomb trigger, floor pickup taken, floor Death woken, level beaten, crystal type complete, boss shard earned), exactly once per session, honoring per-type slot toggles.

**Architecture:** `ArchipelagoClient` (engine) gains one guarded entry point, `checkLocation(int64_t id)`, that gates on mode/connection/validity and a persisted, session-scoped already-checked set, then calls the existing `sendLocationCheck`. The set is owned by the client, keyed to the connection's seed/slot, and persisted to a small JSON file next to the saves so it survives reload. A `shardLocationId(order)` helper (alongside `crystalLocationId`) resolves the mirror-shard block. The two existing `notify...` methods switch from detect-only to `checkLocation`. Game code calls a thin static resolver (`checkLevelLocation(levelName, instanceId)`) at each in-game seam on the committed simulation pass only: the chest-opened dispatch, the floor-pickup grant, the boss shard grant, and (the one enemy-subsystem change) the frozen floor-Death wake, which needs the layout instance id threaded from placement to the wake event.

**Tech Stack:** C++20, CMake + Ninja (preset `windows-ninja-debug`), Catch2 (`tests` target), nlohmann::json, APCpp (`external/APCpp/Archipelago.h`).

**Spec:** `Doc/11-4-2026_send-location-checks-on-visit/Spec.md` (FR / AC ids below refer to it). Intent: `intent.md` in the same folder.

---

## Reference: facts you need before starting

You likely have little context on this codebase. Read this section and the two referenced docs first.

### Build / test / format — READ `Doc/verification-reference.md` FIRST

All build, test, lint and format commands, and the mistakes that cost round trips, are in **`Doc/verification-reference.md`**. Follow it exactly. The essentials, so this plan is self-contained:

- **Build the tests target:** `python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests` — never run bare `cmake`/`ninja` (not on PATH; see §1). Capture and filter output and always end with `"exit=$LASTEXITCODE"` (see §3):
  ```powershell
  $o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
  $o | Select-String -Pattern "error|FAILED|LNK" | Select-Object -First 30
  $o | Select-Object -Last 2
  "exit=$LASTEXITCODE"
  ```
  Success = `[N/N] Linking CXX executable bin\tests.exe` and `exit=0`.
- **Run tests by tag:** `build\windows-ninja-debug\bin\tests.exe "[archipelago]"` (the binary is `bin\tests.exe`, NOT `build/.../tests`; see §2). Capture first, then read the code (see §7):
  ```powershell
  $o = & build\windows-ninja-debug\bin\tests.exe "[archipelago]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed" | Select-Object -Last 6
  ```
  Trust `All tests passed (...)` plus `exit=0`. Never trust the `execute_pwsh` wrapper's own "Exit Code" line (§10, §13).
- **Expected TDD red:** a compile error `C2039` ("is not a member", `exit=2`) OR a link error `LNK2019`/`LNK1120` naming your not-yet-defined function (`exit=-1`). Both are the intended red, not a tooling failure (§10, §13).
- **Timeouts:** pass an explicit `timeout` for builds/test runs; the shell caps at 30 min (§4). A full `ctest` run is too slow — use narrow tags (§5, §6). Run each tag in its own command (§11).
- **Format only changed lines**, with the VS clang-format, and **never clang-format a `CMakeLists.txt`** (§14). Loop from the Formatting section of the reference; for a new untracked file use `& $cf -i <file>`.
- **Known pre-existing failure:** `PlaySceneLocalRewindTests.cpp:109` section `level := "G2"` SIGSEGVs on a clean checkout. One failure in exactly that case is not yours (§ "Known pre-existing test failure"). Isolate any suspected regression with `git stash push -- src tests`, rebuild, rerun, `git stash pop` (§15 shows the procedure).
- **New test files do nothing until registered** in the `add_executable(tests ...)` source list in `tests/CMakeLists.txt`. Edit that by hand; do not clang-format it (§14).

### Breaking existing tests is a contract change (critical — see verification-reference §15)

`AGENTS.md`: changing, deleting, skipping or weakening an existing test is a breaking API change. Do **not** touch an existing test without the developer replying exactly **"I UNDERSTAND — this is a breaking change."** This feature is purely additive (new `checkLocation` path, new seams guarded by mode/connection that are off in existing tests), so existing tests should stay green. **If any existing test goes red after your change, stop and report it; do not edit it.** Verification-reference §15 is the cautionary tale of a default-off gate silently breaking 22 contract tests — confirm the whole relevant tag is green before committing.

### Git / commits

- Working branch is `feat/archipelago` (verification-reference, Git notes). **No Jira ticket for this work** — the developer confirmed there is no PR for this; **only commits**. Use the commit trailer `Jira: none (confirmed by developer)`.
- Commit only when a task's steps say to, using **conventional commits** (`feat:`, `test:`, `refactor:`). Stage files by name; never `git add .` (verification-reference, Git notes). A `pre-push` hook runs lint; `GDL_SKIP_LINT=1` only if the developer asks.

### Where things live (verified from the current code)

- **Client:** `src/engine/archipelago/ArchipelagoClient.{h,cpp}`, namespace `gdl::archipelago`. `g_instance` (an `std::atomic<ArchipelagoClient*>`) is the active client; `current()` returns it; `session()` is the process-wide client. Tests build a local `ArchipelagoClient client; client.markActive();` and use `...ForTest` seams (`cacheAssignmentForTest`, `ingestValidLocationsForTest`, `ingestSlotOptionForTest`, `setConnectStateForTest`, `setOwnSlotForTest`, `resetSessionForTest`, `setDetectionObserverForTest`).
- **Send path (exists):** `void ArchipelagoClient::sendLocationCheck(int64_t locationId)` (`ArchipelagoClient.cpp` ~line 467) — warns if `!isConnected()`, else `AP_SendItem(locationId)` in a try/catch. Leave it as the low-level send; the new `checkLocation` wraps it.
- **Detection (exists, detect-only today):**
  - `std::optional<int64_t> ArchipelagoClient::detectLocation(int64_t locationId) const` — returns the id when it is a known, valid location (logs), else `nullopt`; calls `g_detectionObserver` if set. Does **not** send.
  - `notifyLevelBeaten(int32_t realmId, int32_t levelIndex)` → `detectLocation(findLevelRow(realmId, levelIndex)->beatLocationId)`. Called from `src/game/players/Party.cpp` `recordLevelBeaten` (guarded by `recorded > 0`).
  - `notifyCrystalTypeComplete(int32_t gate)` → `detectLocation(crystalLocationId(gate))`. Called from `src/game/screens/PartyPickups.cpp` `noteCrystalGate` (guarded by `enough && !alreadyEnough`).
- **Lookups:** `findLocation(levelName, instanceId)` (case-insensitive level match, `localGameInstanceId == instanceId`), `findLocationById(id)`, `isValidLocation(id)` (seed validity, thread-safe), and toggle queries `chestRandomization()`, `barrelRandomization()`, `legendRandomization()`, `gargoyleKeyRandomization()` (atomics). `progression().shards` reports the shard-randomization toggle.
- **Progression ids:** `src/engine/archipelago/ProgressionItems.{h,cpp}`. `crystalLocationId(gate)` = `kCrystalLocationBase(25501) + gate - kFirstCrystalGate(2)` for gates 2..8 else 0. `shardItemId(order)` exists but returns the ITEM id (1084-based), not a location id. Mirror-shard LOCATION rows are the contiguous block **25508..25517** (tower order 1..10), type 8 (`kLocationTypeMirrorShard`), each `localGameInstanceId == -1` (resolve by id/order, not instance).
- **Chests:** `src/game/world/Chests.{h,cpp}`. `ChestEvent{Kind {Unlocked,Refused,Opened,Collected}; usize chest; usize visitor; s32 contents; s32 gold; bool explodes; Vec3 position}`. `chest` is the index into the chest vector; `Chests::chest(index).instance` is the **layout ItemInstance index** (what `findLocation` wants). `Kind::Opened` fires when the lid finishes; `event.explodes == true` for a trapped chest.
- **Chest dispatch:** `src/game/screens/LevelFixtures.cpp` `dispatchChestEvent(...)` handles `Kind::Opened` (calls `detonateChest` when `event.explodes`). The **committed pass** is where `events != nullptr`; the speculative rewind pass has `events == nullptr` and calls `publishChest` instead (see the `for (const ChestEvent& event : m_chests.update(...))` loop ~line 781). Never send on the `events == nullptr` branch.
- **Floor pickups:** `src/game/screens/PartyPickups.cpp` `PartyPickups::take(const Pickup& pickup, std::span<PlayerRuntime> players, const Services& services)` grants runestone/legend/gargoyle-key (and barrel contents become a normal pickup). `pickup.item` indexes `world.placedItems()`; `world.placedItems().item(pickup.item).instance` is the layout ItemInstance index. `pickup.subtype` is the `ItemKind`. `services.world.ref().directoryName()` is the "LEVELxx" level code.
- **Barrel contents:** a randomized barrel's item is a normal floor pickup once the barrel breaks, so it flows through `take` like a runestone; its location resolves from the same `placedItems().item(pickup.item).instance`.
- **Floor Death placement:** `src/game/screens/OpponentPlacements.cpp` `OpponentPlacements::load(...)` iterates `layout.itemInstances()`; for a `kPlacedEnemy` whose kind is `kDeathKind` it builds a `CritterStatues::Placement` (stashes `statue.instance = instance` — the `ItemInstance` **struct by value**, NOT its index) and calls `statues.add(...)`. The loop variable does not capture the index.
- **Floor Death wake:** `src/game/enemies/CritterStatues.{h,cpp}`. `CritterStatues::touch(position, radius, height)` sets `statue->woken = true` when a visitor is within sight (`wakesAt`). `wake(index)` also sets it. A woken statue rises in `update(...)` and is handed to the live Death spawn via `takeRisen()` in `src/game/screens/LevelOpponents.cpp`. The `CritterStatues::Statue`/`Placement` is the last structure holding the full `ItemInstance`; it has no layout index today.
- **Boss shard grant:** `src/game/screens/BossSequence.cpp` (`fallen`): `const s32 order = LevelRef::orderOf(r.world.ref().realmId);`, `const bool shardsFromItems = archipelago::ArchipelagoClient::progression().shards;`, then per standing player `actor.save().progress().relics.addShard(order);` guarded by `runtime.life == Standing && !shardsFromItems`. `order` is tower order 1..10. `r.world.ref()` gives the level/realm.
- **Save JSON:** `src/game/players/CharacterSave.cpp`. `toJson()`/`fromJson(text)` with nlohmann::json; `kSaveFormatVersion = 1`. `SaveSlots::open(directory, count)` creates the save directory. **Do not** put the checked-set inside `CharacterSave` (it is per-character; the checked-set is run/session-global). It gets its own session store (Task 2).
- **APCpp:** `external/APCpp/Archipelago.h`. `void AP_SendItem(int64_t location)` and `AP_SendItem(std::set<int64_t> const&)`. `void AP_SetLocationCheckedCallback(std::function<void(int64_t)>)` — the server's confirmation of a checked location (currently wired to `onLocationChecked`, a no-op log). We do not need the callback for correctness (we record on send), but Task 2 notes it.
- **Code style:** `.clang-format`/`.clang-tidy`. Members `m_`; types `s32/u16/u32/usize/f32/int64_t`; small functions; complexity ≤ 10.

### Thread model (important)

`checkLocation` runs on the **game thread** (all seams are game-thread). The already-checked set is game-thread-only state; do not share it with the APCpp network thread. `isValidLocation`/toggles are already thread-safe. Keep `checkLocation` lock-free w.r.t. the network thread by only touching game-thread members.

---

## File Structure

**Create**

- `src/engine/archipelago/CheckedLocations.h` / `.cpp`: the session-scoped already-checked set and its JSON load/save (`gdl::archipelago::CheckedLocations`).
- `src/game/world/ArchipelagoLocationChecks.h` / `.cpp`: thin game-side helpers `checkLevelLocation(levelName, instanceId)` and `checkChest(level, chestInstance)` that resolve + call `ArchipelagoClient::checkLocation`, so seams stay one-liners. (Namespace `gdl::game`.)
- `tests/engine/archipelago/CheckedLocationsTests.cpp`: the set, persistence, session keying.
- `tests/engine/archipelago/ArchipelagoLocationCheckTests.cpp`: `checkLocation` gating/dedupe, `shardLocationId`, `notify...` now send.
- `tests/game/world/ArchipelagoFloorDeathChecksTests.cpp`: floor-Death instance-id propagation + wake-send.

**Modify**

- `src/engine/archipelago/ProgressionItems.{h,cpp}`: add `shardLocationId(order)`.
- `src/engine/archipelago/ArchipelagoClient.{h,cpp}`: add `checkLocation`, the checked-set member + accessors, session load/save hooks; switch `notifyLevelBeaten`/`notifyCrystalTypeComplete` to send; add `...ForTest` seams.
- `src/engine/CMakeLists.txt`, `src/game/CMakeLists.txt`, `tests/CMakeLists.txt`: register new files (edit by hand; never clang-format CMake).
- `src/game/screens/LevelFixtures.cpp`: send on the committed chest `Kind::Opened` (covers chest + bomb).
- `src/game/screens/PartyPickups.cpp`: send on the floor-pickup grant in `take` (barrel/runestone/legend/gargoyle key).
- `src/game/screens/OpponentPlacements.{h,cpp}`, `src/game/enemies/CritterStatues.h`, `src/game/screens/LevelOpponents.cpp`: thread the layout instance index to the statue and send on first wake of a randomized floor Death.

**Task order:** 1 shardLocationId, 2 CheckedLocations store, 3 client `checkLocation` + session wiring, 4 notify→send (level beaten + crystal type), 4b boss-defeat mirror-shard send, 5 chest/bomb seam, 6 floor-pickup seam, 7 floor-Death propagation + wake-send, 8 docs & final verification. (Task 4b is defined at the end of the plan, after the Self-Review, and slots in between Task 4 and Task 5.)

---

### Task 1: `shardLocationId(order)` helper

**Files:**
- Modify: `src/engine/archipelago/ProgressionItems.h`, `src/engine/archipelago/ProgressionItems.cpp`
- Test: `tests/engine/archipelago/ArchipelagoLocationCheckTests.cpp` (create; also used by Task 3/4)

Resolves tower order 1..10 to the contiguous mirror-shard location block 25508..25517.

- [ ] **Step 1: Write the failing test.** Create `tests/engine/archipelago/ArchipelagoLocationCheckTests.cpp` with just the shard-id case for now:
  ```cpp
  #include <catch2/catch_test_macros.hpp>

  #include "engine/archipelago/ProgressionItems.h"

  using namespace gdl::archipelago;

  TEST_CASE("shardLocationId maps tower order to the mirror-shard block", "[archipelago][shard]") {
      REQUIRE(shardLocationId(1) == 25508);   // Town
      REQUIRE(shardLocationId(10) == 25517);  // Underworld
      REQUIRE(shardLocationId(5) == 25512);   // Forest
      REQUIRE(shardLocationId(0) == 0);       // out of range
      REQUIRE(shardLocationId(11) == 0);      // out of range
  }
  ```
- [ ] **Step 2: Register the test file.** In `tests/CMakeLists.txt`, add `tests/engine/archipelago/ArchipelagoLocationCheckTests.cpp` to the `add_executable(tests ...)` source list (hand-edit; do not clang-format the file).
- [ ] **Step 3: Build and confirm the expected red.** Run the build command from the reference. Expect a `C2039`/`LNK2019` red naming `shardLocationId` with `exit=2` or `exit=-1`. That is the intended TDD red (verification-reference §10/§13).
- [ ] **Step 4: Add the constant and declaration.** In `ProgressionItems.h`, near `kCrystalLocationBase`, add:
  ```cpp
  /** The mirror-shard locations: tower order 1 to 10, contiguous after the crystal block. */
  inline constexpr int64_t kShardLocationBase = 25508;
  inline constexpr int32_t kShardLocationCount = 10;
  ```
  and, next to `crystalLocationId`:
  ```cpp
  /** The mirror-shard location for a tower order (1 to 10), or 0. */
  int64_t shardLocationId(int32_t order);
  ```
- [ ] **Step 5: Define it.** In `ProgressionItems.cpp`, next to `crystalLocationId`:
  ```cpp
  int64_t shardLocationId(int32_t order) {
      return order >= 1 && order <= kShardLocationCount ? kShardLocationBase + order - 1 : 0;
  }
  ```
- [ ] **Step 6: Build and run.** Build the tests target (expect `exit=0`, `Linking ... bin\tests.exe`). Run `tests.exe "[shard]"` and confirm `All tests passed` + `exit=0`.
- [ ] **Step 7: Format changed lines** (reference Formatting loop) for `ProgressionItems.h`/`.cpp`; format the new test whole with `& $cf -i`.
- [ ] **Step 8: Commit.** `git add src/engine/archipelago/ProgressionItems.h src/engine/archipelago/ProgressionItems.cpp tests/engine/archipelago/ArchipelagoLocationCheckTests.cpp tests/CMakeLists.txt` then `git commit` with:
  ```
  feat: add shardLocationId for mirror-shard location block

  Jira: none (confirmed by developer)
  ```

---

### Task 2: `CheckedLocations` — the session-scoped already-checked set

**Files:**
- Create: `src/engine/archipelago/CheckedLocations.h`, `src/engine/archipelago/CheckedLocations.cpp`
- Modify: `src/engine/CMakeLists.txt`
- Test: `tests/engine/archipelago/CheckedLocationsTests.cpp` (create)

A game-thread-only set of already-sent location ids, tagged with the session identity (seed + slot) it belongs to, with JSON (de)serialization. Backs FR-012/FR-013. The set is run/session-global (not per-character), so it lives here, not in `CharacterSave`.

- [ ] **Step 1: Write the failing test.** Create `tests/engine/archipelago/CheckedLocationsTests.cpp`:
  ```cpp
  #include <catch2/catch_test_macros.hpp>

  #include "engine/archipelago/CheckedLocations.h"

  using namespace gdl::archipelago;

  TEST_CASE("CheckedLocations records and dedupes ids for a session", "[archipelago][checked]") {
      CheckedLocations checked;
      checked.bindSession("seed-abc", 3);
      REQUIRE_FALSE(checked.has(42));
      REQUIRE(checked.add(42));          // first time: newly added
      REQUIRE(checked.has(42));
      REQUIRE_FALSE(checked.add(42));    // already present: not newly added
  }

  TEST_CASE("CheckedLocations round-trips through JSON for the same session",
            "[archipelago][checked]") {
      CheckedLocations a;
      a.bindSession("seed-abc", 3);
      a.add(1);
      a.add(25508);
      const std::string text = a.toJson();

      CheckedLocations b;
      b.bindSession("seed-abc", 3);
      REQUIRE(b.loadJson(text));
      REQUIRE(b.has(1));
      REQUIRE(b.has(25508));
  }

  TEST_CASE("CheckedLocations ignores a payload from a different session",
            "[archipelago][checked]") {
      CheckedLocations a;
      a.bindSession("seed-abc", 3);
      a.add(1);
      const std::string text = a.toJson();

      CheckedLocations other;
      other.bindSession("seed-xyz", 3);   // different seed
      REQUIRE_FALSE(other.loadJson(text)); // rejected: not this session
      REQUIRE_FALSE(other.has(1));
  }
  ```
- [ ] **Step 2: Register the test file** in `tests/CMakeLists.txt` (hand-edit).
- [ ] **Step 3: Build and confirm the red** (`CheckedLocations.h` not found / unresolved). Expected TDD red per the reference.
- [ ] **Step 4: Create the header.** `src/engine/archipelago/CheckedLocations.h`:
  ```cpp
  #pragma once

  #include <cstdint>
  #include <string>
  #include <unordered_set>

  namespace gdl::archipelago {

  /**
   * The Archipelago locations already reported as checked this session. Game-thread only.
   * Tagged with the session identity (seed + slot) it belongs to so a payload from another
   * seed/slot is never applied. Persisted next to the saves (see ArchipelagoClient).
   */
  class CheckedLocations {
  public:
      /** Binds the set to a session; clears the ids when the session identity changes. */
      void bindSession(std::string seed, int slot);

      /** True once id has been recorded for the bound session. */
      bool has(int64_t id) const;

      /** Records id. Returns true only if it was newly added (false if already present). */
      bool add(int64_t id);

      /** Drops all recorded ids but keeps the bound session identity. */
      void clear();

      /** Serializes the session identity and ids to JSON text. */
      std::string toJson() const;

      /**
       * Replaces the ids from JSON text, but only when the payload's session identity matches
       * the currently bound one. Returns true when applied, false when rejected or unparseable.
       */
      bool loadJson(const std::string& text);

  private:
      std::string m_seed;
      int m_slot = -1;
      std::unordered_set<int64_t> m_ids;
  };

  } // namespace gdl::archipelago
  ```
- [ ] **Step 5: Create the source.** `src/engine/archipelago/CheckedLocations.cpp`:
  ```cpp
  #include "engine/archipelago/CheckedLocations.h"

  #include <nlohmann/json.hpp>

  #include "engine/core/Log.h"

  namespace gdl::archipelago {

  using Json = nlohmann::json;

  void CheckedLocations::bindSession(std::string seed, int slot) {
      if (seed != m_seed || slot != m_slot) {
          m_ids.clear();
      }
      m_seed = std::move(seed);
      m_slot = slot;
  }

  bool CheckedLocations::has(int64_t id) const {
      return m_ids.contains(id);
  }

  bool CheckedLocations::add(int64_t id) {
      return m_ids.insert(id).second;
  }

  void CheckedLocations::clear() {
      m_ids.clear();
  }

  std::string CheckedLocations::toJson() const {
      Json root;
      root["seed"] = m_seed;
      root["slot"] = m_slot;
      root["locations"] = std::vector<int64_t>(m_ids.begin(), m_ids.end());
      return root.dump(2) + "\n";
  }

  bool CheckedLocations::loadJson(const std::string& text) {
      Json root;
      try {
          root = Json::parse(text);
      } catch (const std::exception& e) {
          log::warn("Archipelago: checked-locations payload unparseable: {}", e.what());
          return false;
      }
      if (!root.is_object() || root.value("seed", std::string{}) != m_seed ||
          root.value("slot", -1) != m_slot) {
          return false; // a different session's payload
      }
      m_ids.clear();
      for (const auto& id : root.value("locations", std::vector<int64_t>{})) {
          m_ids.insert(id);
      }
      return true;
  }

  } // namespace gdl::archipelago
  ```
- [ ] **Step 6: Register the sources.** In `src/engine/CMakeLists.txt`, add `archipelago/CheckedLocations.cpp` to the `engine` library's source list (match how `ArchipelagoClient.cpp` is listed).
- [ ] **Step 7: Build and run.** Build tests (`exit=0`). Run `tests.exe "[checked]"`; confirm `All tests passed` + `exit=0`.
- [ ] **Step 8: Format changed lines**; format the two new files and the new test whole. Do not clang-format `CMakeLists.txt`.
- [ ] **Step 9: Commit.** Stage the new files + `src/engine/CMakeLists.txt` + `tests/CMakeLists.txt` by name; `git commit`:
  ```
  feat: add session-scoped CheckedLocations store

  Jira: none (confirmed by developer)
  ```

---

### Task 3: `ArchipelagoClient::checkLocation` + session persistence wiring

**Files:**
- Modify: `src/engine/archipelago/ArchipelagoClient.h`, `src/engine/archipelago/ArchipelagoClient.cpp`
- Test: `tests/engine/archipelago/ArchipelagoLocationCheckTests.cpp` (extend)

One guarded entry point: gate on mode + connection + `isValidLocation`, dedupe via the owned `CheckedLocations`, record on successful send, then `sendLocationCheck`. Add a `...ForTest` seam so tests observe sends without a live server.

- [ ] **Step 1: Write the failing test.** Append to `ArchipelagoLocationCheckTests.cpp`:
  ```cpp
  #include "engine/archipelago/ArchipelagoClient.h"
  #include <vector>

  TEST_CASE("checkLocation sends once for a valid location and dedupes", "[archipelago][check]") {
      ArchipelagoClient::resetSessionForTest();
      ArchipelagoClient client;
      client.markActive();
      client.setArchipelagoModeSelected(true);
      client.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready);
      client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
      client.ingestValidLocationsForTest(R"({"valid_locations":[1,2,25508]})");

      std::vector<int64_t> sent;
      client.setSendObserverForTest([&](int64_t id) { sent.push_back(id); });

      client.checkLocation(1);            // valid: sends
      client.checkLocation(1);            // dedup: no second send
      client.checkLocation(9999);         // not valid: no send

      REQUIRE(sent == std::vector<int64_t>{1});
  }

  TEST_CASE("checkLocation does nothing when mode is off", "[archipelago][check]") {
      ArchipelagoClient::resetSessionForTest();
      ArchipelagoClient client;
      client.markActive();
      client.setArchipelagoModeSelected(false);
      std::vector<int64_t> sent;
      client.setSendObserverForTest([&](int64_t id) { sent.push_back(id); });
      client.checkLocation(1);
      REQUIRE(sent.empty());
  }
  ```
  (If `setConnectStateForTest`/`ingestValidLocationsForTest`/`kTestOwnSlot` do not behave as needed to make `isConnected()`/`isValidLocation()` true in a unit test, mirror the exact setup used by existing cases in `tests/engine/archipelago/ArchipelagoProgressionTests.cpp` — read that file and copy its connection/valid-locations harness rather than inventing one.)
- [ ] **Step 2: Build and confirm the red** (`checkLocation`, `setSendObserverForTest` unresolved).
- [ ] **Step 3: Declare the API and state.** In `ArchipelagoClient.h`:
  - public, near `sendLocationCheck`:
    ```cpp
    /**
     * The single guarded entry point for reporting a visited location. No-op unless Archipelago
     * mode is selected, the client is connected, and locationId is a valid location in the seed.
     * Sends at most once per session (a persisted CheckedLocations set dedupes); records the id
     * only after a successful send. Game thread only.
     */
    void checkLocation(int64_t locationId);
    ```
  - public test seam, near the other `...ForTest`:
    ```cpp
    /** TEST ONLY: observes every id checkLocation actually sends (instead of hitting APCpp). */
    void setSendObserverForTest(std::function<void(int64_t)> observer);
    ```
  - private members, near `m_progression`:
    ```cpp
    CheckedLocations m_checked;                 // game thread only
    std::function<void(int64_t)> m_sendObserver; // TEST ONLY, game thread only
    ```
  - add `#include "engine/archipelago/CheckedLocations.h"` to the header includes.
- [ ] **Step 4: Define `checkLocation`.** In `ArchipelagoClient.cpp`, near `sendLocationCheck`:
  ```cpp
  void ArchipelagoClient::checkLocation(int64_t locationId) {
      if (!m_archipelagoModeSelected || !isConnected() || !isValidLocation(locationId)) {
          return;
      }
      if (!m_checked.add(locationId)) {
          return; // already sent this session
      }
      if (m_sendObserver) {
          m_sendObserver(locationId);
          return;
      }
      sendLocationCheck(locationId);
  }

  void ArchipelagoClient::setSendObserverForTest(std::function<void(int64_t)> observer) {
      m_sendObserver = std::move(observer);
  }
  ```
  Note: `m_checked.add` records before the send so a re-entrant rewind cannot double-send; a true send failure in `sendLocationCheck` is logged there. If the developer wants retry-on-failure, that is a later refinement (Spec §14) — do not add it now (YAGNI).
- [ ] **Step 5: Bind the session + load/save the set.** Where the connection becomes authenticated and seed/slot are known, bind and load; where the game saves, persist. Read how `session()`/`shutdownSession()` and the save flow work, then:
  - In the place that already learns the seed and slot (the same path `ownSlot()` uses once Authenticated; use `AP_GetPlayerID()` for the slot and the connection's seed string), call `m_checked.bindSession(seed, slot)` once per connection, then load the persisted file for that session if present.
  - Persist `m_checked.toJson()` to a file next to the saves (reuse the save directory resolved by `SaveSlots`; name it e.g. `archipelago-checked.json`). Save when the game saves and on `shutdownSession()`.
  - If the seed string is not readily available from APCpp, use the server URL + slot as the session key instead and note it in a comment; the goal is "same multiworld reloads its checks, a different one starts fresh" (Spec §8.1). Keep this isolated in one small private helper (`persistChecked()` / `loadChecked()`).
- [ ] **Step 6: Build and run.** Build tests (`exit=0`). Run `tests.exe "[check]"` then (separately, per reference §11) `tests.exe "[archipelago]"`. Confirm `All tests passed` + `exit=0` for both. If any pre-existing `[archipelago]` case now fails, STOP and report (contract tests — reference §15); the only allowed pre-existing failure is the `PlaySceneLocalRewind` G2 SIGSEGV, which is not in `[archipelago]`.
- [ ] **Step 7: Format changed lines.** Commit.
  ```
  feat: add guarded checkLocation with session-persisted dedupe

  Jira: none (confirmed by developer)
  ```

---

### Task 4: Convert `notifyLevelBeaten` and `notifyCrystalTypeComplete` to send

**Files:**
- Modify: `src/engine/archipelago/ArchipelagoClient.cpp`
- Test: `tests/engine/archipelago/ArchipelagoLocationCheckTests.cpp` (extend)

The two detect-only methods now send through `checkLocation`. Keep their existing detection/logging behavior (and the `g_detectionObserver` seam the current tests use), then call `checkLocation`.

- [ ] **Step 1: Write the failing test.** Append:
  ```cpp
  TEST_CASE("notifyCrystalTypeComplete sends the crystal location", "[archipelago][check]") {
      ArchipelagoClient::resetSessionForTest();
      ArchipelagoClient client;
      client.markActive();
      client.setArchipelagoModeSelected(true);
      client.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready);
      client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
      client.ingestValidLocationsForTest(R"({"valid_locations":[25501]})"); // gate 2
      std::vector<int64_t> sent;
      client.setSendObserverForTest([&](int64_t id) { sent.push_back(id); });

      ArchipelagoClient::notifyCrystalTypeComplete(2); // crystalLocationId(2) == 25501
      REQUIRE(sent == std::vector<int64_t>{25501});
  }
  ```
  (Use the same connection harness as Task 3 / `ArchipelagoProgressionTests.cpp`.)
- [ ] **Step 2: Build and confirm the red** (the notify call detects but does not send yet, so `sent` is empty → assertion fails, `exit=42`).
- [ ] **Step 3: Switch to send.** In `ArchipelagoClient.cpp`, change the two methods to send after detecting. For `notifyLevelBeaten`:
  ```cpp
  std::optional<int64_t> ArchipelagoClient::notifyLevelBeaten(int32_t realmId, int32_t levelIndex) {
      ArchipelagoClient* const client = g_instance.load();
      const LevelUnlockRow* const row = findLevelRow(realmId, levelIndex);
      if (client == nullptr || !client->m_archipelagoModeSelected || row == nullptr) {
          return std::nullopt;
      }
      const auto detected = client->detectLocation(row->beatLocationId);
      if (detected) {
          client->checkLocation(*detected);
      }
      return detected;
  }
  ```
  Do the same for `notifyCrystalTypeComplete` (detect `crystalLocationId(gate)`, then `checkLocation` on the detected id). Note the `const` on the client pointer must be dropped since `checkLocation` is non-const.
- [ ] **Step 4: Build and run.** `tests.exe "[check]"` and `tests.exe "[archipelago]"` (separate commands). Confirm green + `exit=0`. Stop and report if a pre-existing case breaks.
- [ ] **Step 5: Format, commit.**
  ```
  feat: send checks on level-beaten and crystal-type-complete

  Jira: none (confirmed by developer)
  ```

---

### Task 5: Chest and bomb seam (committed pass only)

**Files:**
- Create: `src/game/world/ArchipelagoLocationChecks.h`, `src/game/world/ArchipelagoLocationChecks.cpp`
- Modify: `src/game/screens/LevelFixtures.cpp`, `src/game/CMakeLists.txt`
- Test: cover via `ArchipelagoLocationCheckTests.cpp` for the resolver helper (unit-level), plus manual/log verification for the dispatch wiring.

Add a game-side resolver that maps (level, instance) to a location id and calls `checkLocation`, then call it from the committed chest `Kind::Opened` dispatch. `Kind::Opened` fires for every opened chest, trapped or not, so this single seam covers chests (FR-001) and bombs (FR-002). The blast-chain path (no opener) does not reach `dispatchChestEvent`, so it sends nothing (FR-003) with no extra work.

- [ ] **Step 1: Write the failing test for the resolver.** In `ArchipelagoLocationCheckTests.cpp` add a case that a known chest instance resolves and checks. Use a real level location from `ArchipelagoLocations.inc` (e.g. "Town - Fields - Chest 1", id 1, level `LEVELG1`, its `localGameInstanceId`). Read the row to get the exact instance id, then:
  ```cpp
  TEST_CASE("checkLevelLocation resolves a chest instance to its location id",
            "[archipelago][check]") {
      ArchipelagoClient::resetSessionForTest();
      ArchipelagoClient client;
      client.markActive();
      client.setArchipelagoModeSelected(true);
      client.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready);
      client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
      client.ingestValidLocationsForTest(R"({"valid_locations":[1]})");
      std::vector<int64_t> sent;
      client.setSendObserverForTest([&](int64_t id) { sent.push_back(id); });

      // <INSTANCE> is the localGameInstanceId of "Town - Fields - Chest 1" (id 1) in
      // ArchipelagoLocations.inc; read it from that file.
      gdl::game::checkLevelLocation("LEVELG1", /*instanceId=*/<INSTANCE>);
      REQUIRE(sent == std::vector<int64_t>{1});
  }
  ```
  Replace `<INSTANCE>` with the actual value from the `.inc` row before running.
- [ ] **Step 2: Register the test** (already registered file; just ensure the `[check]` cases build) and confirm the red (`checkLevelLocation` unresolved).
- [ ] **Step 3: Create the resolver.** `src/game/world/ArchipelagoLocationChecks.h`:
  ```cpp
  #pragma once

  #include <cstdint>
  #include <string_view>

  namespace gdl::game {

  /** Resolves (levelName, layout instanceId) to its Archipelago location and reports it checked.
   * No-op when there is no active client, no matching location, or the gating in
   * ArchipelagoClient::checkLocation refuses it. Game thread only. */
  void checkLevelLocation(std::string_view levelName, int64_t instanceId);

  } // namespace gdl::game
  ```
  `src/game/world/ArchipelagoLocationChecks.cpp` — the resolver MUST enforce the per-type
  randomization toggle, because the seed's `valid_locations` set (what `checkLocation` checks
  via `isValidLocation`) does NOT exclude toggle-off types (verified against
  `forEachLevelLocation`/`scoutableLocationIds`: chest/barrel/legend/gargoyle-key each pair
  their toggle AND `isValidLocation`; runestone uses `isValidLocation` only). So resolve the
  `LocationInfo`, branch on `location.type`, and require the matching toggle before calling
  `checkLocation` (which then applies mode/Ready/valid/dedupe):
  ```cpp
  #include "game/world/ArchipelagoLocationChecks.h"

  #include "engine/archipelago/ArchipelagoClient.h"

  namespace gdl::game {

  namespace {
  // Mirrors forEachLevelLocation: a toggle-gated type must have its toggle on; runestones have
  // no toggle (valid-locations membership is their only gate); beat/crystal/shard do not flow
  // through this resolver. Unknown/other types are not sent here.
  bool typeRandomizationOn(const archipelago::ArchipelagoClient& client,
                           const archipelago::LocationInfo& location) {
      using namespace archipelago;
      switch (location.type) {
      case kLocationTypeChest: return client.chestRandomization();
      case kLocationTypeBarrel: return client.barrelRandomization();
      case kLocationTypeLegend: return client.legendRandomization();
      case kLocationTypeGargoyleKey: return client.gargoyleKeyRandomization();
      case kLocationTypeRunestone: return true; // no separate toggle
      default: return false;
      }
  }
  } // namespace

  void checkLevelLocation(std::string_view levelName, int64_t instanceId) {
      auto* const client = archipelago::ArchipelagoClient::current();
      if (client == nullptr) {
          return;
      }
      const auto* const location =
          archipelago::ArchipelagoClient::findLocation(levelName, instanceId);
      if (location != nullptr && typeRandomizationOn(*client, *location)) {
          client->checkLocation(location->archipelagoId);
      }
  }

  } // namespace gdl::game
  ```
  Register `world/ArchipelagoLocationChecks.cpp` in `src/game/CMakeLists.txt` (hand-edit).
- [ ] **Step 4: Build and run the resolver test** (`tests.exe "[check]"`), confirm green.
- [ ] **Step 5: Wire the committed chest dispatch.** In `src/game/screens/LevelFixtures.cpp`, inside `dispatchChestEvent`, in the `case ChestEvent::Kind::Opened:` branch (the committed pass — `dispatchChestEvent` is only called when `events != nullptr`), after the existing explode/remove handling, add:
  ```cpp
  // Report the chest location the moment its lid is up (trapped or not). The blast-chain
  // detonation path never reaches dispatchChestEvent, so it sends nothing.
  checkLevelLocation(m_resources->world.ref().directoryName(),
                     m_chests.chest(event.chest).instance);
  ```
  Add `#include "game/world/ArchipelagoLocationChecks.h"` to `LevelFixtures.cpp`. Confirm this line is NOT reachable from the `events == nullptr` speculative branch (that branch calls `publishChest`, not `dispatchChestEvent`) — do not add any send there (FR-014).
- [ ] **Step 6: Build.** Build tests (`exit=0`). Run `tests.exe "[archipelago]"` and the game-screens fixtures tag if one exists (e.g. `tests.exe "[levelfixtures]"` — list tags with `--list-tests` if unsure). Confirm green; stop and report any pre-existing break.
- [ ] **Step 7: Format changed lines; commit.**
  ```
  feat: send chest and bomb location checks on chest open

  Jira: none (confirmed by developer)
  ```

---

### Task 6: Floor-pickup seam (barrel, runestone, legend, gargoyle key)

**Files:**
- Modify: `src/game/screens/PartyPickups.cpp`
- Test: manual/log verification + the resolver already unit-tested in Task 5.

Send the location check when a randomized floor pickup is granted in `PartyPickups::take`. The per-type toggle and validity gating already live in `checkLocation`/the seed, so the seam just resolves the pickup's instance and calls the resolver. `take` runs on the committed pickup pass.

- [ ] **Step 1: Add the send at the grant site.** In `PartyPickups::take`, after a pickup is confirmed taken (i.e. after the `if (!taking.took()) { ... return std::nullopt; }` guard, where the item is actually granted), add:
  ```cpp
  // Report the floor location once the pickup is actually taken (barrel contents, runestone,
  // legend, gargoyle key). Gating by type toggle and seed validity is inside checkLocation.
  checkLevelLocation(world.ref().directoryName(),
                     static_cast<int64_t>(world.placedItems().item(pickup.item).instance));
  ```
  `world` is the `const LevelWorld&` already bound in `take`; `pickup.item` and `placedItems().item(...).instance` are available (the function already reads `placedItems().item(pickup.item).name`). Add `#include "game/world/ArchipelagoLocationChecks.h"` to `PartyPickups.cpp`.
- [ ] **Step 2: Confirm placement.** Ensure the send is on the real take path (not the currency/gold path `takeCurrency`, which returns earlier, and not the refusal path). Gold and keys are not randomized locations; a non-location instance simply resolves to `nullptr` in `findLocation` and sends nothing, so an over-broad call is still safe — but prefer placing it where `taking.took()` is true.
- [ ] **Step 3: Build and run.** Build tests (`exit=0`). Run `tests.exe "[archipelago]"` and any pickup/partypickups tag. Confirm green; stop and report a pre-existing break.
- [ ] **Step 4: Format changed lines; commit.**
  ```
  feat: send location checks when floor pickups are taken

  Jira: none (confirmed by developer)
  ```

---

### Task 7: Floor-Death instance-id propagation and wake-send

**Files:**
- Modify: `src/game/screens/OpponentPlacements.h`, `src/game/screens/OpponentPlacements.cpp`, `src/game/enemies/CritterStatues.h`, `src/game/screens/LevelOpponents.cpp`
- Test: `tests/game/world/ArchipelagoFloorDeathChecksTests.cpp` (create) for the id-propagation unit; wake-send verified by log/manual.

Thread the layout `ItemInstance` index to the frozen Death statue so, when it is first woken, the location check can be sent. This is the one enemy-subsystem change. **Preserve vanilla Death spawn/wake/combat/death behavior exactly** — the only new effect is one `checkLocation` on first wake (FR-007a/FR-007b, Spec §10). Before writing code, confirm the reusable wake seam (do NOT invent new wake logic — Spec assumption / runestone-spec constraint): the statue's `woken` flip in `CritterStatues::touch`/`wake`.

- [ ] **Step 1: Capture the layout index at placement.** In `OpponentPlacements.cpp` `load`, change the loop to know its index. It currently reads `for (const auto& instance : layout.itemInstances())`. Switch to an indexed loop:
  ```cpp
  const auto& instances = layout.itemInstances();
  for (usize layoutIndex = 0; layoutIndex < instances.size(); ++layoutIndex) {
      const auto& instance = instances[layoutIndex];
      ...
  }
  ```
  and, in the `kDeathKind` branch where `CritterStatues::Placement statue;` is built, set the new field:
  ```cpp
  statue.layoutInstance = static_cast<s32>(layoutIndex);
  ```
- [ ] **Step 2: Carry the index on the statue.** In `CritterStatues.h`, add to `Placement` and `Statue` (whichever holds the data through to `update`/`touch`; add to both if the data is copied) a field:
  ```cpp
  s32 layoutInstance = -1; ///< the Death's source layout ItemInstance index, for Archipelago checks; -1 if none
  ```
  Ensure it is copied wherever `Placement` → `Statue` is constructed. If `Statue` participates in native-state visiting (`visitNativeState`/`fields<N>`), bump the field count and include it so rewind/digest stay consistent (follow the existing pattern in that struct — read it first; do not guess the count).
- [ ] **Step 3: Write the failing test for the wake-send.** Create `tests/game/world/ArchipelagoFloorDeathChecksTests.cpp`. Because wiring a full level is heavy, test the smallest observable unit: that waking a statue carrying a `layoutInstance` resolves and checks its location. If `CritterStatues` exposes a wake seam callable in a unit test (e.g. a hook invoked on `woken` transition), assert through `setSendObserverForTest`. If the statue cannot be exercised in isolation, instead add a tiny testable free function in `ArchipelagoLocationChecks` — `checkLevelLocation(level, instance)` is already that function — and unit-test that waking calls it by verifying the call site with a focused Catch2 case that constructs a `CritterStatues`, adds a statue with a known `layoutInstance`, calls `touch(...)` to wake it, and checks the observer recorded the expected id. Read `CritterStatuesTests` (if present) for the existing harness; mirror it. Example skeleton (adapt to the real `add`/`touch` signatures you read):
  ```cpp
  #include <catch2/catch_test_macros.hpp>
  #include <vector>

  #include "engine/archipelago/ArchipelagoClient.h"
  // + the CritterStatues / level harness headers used by existing statue tests

  using namespace gdl;

  TEST_CASE("waking a randomized floor Death reports its location once",
            "[archipelago][death]") {
      archipelago::ArchipelagoClient::resetSessionForTest();
      archipelago::ArchipelagoClient client;
      client.markActive();
      client.setArchipelagoModeSelected(true);
      client.setConnectStateForTest(archipelago::ArchipelagoClient::ConnectState::Ready);
      client.setOwnSlotForTest(archipelago::ArchipelagoClient::kTestOwnSlot);
      // Use a real runestone/legend/gargoyle location's level + instance from
      // ArchipelagoLocations.inc, and mark it valid.
      client.ingestValidLocationsForTest(R"({"valid_locations":[<LOCID>]})");
      std::vector<int64_t> sent;
      client.setSendObserverForTest([&](int64_t id) { sent.push_back(id); });

      // Build a CritterStatues with one Death statue whose layoutInstance == <INSTANCE>
      // for level "<LEVEL>", wake it, and drive the wake-send seam.
      // ... harness per existing statue tests ...

      REQUIRE(sent == std::vector<int64_t>{<LOCID>});
      // Waking again must not resend:
      // ... wake again ...
      REQUIRE(sent.size() == 1);
  }
  ```
  Register the file in `tests/CMakeLists.txt`. If, after reading the statue code, no reasonable in-test wake seam exists without inventing wake logic, STOP and raise it with the developer (Spec §10 assumption; runestone-spec constraint) rather than building new wake machinery.
- [ ] **Step 4: Confirm the red.**
- [ ] **Step 5: Send on first wake.** At the exact point a statue transitions to `woken == true` for a Death carrying `layoutInstance >= 0` (in `CritterStatues::touch`/`wake`, or where `LevelOpponents` observes the wake and still knows the level name), call the resolver once:
  ```cpp
  // First wake of a randomized floor Death reports its location (once; checkLocation dedupes).
  if (statue->layoutInstance >= 0 && !wasWoken) {
      gdl::game::checkLevelLocation(levelName, statue->layoutInstance);
  }
  ```
  where `wasWoken` is the pre-transition value so the send happens only on the first flip, and `levelName` is the current level directory name. `CritterStatues` may not know the level name; if so, do the send in `LevelOpponents` where `takeRisen()`/wake is observed and `m_resources->world.ref().directoryName()` is in scope — pass `layoutInstance` out through the wake/risen path. Keep the vanilla wake→rise→spawn behavior identical; the send is a pure side effect guarded by `checkLocation`'s dedupe (so even if the wake is observed more than once, only one check is sent).
- [ ] **Step 6: Build and run.** This touches `CritterStatues.h` (an enemy-layer header — check its include fan-out; smaller than `WorldLayout.h`). Build tests (`exit=0`). Run `tests.exe "[death]"`, `tests.exe "[archipelago]"`, and the statue/opponents tag (e.g. `tests.exe "[statues]"` or `[opponents]`; list with `--list-tests`). Confirm green. **Critically**, confirm no existing statue/opponents/rewind test regressed — if the native-state field count changed, run the rewind/digest tests for this area. The only allowed pre-existing failure is the `PlaySceneLocalRewind` G2 SIGSEGV; anything else, STOP and report.
- [ ] **Step 7: Format changed lines (exclude any CMake); commit.**
  ```
  feat: report floor Death locations when the frozen Death is woken

  Jira: none (confirmed by developer)
  ```

---

### Task 8: Documentation and final verification

**Files:**
- Modify: `Doc/verification-reference.md` (only if a command here needed a new fix), `Doc/11-4-2026_send-location-checks-on-visit/Spec.md` (check off acceptance criteria as verified).

- [ ] **Step 1: Full relevant-tag verification.** In separate commands (reference §11), run and confirm `All tests passed` + `exit=0` for: `tests.exe "[archipelago]"`, `tests.exe "[checked]"`, `tests.exe "[check]"`, `tests.exe "[shard]"`, `tests.exe "[death]"`, and the touched game tags (`[levelfixtures]`/`[partypickups]`/`[statues]`/`[opponents]` as they exist). Record the pass counts.
- [ ] **Step 2: Confirm the only pre-existing failure.** If any broad run shows a single failure, verify it is the `PlaySceneLocalRewind` G2 SIGSEGV via the stash procedure in verification-reference. Any other failure must be resolved or reported before finishing.
- [ ] **Step 3: Lint changed files.** Set `$env:CLANG_TIDY` per the reference and run `python scripts/lint.py --changed origin/main --quick --profile fast`. Fix real issues (watch complexity ≤ 10). Do not add `eslint`/tidy disables without justification.
- [ ] **Step 4: Update docs.** If any command in this plan needed a different invocation than the reference states, add the fix to `Doc/verification-reference.md`. Tick the Spec acceptance criteria (AC-01..AC-16) you verified, noting how (unit test id / manual).
- [ ] **Step 5: Commit any doc updates.**
  ```
  docs: record location-check verification notes

  Jira: none (confirmed by developer)
  ```

---

## Self-Review

**1. Spec coverage.**
- FR-001/FR-002 chest + bomb → Task 5 (committed `Kind::Opened`). FR-003 blast-chain-no-send → Task 5 (that path never reaches `dispatchChestEvent`; verified in step 5).
- FR-004 barrel, FR-005 runestone, FR-006 legend, FR-007 gargoyle key → Task 6 (`take` grant seam).
- FR-007a/FR-007b floor Death wake + instance-id propagation → Task 7.
- FR-008 beat level, FR-009 crystal type → Task 4.
- FR-010/FR-017 mirror shard + `shardLocationId` → Task 1 (helper) and the boss seam. **Gap found and fixed:** no task wired the boss-defeat shard send. See "Added task note" below — fold the boss-seam send into Task 4's sibling or add Task 4b. (Resolved: add Task 4b.)
- FR-011 mode/connection gate, FR-012/FR-013 dedupe+persist, FR-016 toggle/validity → Task 3 + Task 2.
- FR-014 speculative-pass safety → Task 5 step 5 (and Task 6/7 use committed seams).
- FR-015 co-op any member → inherent in the shared-simulation seams (chest/pickup/wake fire for whichever player; one check per location via dedupe). Verify by review, no extra code.
- FR-018 no gameplay change → Tasks 5–7 add only side-effect sends.

**2. Placeholder scan.** `<INSTANCE>`/`<LOCID>`/`<LEVEL>` in Tasks 5 and 7 are intentional: the engineer must read the exact value from `ArchipelagoLocations.inc` for the chosen location. They are called out explicitly, not silent TODOs.

**3. Type consistency.** `checkLocation(int64_t)`, `checkLevelLocation(std::string_view, int64_t)`, `CheckedLocations::{bindSession,has,add,clear,toJson,loadJson}`, `shardLocationId(int32_t)→int64_t`, `setSendObserverForTest`, `layoutInstance` (s32) are used consistently across tasks.

### Added task note — Task 4b: Boss-defeat mirror-shard send

Insert between Task 4 and Task 5.

**Files:** Modify `src/game/screens/BossSequence.cpp`. Test: `ArchipelagoLocationCheckTests.cpp` (shard send via observer).

- [ ] **Step 1: Failing test.** Assert that, with shard randomization on and `shardLocationId(order)` valid, defeating the boss sends that id once. If `BossSequence::fallen` is hard to unit-test directly, add a minimal static helper on the client — `notifyShardEarned(int32_t order)` mirroring `notifyCrystalTypeComplete` — and unit-test that it sends `shardLocationId(order)`.
  ```cpp
  TEST_CASE("notifyShardEarned sends the mirror-shard location", "[archipelago][check]") {
      ArchipelagoClient::resetSessionForTest();
      ArchipelagoClient client; client.markActive();
      client.setArchipelagoModeSelected(true);
      client.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready);
      client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
      client.ingestValidLocationsForTest(R"({"valid_locations":[25508]})"); // order 1
      std::vector<int64_t> sent;
      client.setSendObserverForTest([&](int64_t id){ sent.push_back(id); });
      ArchipelagoClient::notifyShardEarned(1);
      REQUIRE(sent == std::vector<int64_t>{25508});
  }
  ```
- [ ] **Step 2:** Add `static std::optional<int64_t> notifyShardEarned(int32_t order);` to the client, defined like `notifyCrystalTypeComplete` but using `shardLocationId(order)` and gated additionally by `client->progression().shards` (shard randomization on). Confirm red, then implement, then green.
- [ ] **Step 3: Wire the boss seam.** In `BossSequence.cpp` `fallen`, where `order` is known and the shard would be granted, add once for the boss event (not per player): `archipelago::ArchipelagoClient::notifyShardEarned(order);`. Place it alongside the existing `shardsFromItems`/`addShard` logic so it fires exactly when a shard is earned; `notifyShardEarned` self-gates on the shard toggle and validity, and `checkLocation` dedupes so multiple standing players cannot double-send.
- [ ] **Step 4:** Build, run `tests.exe "[check]"` and `tests.exe "[archipelago]"` (green, `exit=0`). Format, commit:
  ```
  feat: send mirror-shard location check on boss defeat

  Jira: none (confirmed by developer)
  ```

---

## Execution Handoff

Plan complete and saved to `Doc/11-4-2026_send-location-checks-on-visit/2026-11-4-send-location-checks-on-visit-plan.md`. Two execution options:

1. **Subagent-Driven (recommended)** — I dispatch a fresh subagent per task, review between tasks, fast iteration.
2. **Inline Execution** — Execute tasks in this session with checkpoints for review.

Which approach?
