# Gargoyle Key Location Randomization Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** When an Archipelago seed turns on `gargoyle_key_randomization`, replace the in-level item at each valid Gargoyle key location with the seed-assigned item, mirroring the existing runestone override path; all other cases stay vanilla.

**Architecture:** Add a standalone `gargoyle_key_randomization` slot-data toggle to `ArchipelagoClient` (a game-thread-readable flag written on the network thread, parallel to the valid-locations state — NOT part of `ProgressionState::Option`, which is tied to owned-item masks). Gate Gargoyle key scouting on the toggle, extend the shared `forEachLevelLocation` resolution to treat Gargoyle key locations like runestones but additionally gated on the toggle, and add an `applyGargoyleKeyOverrides` pass plus a `LevelWorld` replacement step and art preloading that mirror the runestone trio.

**Tech Stack:** C++20, the APCpp Archipelago client, Catch2 tests, CMake + Ninja via `scripts/devenv.py`. Windows 11 / PowerShell.

---

## Verification Rules (read before building/testing — from `Doc/verification-reference.md`)

Every command runs from the repository root. Do not run `cmake` directly from the agent shell — wrap it in `scripts/devenv.py`.

- **Build the tests target** (capture output, filter noise, pass an explicit long timeout):
  ```powershell
  $o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
  $o | Select-String -Pattern "error|FAILED" | Select-Object -First 30
  $o | Select-Object -Last 2
  "exit=$LASTEXITCODE"
  ```
  A clean build ends with `[N/N] Linking CXX executable bin\tests.exe` and `exit=0`. Use a `timeout` of at least 1,500,000 ms; touching `ArchipelagoClient.h` or `LevelWorld.h` rebuilds many files (several minutes). Batch header edits so you build once per task, not per edit.
- **Run tests** (capture first, then read the exit code; trust the Catch2 summary line):
  ```powershell
  $o = & build\windows-ninja-debug\bin\tests.exe "[archipelago]" 2>&1
  "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed|skipped" | Select-Object -Last 6
  ```
  The binary is `build\windows-ninja-debug\bin\tests.exe` (NOT `build/windows-ninja-debug/tests`). Trust `All tests passed (...)` plus `exit=0`. Use the narrowest tags: `[archipelago]`, `[runestone]`, `[levelworld]`, or a new `[gargoyle]` tag. Combine tags AND with `"[a][b]"`, OR with `"[a],[b]"`.
- **Real-asset tests** (`realRoot()` in `ArchipelagoLevelWorldTests.cpp`) load the real G1 and can take up to ~90s each; a run that logs `Level: placed ... objects` ran for real. Confirm the summary says `All tests passed` and not `skipped`.
- **Known pre-existing failure, not yours:** `PlaySceneLocalRewindTests.cpp:109` section `level := "G2"` crashes (`SIGSEGV - Stack overflow`, exit `-1073741571`). If it is the only failure and reproduces on a clean checkout, ignore it. Do NOT run that tag for this feature.
- **Do not use `ctest`** for quick checks (4,134 tests, far too slow). Run tags directly with `tests.exe`.
- **Formatting — only the lines you changed** (whole-file formatting adds unrelated diff noise):
  ```powershell
  $cf = "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\Llvm\x64\bin\clang-format.exe"
  foreach ($f in (git diff --name-only -- src tests)) {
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
  For a brand-new untracked file, format it whole: `& $cf -i <file>`.
- **Lint** (optional per task, required before PR): set `$env:CLANG_TIDY = "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\Llvm\x64\bin\clang-tidy.exe"`, then `python scripts/lint.py --changed origin/main --quick --profile fast`.
- **Commits:** Branch is `feat/archipelago`. Conventional commits, with a `Jira: ` line only if the user supplies one (they said no ticket for this work). Stage files by name — never `git add .` (untracked `.kiro/`, `AGENTS.md`, `build_output.txt`, `.datapkg-cache/` must stay out). A `pre-push` hook runs lint; do not use `GDL_SKIP_LINT=1` unless asked.
- **Do not change existing tests.** Per AGENTS.md, modifying an existing passing test is a breaking API change requiring explicit approval. All tasks below ADD tests; none edit existing ones.

---

## File Structure

| File | Responsibility | Change |
| --- | --- | --- |
| `src/engine/archipelago/ArchipelagoClient.h` | New `kGargoyleKeyRandomizationKey`, `gargoyleKeyRandomization()` getter, `m_gargoyleKeyRandomization` flag, `onGargoyleKeyOption` handler decl, `applyGargoyleKeyOverrides` decl | Modify |
| `src/engine/archipelago/ArchipelagoClient.cpp` | Register the new slot callback, store/read the flag, add it to the option-handler table, scout Gargoyle keys when on, gate the type-7 resolution on toggle + valid-location, add `applyGargoyleKeyOverrides`, include type-7 in `assignedRecordNames` | Modify |
| `src/game/level/LevelWorld.h` | `applyArchipelagoGargoyleKeys()` and `replaceGargoyleKey(...)` decls | Modify |
| `src/game/level/LevelWorld.cpp` | Call `applyArchipelagoGargoyleKeys()` at level load; implement it and `replaceGargoyleKey` mirroring the runestone pair (validate subtype 16, Time Bomb → GAPPLE) | Modify |
| `tests/engine/archipelago/ArchipelagoProgressionTests.cpp` | Unit tests for the new toggle parse/default and gating of `scoutableLocationIds` | Modify (add tests only) |
| `tests/game/level/ArchipelagoLevelWorldTests.cpp` | `GargoyleKeyG1` fixture + replacement/vanilla/trap cases on G1's Gargoyle key (loc 64, instance 465) | Modify (add tests only) |

G1's Gargoyle key location (from `ArchipelagoLocations.inc`): `"Town - Fields - Gargoyle Key 1"`, archipelago id **64**, `localGameInstanceId` **465**, level `LEVELG1`, type **7**. Its vanilla record is a Gargoyle key figure (`ItemInfo::kGargoyleKey == 16`).

---

### Task 1: Add the `gargoyle_key_randomization` slot toggle to ArchipelagoClient

Adds a standalone network-written / game-read flag and its slot-data handler, parsed exactly like the other toggles (`parseToggle`), defaulting to off. It is deliberately NOT added to `ProgressionState::Option` because that enum drives owned-item masks; this toggle only gates scouting and replacement.

**Files:**
- Modify: `src/engine/archipelago/ArchipelagoClient.h`
- Modify: `src/engine/archipelago/ArchipelagoClient.cpp`
- Test: `tests/engine/archipelago/ArchipelagoProgressionTests.cpp`

- [ ] **Step 1: Write the failing test.** Append to `tests/engine/archipelago/ArchipelagoProgressionTests.cpp`:
  ```cpp
  TEST_CASE("the gargoyle key toggle reads booleans and 0/1 integers",
            "[archipelago][gargoyle]") {
      ModeClient mode;
      CHECK_FALSE(mode.client.gargoyleKeyRandomization()); // default off
      option(ArchipelagoClient::kGargoyleKeyRandomizationKey, "true");
      CHECK(mode.client.gargoyleKeyRandomization());
      option(ArchipelagoClient::kGargoyleKeyRandomizationKey, "0");
      CHECK_FALSE(mode.client.gargoyleKeyRandomization());
      option(ArchipelagoClient::kGargoyleKeyRandomizationKey, "2"); // any non-zero is on
      CHECK(mode.client.gargoyleKeyRandomization());
  }

  TEST_CASE("a malformed gargoyle key toggle is treated as off", "[archipelago][gargoyle]") {
      ModeClient mode;
      option(ArchipelagoClient::kGargoyleKeyRandomizationKey, "true");
      for (const char* bad : {"\"yes\"", "not json", "1.5", "[]", "null", ""}) {
          option(ArchipelagoClient::kGargoyleKeyRandomizationKey, bad);
          INFO("value " << bad);
          CHECK_FALSE(mode.client.gargoyleKeyRandomization());
      }
  }

  TEST_CASE("a reconnect clears the gargoyle key toggle", "[archipelago][gargoyle]") {
      ModeClient mode;
      option(ArchipelagoClient::kGargoyleKeyRandomizationKey, "true");
      CHECK(mode.client.gargoyleKeyRandomization());
      ArchipelagoClient::ingestItemClearForTest(); // the start of the next connection
      CHECK_FALSE(mode.client.gargoyleKeyRandomization());
  }
  ```
  (The `ModeClient` struct and `option(...)` helper already exist at the top of this file.)

- [ ] **Step 2: Add the declarations in `ArchipelagoClient.h`.** After the existing toggle keys (the `kShardRandomizationKey` line) add:
  ```cpp
      /** Slot data key for the gargoyle key location randomization toggle. Same encoding as the
       * other toggles (JSON boolean or non-zero integer); absent/invalid means off. Unlike the
       * three progression toggles it does not feed ProgressionState: it only gates gargoyle key
       * scouting and in-level replacement. */
      static constexpr std::string_view kGargoyleKeyRandomizationKey = "gargoyle_key_randomization";
  ```
  In the `public:` method area (near `validLocationsReceived()`), add:
  ```cpp
      /** Whether the seed turned on gargoyle key location randomization. Thread-safe. */
      bool gargoyleKeyRandomization() const;
  ```
  In the `private:` data area (next to `m_validReceived`), add:
  ```cpp
      std::atomic<bool> m_gargoyleKeyRandomization{false}; // network-written, read anywhere
  ```
  In the `private:` callback-handler declarations (next to `onShardOption`), add:
  ```cpp
      static void onGargoyleKeyOption(const std::string& json);
  ```

- [ ] **Step 3: Implement in `ArchipelagoClient.cpp`.**
  1. In `init()`, extend the toggle-registration loop list to include the new key:
     ```cpp
          for (const std::string_view key :
               {kLevelUnlockItemsKey, kRealmUnlockItemsKey, kShardRandomizationKey,
                kGargoyleKeyRandomizationKey}) {
              AP_RegisterSlotDataRawCallback(std::string(key), optionHandler(key));
          }
     ```
  2. Add the handler next to `onShardOption`. It does not go through `applyOption` (that writes `ProgressionState`); it parses the toggle directly and sets the flag:
     ```cpp
     void ArchipelagoClient::onGargoyleKeyOption(const std::string& json) {
         ArchipelagoClient* const self = g_instance.load();
         if (self == nullptr) {
             return;
         }
         const std::optional<bool> enabled = parseToggle(json);
         if (!enabled) {
             log::warn("Archipelago: Slot data '{}' is not a boolean or 0/1; treated as off",
                       kGargoyleKeyRandomizationKey);
         }
         const bool on = enabled.value_or(false);
         self->m_gargoyleKeyRandomization.store(on);
         log::info("Archipelago: Slot option '{}' is {}", kGargoyleKeyRandomizationKey,
                   on ? "on" : "off");
     }
     ```
  3. Register it in the `optionHandler` table:
     ```cpp
         static constexpr Entry kTable[] = {
             {kLevelUnlockItemsKey, &ArchipelagoClient::onLevelUnlockOption},
             {kRealmUnlockItemsKey, &ArchipelagoClient::onRealmUnlockOption},
             {kShardRandomizationKey, &ArchipelagoClient::onShardOption},
             {kGargoyleKeyRandomizationKey, &ArchipelagoClient::onGargoyleKeyOption},
         };
     ```
  4. Add the getter (near `validLocationsReceived()`):
     ```cpp
     bool ArchipelagoClient::gargoyleKeyRandomization() const {
         return m_gargoyleKeyRandomization.load();
     }
     ```
  5. In `onItemClear()` (which resets per-connection state), clear the flag so a reconnect starts off, next to `self->m_progression.reset();`:
     ```cpp
         self->m_gargoyleKeyRandomization.store(false);
     ```

- [ ] **Step 4: Build and run the tests.**
  ```powershell
  $o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
  $o | Select-String -Pattern "error|FAILED" | Select-Object -First 30; $o | Select-Object -Last 2; "exit=$LASTEXITCODE"
  $t = & build\windows-ninja-debug\bin\tests.exe "[gargoyle]" 2>&1
  "exit=$LASTEXITCODE"; $t | Select-String "FAILED|passed|failed" | Select-Object -Last 6
  ```
  Expect the build to end `exit=0` and the test run to report `All tests passed` with the three new `[gargoyle]` cases.

- [ ] **Step 5: Format the changed lines** (see Verification Rules) and **commit**:
  ```powershell
  git add src/engine/archipelago/ArchipelagoClient.h src/engine/archipelago/ArchipelagoClient.cpp tests/engine/archipelago/ArchipelagoProgressionTests.cpp
  git commit -m "feat: add gargoyle_key_randomization slot toggle to Archipelago client"
  ```

---

### Task 2: Scout Gargoyle key locations only when the toggle is on

Extends `scoutableLocationIds()` so valid Gargoyle key (type 7) locations are scouted when the toggle is on, and excluded when it is off — so a run with the setting off scouts exactly what it does today. Populating the scout set is what lets the server report an assignment for the location, which the replacement later reads.

**Files:**
- Modify: `src/engine/archipelago/ArchipelagoClient.cpp` (the `scoutableLocationIds()` body)
- Test: `tests/engine/archipelago/ArchipelagoProgressionTests.cpp`

- [ ] **Step 1: Write the failing test.** Append to `tests/engine/archipelago/ArchipelagoProgressionTests.cpp`:
  ```cpp
  TEST_CASE("gargoyle key locations are scouted only when the toggle is on",
            "[archipelago][gargoyle]") {
      ModeClient mode;
      // Valid set lists G1's first chest (loc 1, type 1) and its gargoyle key (loc 64, type 7).
      ArchipelagoClient::ingestValidLocationsForTest("[1, 64]");
      const auto chestOnly = mode.client.scoutableLocationIds();
      CHECK(chestOnly.contains(1));        // chest always scoutable
      CHECK_FALSE(chestOnly.contains(64)); // gargoyle key excluded while the toggle is off

      option(ArchipelagoClient::kGargoyleKeyRandomizationKey, "true");
      const auto withKeys = mode.client.scoutableLocationIds();
      CHECK(withKeys.contains(1));
      CHECK(withKeys.contains(64)); // now included
  }
  ```

- [ ] **Step 2: Run it to confirm it fails.**
  ```powershell
  $o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
  $o | Select-String "error|FAILED" | Select-Object -First 20; "exit=$LASTEXITCODE"
  $t = & build\windows-ninja-debug\bin\tests.exe "gargoyle key locations are scouted*" 2>&1
  "exit=$LASTEXITCODE"; $t | Select-String "FAILED|passed|failed" | Select-Object -Last 4
  ```
  Expect the new case to FAIL (loc 64 is scouted regardless, or never) — confirming the gate is missing.

- [ ] **Step 3: Implement the gate in `scoutableLocationIds()`.** Replace the `swappable` predicate so Gargoyle keys are included only when the toggle is on:
  ```cpp
  std::set<int64_t> ArchipelagoClient::scoutableLocationIds() const {
      std::set<int64_t> ids;
      const bool keysOn = m_gargoyleKeyRandomization.load();
      const std::scoped_lock lock(m_validMutex);
      for (const auto& [name, info] : LOCATION_NAME_TO_ID) {
          const bool swappable = info.type == kLocationTypeChest ||
                                 info.type == kLocationTypeRunestone ||
                                 (keysOn && info.type == kLocationTypeGargoyleKey);
          if (swappable && m_validLocations.contains(info.archipelagoId)) {
              ids.insert(info.archipelagoId);
          }
      }
      return ids;
  }
  ```
  (`m_gargoyleKeyRandomization` is atomic, so read it before taking `m_validMutex` to avoid holding the lock across the atomic load — no correctness issue either way, but keep the lock scope minimal as the original did.)

- [ ] **Step 4: Build and run.**
  ```powershell
  $o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
  $o | Select-String "error|FAILED" | Select-Object -First 20; $o | Select-Object -Last 2; "exit=$LASTEXITCODE"
  $t = & build\windows-ninja-debug\bin\tests.exe "[gargoyle]" 2>&1
  "exit=$LASTEXITCODE"; $t | Select-String "FAILED|passed|failed" | Select-Object -Last 6
  ```
  Expect `All tests passed`.

- [ ] **Step 5: Format changed lines and commit.**
  ```powershell
  git add src/engine/archipelago/ArchipelagoClient.cpp tests/engine/archipelago/ArchipelagoProgressionTests.cpp
  git commit -m "feat: scout gargoyle key locations when randomization is on"
  ```

---

### Task 3: Resolve Gargoyle key overrides (client-side apply pass)

Extends the shared `forEachLevelLocation` so type-7 locations resolve like runestones (valid-location gate) but additionally gated on the toggle, adds `applyGargoyleKeyOverrides` (parallel to `applyRunestoneOverrides`), and includes type-7 in `assignedRecordNames` so the assigned art preloads. This is client-side only; `LevelWorld` wiring is Task 4.

**Files:**
- Modify: `src/engine/archipelago/ArchipelagoClient.h` (declare `applyGargoyleKeyOverrides`)
- Modify: `src/engine/archipelago/ArchipelagoClient.cpp` (`forEachLevelLocation`, `applyGargoyleKeyOverrides`, `assignedRecordNames`)

- [ ] **Step 1: Declare `applyGargoyleKeyOverrides` in `ArchipelagoClient.h`.** After the `applyRunestoneOverrides` declaration add:
  ```cpp
      /**
       * Like applyRunestoneOverrides, for the standing gargoyle key pickups of levelName. Resolves
       * a location only when gargoyle key randomization is on and the seed reported the location as
       * valid; any other stays vanilla. Calls applyOne with the pickup's ItemInstance id and the
       * item to put there.
       */
      void applyGargoyleKeyOverrides(std::string_view levelName, const ChestOverrideFn& applyOne);
  ```

- [ ] **Step 2: Gate type-7 resolution in `forEachLevelLocation`.** The function currently gates only runestones on the valid-location set. Change that block so a Gargoyle key is left vanilla when the toggle is off OR the location is not valid:
  ```cpp
          if (type == kLocationTypeRunestone && !isValidLocation(location.archipelagoId)) {
              if (logSkips) {
                  log::trace("Archipelago: {} kept vanilla (not in this seed)", name);
              }
              visit(name, location, nullptr);
              continue;
          }
          if (type == kLocationTypeGargoyleKey &&
              (!m_gargoyleKeyRandomization.load() || !isValidLocation(location.archipelagoId))) {
              if (logSkips) {
                  log::trace("Archipelago: {} kept vanilla (gargoyle key not randomized)", name);
              }
              visit(name, location, nullptr);
              continue;
          }
  ```

- [ ] **Step 3: Add `applyGargoyleKeyOverrides` next to `applyRunestoneOverrides`:**
  ```cpp
  void ArchipelagoClient::applyGargoyleKeyOverrides(std::string_view levelName,
                                                    const ChestOverrideFn& applyOne) {
      applyOverrides(levelName, kLocationTypeGargoyleKey, "Gargoyle Key", applyOne);
  }
  ```
  (`applyOverrides` already short-circuits when `!m_archipelagoModeSelected`, resolves the own slot, and logs an `applied=/vanilla=` summary — reused unchanged.)

- [ ] **Step 4: Include type-7 in `assignedRecordNames`** so the assigned item's art preloads for the level. Change the type loop:
  ```cpp
      for (const int32_t type :
           {kLocationTypeChest, kLocationTypeRunestone, kLocationTypeGargoyleKey}) {
          forEachLevelLocation(levelName, type, slot, false,
                               [&](const std::string&, const LocationInfo&, const ItemMapping* item) {
                                   if (item != nullptr) {
                                       names.push_back(item->recordName);
                                   }
                               });
      }
  ```
  Because the toggle gate lives in `forEachLevelLocation`, a type-7 location with the toggle off resolves to `nullptr` and contributes no record name — so art preloading stays correct automatically.

- [ ] **Step 5: Build (no new test yet — Task 4 drives this through `LevelWorld`).**
  ```powershell
  $o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
  $o | Select-String "error|FAILED" | Select-Object -First 20; $o | Select-Object -Last 2; "exit=$LASTEXITCODE"
  ```
  Then run `[archipelago]` to confirm nothing regressed:
  ```powershell
  $t = & build\windows-ninja-debug\bin\tests.exe "[archipelago]" 2>&1
  "exit=$LASTEXITCODE"; $t | Select-String "FAILED|passed|failed" | Select-Object -Last 6
  ```
  Expect `All tests passed`.

- [ ] **Step 6: Format changed lines and commit.**
  ```powershell
  git add src/engine/archipelago/ArchipelagoClient.h src/engine/archipelago/ArchipelagoClient.cpp
  git commit -m "feat: resolve gargoyle key overrides gated on the randomization toggle"
  ```

---

### Task 4: Replace the Gargoyle key pickup in the level (LevelWorld wiring + end-to-end tests)

Mirrors the runestone trio: a `LevelWorld::applyArchipelagoGargoyleKeys()` pass called at level load, and `replaceGargoyleKey(...)` that validates the vanilla instance is a Gargoyle key pickup (subtype 16), applies the Time-Bomb → GAPPLE substitution, and retargets the instance. The end-to-end tests load the real G1 and assert on its Gargoyle key (loc 64, instance 465).

**Files:**
- Modify: `src/game/level/LevelWorld.h`
- Modify: `src/game/level/LevelWorld.cpp`
- Test: `tests/game/level/ArchipelagoLevelWorldTests.cpp`

- [ ] **Step 1: Write the failing tests.** Append to `tests/game/level/ArchipelagoLevelWorldTests.cpp` a fixture mirroring `RunestoneG1`, plus cases. G1's Gargoyle key is loc **64**, instance **465**:
  ```cpp
  /** Loads the real G1 with one assignment for its gargoyle key: location 64, layout instance
   * 465. The toggle is on unless @p randomize is false. */
  struct GargoyleKeyG1 {
      static constexpr usize kInstance = 465;

      ArchipelagoClient client;
      test::FakeRenderDevice device;
      LevelWorld world;

      GargoyleKeyG1(const std::filesystem::path& root, std::string_view item, bool listed = true,
                    bool randomize = true,
                    int player = ArchipelagoClient::kTestOwnSlot) {
          ArchipelagoClient::resetSessionForTest();
          client.markActive();
          client.setArchipelagoModeSelected(true);
          client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
          if (randomize) {
              ArchipelagoClient::ingestSlotOptionForTest(
                  ArchipelagoClient::kGargoyleKeyRandomizationKey, "true");
          }
          if (listed) {
              ArchipelagoClient::ingestValidLocationsForTest("[64]");
          }
          if (!item.empty()) {
              client.cacheAssignmentForTest(64, std::string(item), player);
          }
          LevelCatalog catalog;
          REQUIRE(catalog.load(root));
          REQUIRE(world.load(device, root, *catalog.byName("G1")));
      }

      std::string record() const {
          const auto& layout = world.layout();
          return layout.itemInfos()[static_cast<usize>(layout.itemInstances()[kInstance].info)]
              .name;
      }

      const PlacedItems::Item* pickup() const {
          const PlacedItems& placed = world.placedItems();
          for (usize i = 0; i < placed.size(); ++i) {
              if (placed.item(i).instance == static_cast<s32>(kInstance)) {
                  return &placed.item(i);
              }
          }
          return nullptr;
      }

      /** The vanilla gargoyle key record G1's instance 465 names when unreplaced. */
      std::string vanillaRecord() const { return record(); }
  };
  ```
  Then the cases:
  ```cpp
  TEST_CASE("a listed gargoyle key becomes its assigned pickup",
            "[archipelago][levelworld][gargoyle]") {
      const auto root = realRoot();
      SECTION("an ordinary item") {
          GargoyleKeyG1 g1(root, "Apple");
          CHECK(g1.record() == "APPLE");
          const auto* pickup = g1.pickup();
          REQUIRE(pickup != nullptr);
          CHECK(pickup->name == "APPLE");
      }
      SECTION("a rune whose art lives in another realm's archive") {
          GargoyleKeyG1 g1(root, "Rune B1");
          CHECK(g1.record() == "RUNEB1");
          REQUIRE(g1.pickup() != nullptr);
          CHECK(g1.pickup()->name == "RUNEB1");
      }
  }

  TEST_CASE("a Time Bomb on a gargoyle key becomes a Rotten Apple",
            "[archipelago][levelworld][gargoyle]") {
      GargoyleKeyG1 g1(realRoot(), "Time Bomb");
      CHECK(g1.record() == "GAPPLE");
      REQUIRE(g1.pickup() != nullptr);
      CHECK(g1.pickup()->name == "GAPPLE");
  }

  TEST_CASE("a gargoyle key stays vanilla when it cannot be replaced",
            "[archipelago][levelworld][gargoyle]") {
      const auto root = realRoot();
      // Capture the vanilla record once from a non-randomized load for comparison.
      const std::string vanilla = GargoyleKeyG1(root, "", true, false).record();
      REQUIRE(vanilla != "APPLE");

      SECTION("randomization toggle off") {
          GargoyleKeyG1 g1(root, "Apple", true, false);
          CHECK(g1.record() == vanilla);
          CHECK(g1.pickup() != nullptr);
      }
      SECTION("not listed in the seed") {
          GargoyleKeyG1 g1(root, "Apple", false, true);
          CHECK(g1.record() == vanilla);
      }
      SECTION("another player's item") {
          GargoyleKeyG1 g1(root, "Apple", true, true, ArchipelagoClient::kTestOwnSlot + 1);
          CHECK(g1.record() == vanilla);
      }
      SECTION("no assignment yet") {
          GargoyleKeyG1 g1(root, "", true, true);
          CHECK(g1.record() == vanilla);
      }
  }
  ```

- [ ] **Step 2: Declare the two methods in `LevelWorld.h`.** After the `replaceRunestone` declaration add:
  ```cpp
      /** Points the level's listed, assigned gargoyle keys at the Archipelago items placed there.
       * Runs alongside applyArchipelagoRunestones, after the art loads and before pickups bind. */
      void applyArchipelagoGargoyleKeys();

      /** Points gargoyle key instance @p instance at the record @p recordName (item @p itemName,
       * for the log); false, leaving it vanilla, when that cannot be done. */
      bool replaceGargoyleKey(int64_t instance, std::string_view itemName,
                              std::string_view recordName);
  ```

- [ ] **Step 3: Call the new pass at level load.** In `LevelWorld.cpp`, right after the existing `applyArchipelagoRunestones();` call (near line 327), add:
  ```cpp
      applyArchipelagoGargoyleKeys();
  ```

- [ ] **Step 4: Implement both methods in `LevelWorld.cpp`,** next to `applyArchipelagoRunestones` / `replaceRunestone`. `replaceGargoyleKey` mirrors `replaceRunestone` but validates subtype `kGargoyleKey` (16):
  ```cpp
  void LevelWorld::applyArchipelagoGargoyleKeys() {
      auto* const client = archipelago::ArchipelagoClient::current();
      if (m_archipelagoBase < 0 || client == nullptr) {
          return;
      }
      client->applyGargoyleKeyOverrides(
          m_ref.directoryName(), [&](int64_t instance, const archipelago::ItemMapping& item) {
              // A Time Bomb cannot lie on the floor: a Rotten Apple stands in for it.
              const std::string_view recordName =
                  item.recordName == "TIMEBOMB" ? "GAPPLE" : std::string_view{item.recordName};
              return replaceGargoyleKey(instance, item.name, recordName);
          });
  }

  bool LevelWorld::replaceGargoyleKey(int64_t instance, std::string_view itemName,
                                      std::string_view recordName) {
      const auto& instances = m_layout.itemInstances();
      const auto& infos = m_layout.itemInfos();
      if (instance < 0 || static_cast<usize>(instance) >= instances.size()) {
          return false;
      }
      const s32 vanilla = instances[static_cast<usize>(instance)].info;
      if (vanilla < 0 || static_cast<usize>(vanilla) >= infos.size() ||
          infos[static_cast<usize>(vanilla)].type != ItemInfo::kPowerup ||
          infos[static_cast<usize>(vanilla)].subtype != ItemInfo::kGargoyleKey) {
          log::warn("Level: instance {} is not a gargoyle key; it stays vanilla", instance);
          return false;
      }
      const s32 record = archipelagoRecord(recordName);
      if (record < 0 || !archipelagoArtReachable(recordName)) {
          log::warn("Level: gargoyle key {} stays vanilla; {} is unavailable", instance,
                    recordName);
          return false;
      }
      std::array<u8, 12> params{};
      if (recordName == "SCROLL") {
          params[0] = 1; // a scroll's page counts from one
      }
      const std::string vanillaName = infos[static_cast<usize>(vanilla)].name;
      if (!m_layout.retargetItemInstance(static_cast<usize>(instance), record, params)) {
          return false;
      }
      const auto* const location =
          archipelago::ArchipelagoClient::findLocation(m_ref.directoryName(), instance);
      log::info("Archipelago: {} replaced {} with {} [{}]",
                location != nullptr
                    ? location->name
                    : std::format("{} gargoyle key {}", m_ref.directoryName(), instance),
                vanillaName, itemName, recordName);
      return true;
  }
  ```
  Note: `ItemInfo::kGargoyleKey` (value 16) is already defined in `engine/assets/WorldLayout.h`, which `LevelWorld.cpp` includes via the runestone path — no new include needed. If the build reports it as undeclared, add `#include "engine/assets/WorldLayout.h"` (it is almost certainly already transitively included).

- [ ] **Step 5: Build and run the new end-to-end tests.** This touches `LevelWorld.h`, so expect a multi-minute rebuild.
  ```powershell
  $o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
  $o | Select-String "error|FAILED" | Select-Object -First 30; $o | Select-Object -Last 2; "exit=$LASTEXITCODE"
  $t = & build\windows-ninja-debug\bin\tests.exe "[gargoyle]" 2>&1
  "exit=$LASTEXITCODE"; $t | Select-String "FAILED|passed|failed|skipped" | Select-Object -Last 8
  ```
  Expect `All tests passed`. If the real-asset cases report `skipped`, the game data is not present; note it rather than treating it as a pass.

- [ ] **Step 6: Format changed lines and commit.**
  ```powershell
  git add src/game/level/LevelWorld.h src/game/level/LevelWorld.cpp tests/game/level/ArchipelagoLevelWorldTests.cpp
  git commit -m "feat: replace gargoyle key pickups with assigned Archipelago items"
  ```

---

### Task 5: Full-feature verification and regression check

Confirms the whole feature works together and that the runestone/chest paths are unchanged, including the scout set when the toggle is off (AC-009).

**Files:** none (verification only).

- [ ] **Step 1: Run the full Archipelago + levelworld + runestone + gargoyle suite.**
  ```powershell
  $t = & build\windows-ninja-debug\bin\tests.exe "[archipelago],[levelworld],[runestone],[gargoyle]" 2>&1
  "exit=$LASTEXITCODE"; $t | Select-String "FAILED|passed|failed|skipped" | Select-Object -Last 10
  ```
  Expect `All tests passed`. (Comma = OR across tags.)

- [ ] **Step 2: Confirm the scout-set regression guard.** Re-read the Task 2 test output specifically for "gargoyle key locations are scouted only when the toggle is on" and the existing "without an assigned rune the level's scope is unchanged" / "a runestone stays vanilla when it cannot be replaced" cases — all must pass, proving the off-path matches today's behavior (AC-009).

- [ ] **Step 3: Lint the changed files.**
  ```powershell
  $env:CLANG_TIDY = "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\Llvm\x64\bin\clang-tidy.exe"
  python scripts/lint.py --changed origin/main --quick --profile fast
  ```
  Fix any findings in the files this feature touched. (If `compile_commands.json` is missing at the repo root, see the verification reference's Lint note.)

- [ ] **Step 4: Spot-check the pre-existing-failure boundary.** If you ran any broad tag that happened to include `PlaySceneLocalRewindTests`, confirm the only failure is that known `level := "G2"` stack-overflow case and that it reproduces without your changes (stash, rebuild, run the one case, pop). Do not add it to your feature's test tags.

- [ ] **Step 5: No commit** (verification only). Proceed to QA review per AGENTS.md (`qa-review` skill) before opening a PR.

---

## Self-Review

**Spec coverage:**
- FR-001/FR-002 (toggle key + default off) → Task 1.
- FR-003 (act only on mapped type-7 locations) → Tasks 2–4 all key off `kLocationTypeGargoyleKey` from the existing mapping.
- FR-004/FR-005 (scout gated on toggle) → Task 2.
- FR-006/FR-007/FR-010 (per-location eligibility; vanilla otherwise) → Task 3 (`forEachLevelLocation` gate) + Task 4 vanilla cases.
- FR-008 (art preloading) → Task 3 Step 4 (`assignedRecordNames` includes type 7) + Task 4 "art lives in another realm's archive" case.
- FR-009 (Time Bomb → GAPPLE) → Task 4 trap case.
- FR-011 (no location check on collect) → not touched by any task; `onLocationChecked` / collection path left unchanged by construction.
- FR-012 / AC-009 (other kinds unchanged) → Task 5 regression run; Task 2 off-path test.
- AC-001..AC-008 map to Task 1–4 tests; AC-009 to Task 5.

**Placeholder scan:** No TBD/TODO/"handle edge cases" left; every code step shows complete code and exact commands.

**Type consistency:** Names used consistently across tasks — `kGargoyleKeyRandomizationKey`, `gargoyleKeyRandomization()`, `m_gargoyleKeyRandomization`, `onGargoyleKeyOption`, `applyGargoyleKeyOverrides`, `applyArchipelagoGargoyleKeys`, `replaceGargoyleKey`, `kLocationTypeGargoyleKey` (already in the header), `ItemInfo::kGargoyleKey` (== 16, already in WorldLayout.h). The G1 fixture constants (loc 64, instance 465) match `ArchipelagoLocations.inc`.

One note for the implementer: Task 4's "stays vanilla" test derives the vanilla record at runtime from a non-randomized load rather than hard-coding G1's gargoyle key record name, so the test stays correct regardless of the exact vanilla record string.
