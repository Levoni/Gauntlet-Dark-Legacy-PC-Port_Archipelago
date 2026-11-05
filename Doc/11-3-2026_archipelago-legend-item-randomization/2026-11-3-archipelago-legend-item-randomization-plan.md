# Legend Item Location Randomization Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use subagent-driven-development (recommended) or executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Let Archipelago seeds randomize the item shown at Legend-type locations in the level, gated by a `legend_randomization` slot-data setting, exactly as gargoyle-key randomization already works.

**Architecture:** Extend the existing `ArchipelagoClient` and `LevelWorld` by cloning the gargoyle-key path. Add a `legend_randomization` slot-data toggle and an in-memory flag, include eligible Legend-type location ids in scouting, add a Legend branch to the shared `forEachLevelLocation` gating, expose an `applyLegendOverrides` apply pass, and wire an `applyArchipelagoLegends` / `replaceLegend` pair into level loading. This change only replaces/shows the item at the location; granting the received item and sending the location check are a future story.

**Tech Stack:** C++ (C++20 modules/headers), Catch2 tests, CMake + Ninja via `scripts/devenv.py`. Windows / PowerShell.

---

## IMPORTANT: Verification rules for every build/test/format step

This repo has specific tooling quirks. **Before building, testing, or formatting, read `Doc/verification-reference.md`.** The steps below cite it; follow it exactly to avoid known round-trip mistakes. The essentials:

- **Never** run `cmake`/`ninja`/`cl`/`clang-format` straight from the agent shell — they are not on PATH. Always go through `python scripts/devenv.py -- <command>` (or the LLVM full paths for clang-format). (verification-reference §1, Formatting)
- **Build the tests target:**
  ```powershell
  python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests
  ```
  Builds print hundreds of pre-existing `C4099` warnings — capture and filter output, and read the exit code separately (verification-reference §3):
  ```powershell
  $o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
  $o | Select-String -Pattern "error|FAILED" | Select-Object -First 30
  $o | Select-Object -Last 2
  "exit=$LASTEXITCODE"
  ```
  A clean build ends with `Linking CXX executable bin\tests.exe` and `exit=0`.
- **The test binary is `build\windows-ninja-debug\bin\tests.exe`** — NOT `build/windows-ninja-debug/tests` (verification-reference §2).
- **Run the narrow tag and capture before reading the exit code** (verification-reference §6, §7):
  ```powershell
  $o = & build\windows-ninja-debug\bin\tests.exe "[archipelago]" 2>&1
  "exit=$LASTEXITCODE"; $o | Select-String "test cases:|failed|All tests passed"
  ```
  Trust `All tests passed` + `exit=0`. Do **not** wrap in `cmd /c "... & echo exit=%errorlevel%"` (verification-reference "Gotcha").
- **Known pre-existing failure** that is NOT yours: `PlaySceneLocalRewindTests.cpp:109` ("whole native scenes rewind...", section `level := "G2"`) SIGSEGVs. Use the `[archipelago]` / `[levelworld]` tags so you don't run it; if you ever run a broad set, confirm it is the only failure (verification-reference "Known pre-existing test failure").
- **Pass an explicit `timeout`** on build and test commands; a first build can take several minutes (verification-reference §4). Touching the shared header `WorldLayout.h` rebuilds ~950 files — Task 1 does this once, so batch it (verification-reference §3 timing note).
- **Format only changed lines** with the Visual Studio clang-format, using the per-file `--lines` loop in verification-reference "Formatting". Do NOT format whole existing files (it adds unrelated diff). New untracked files are formatted whole: `& $cf -i <file>`.
- **Commits:** The working branch is `feat/archipelago`; no Jira ticket is required for this work unless the user says otherwise (verification-reference "Git and repository notes"). Stage files by name — never `git add .`. A `pre-push` hook runs lint; do not use `GDL_SKIP_LINT=1` unless asked. Use conventional-commit messages.

---

## File Structure

| File | Responsibility | Change |
|------|----------------|--------|
| `src/engine/assets/WorldLayout.h` | Item subtype constants | Add `ItemInfo::kLegend = 13` |
| `src/engine/archipelago/ArchipelagoClient.h` | Client API + slot-data keys + members | Add `kLegendRandomizationKey`, `legendRandomization()`, `applyLegendOverrides()`, `onLegendOption()`, `m_legendRandomization` |
| `src/engine/archipelago/ArchipelagoClient.cpp` | Slot-data intake, scouting, gating, apply | Register key; reset on reconnect; `scoutableLocationIds()` + `forEachLevelLocation()` Legend branch; `applyLegendOverrides`; `onLegendOption`; option-handler table; accessor; log strings |
| `src/game/world/LevelWorld.h` | Level item-override hooks | Declare `applyArchipelagoLegends()` + `replaceLegend()` |
| `src/game/world/LevelWorld.cpp` | In-level replacement | Call `applyArchipelagoLegends()`; implement it + `replaceLegend()` |
| `tests/engine/archipelago/ArchipelagoClientTests.cpp` | Client unit tests | Add Legend scouting/gating/apply tests mirroring runestone + gargoyle tests |

**Reference files (read, do not edit unless noted):** `Doc/verification-reference.md`, and the spec `Doc/11-3-2026_archipelago-legend-item-randomization/Spec.md`.

The existing gargoyle-key implementation is the canonical template for every task. Keep names and structure parallel so the two features read identically.

---

### Task 1: Add the `kLegend` item subtype constant

**Files:**
- Modify: `src/engine/assets/WorldLayout.h` (the `ItemInfo` subtype block, after `kRunestone`)

This is the one shared-header change; doing it first and alone keeps the ~950-file rebuild to one occurrence (verification-reference §3 timing).

- [ ] **Step 1: Add the constant.** In `struct ItemInfo`, directly after the `kRunestone` line, add:
  ```cpp
    static constexpr s32 kLegend = 13;     ///< the powerup subtype of a legend (quest) item
  ```
  Place it in subtype-numeric order (after `kRunestone = 10`, before `kScroll = 14`).

- [ ] **Step 2: Build the tests target** using the capture-and-filter command in the verification rules above, with `timeout` set to at least 900000 ms (first rebuild touches ~950 files). Confirm it ends with `exit=0`.

- [ ] **Step 3: Format the changed line** with the per-file `--lines` clang-format loop from verification-reference "Formatting".

- [ ] **Step 4: Commit.**
  ```powershell
  git add src/engine/assets/WorldLayout.h
  git commit -m "feat(archipelago): add ItemInfo::kLegend subtype constant"
  ```

---

### Task 2: Add the `legend_randomization` slot-data toggle to the client

Mirror the gargoyle-key toggle end to end: key constant, member flag, handler, option-table entry, registration, per-reconnect reset, and accessor.

**Files:**
- Modify: `src/engine/archipelago/ArchipelagoClient.h`
- Modify: `src/engine/archipelago/ArchipelagoClient.cpp`
- Test: `tests/engine/archipelago/ArchipelagoClientTests.cpp`

- [ ] **Step 1: Write the failing test.** In `ArchipelagoClientTests.cpp`, add these cases near the gargoyle/valid-location tests. They use the existing `ingestSlotOptionForTest` helper (already used for other options) and the public accessor added in this task:
  ```cpp
  TEST_CASE("legend randomization option defaults off", "[archipelago]") {
      ArchipelagoClient client;
      client.markActive();
      CHECK_FALSE(client.legendRandomization());
  }

  TEST_CASE("legend randomization option reads boolean and integer forms", "[archipelago]") {
      ArchipelagoClient client;
      client.markActive();
      CHECK(client.ingestSlotOptionForTest("legend_randomization", "true"));
      CHECK(client.legendRandomization());
      CHECK(client.ingestSlotOptionForTest("legend_randomization", "false"));
      CHECK_FALSE(client.legendRandomization());
      CHECK(client.ingestSlotOptionForTest("legend_randomization", "1"));
      CHECK(client.legendRandomization());
      CHECK(client.ingestSlotOptionForTest("legend_randomization", "0"));
      CHECK_FALSE(client.legendRandomization());
  }

  TEST_CASE("legend randomization option treats junk as off", "[archipelago]") {
      ArchipelagoClient client;
      client.markActive();
      CHECK(client.ingestSlotOptionForTest("legend_randomization", "1"));
      CHECK(client.ingestSlotOptionForTest("legend_randomization", R"("yes")"));
      CHECK_FALSE(client.legendRandomization());
  }
  ```

- [ ] **Step 2: Run the test to verify it fails to compile/link** (the key, accessor, and handler don't exist yet):
  ```powershell
  $o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
  $o | Select-String -Pattern "error|FAILED" | Select-Object -First 30; "exit=$LASTEXITCODE"
  ```
  Expect a non-zero exit with unresolved `legendRandomization` / `legend_randomization`.

- [ ] **Step 3: Add the slot-data key constant.** In `ArchipelagoClient.h`, directly after `kGargoyleKeyRandomizationKey`, add:
  ```cpp
    /** Slot data key for the legend item location randomization toggle. Same encoding as the
     * other toggles (JSON boolean or non-zero integer); absent/invalid means off. Like the
     * gargoyle key toggle it does not feed ProgressionState: it only gates legend item
     * scouting and in-level replacement. */
    static constexpr std::string_view kLegendRandomizationKey = "legend_randomization";
  ```

- [ ] **Step 4: Add the accessor declaration.** In `ArchipelagoClient.h`, directly after the `gargoyleKeyRandomization()` declaration:
  ```cpp
    /** Whether the seed turned on legend item location randomization. Thread-safe. */
    bool legendRandomization() const;
  ```

- [ ] **Step 5: Add the member flag.** In `ArchipelagoClient.h`, directly after `std::atomic<bool> m_gargoyleKeyRandomization{false};`:
  ```cpp
    std::atomic<bool> m_legendRandomization{false}; // network-written, read anywhere
  ```

- [ ] **Step 6: Add the handler declaration.** In `ArchipelagoClient.h`, directly after `static void onGargoyleKeyOption(const std::string& json);`:
  ```cpp
    static void onLegendOption(const std::string& json);
  ```

- [ ] **Step 7: Implement the accessor.** In `ArchipelagoClient.cpp`, directly after the `gargoyleKeyRandomization()` definition:
  ```cpp
  bool ArchipelagoClient::legendRandomization() const {
      return m_legendRandomization.load();
  }
  ```

- [ ] **Step 8: Implement the handler.** In `ArchipelagoClient.cpp`, directly after the `onGargoyleKeyOption` definition, clone it for legends:
  ```cpp
  void ArchipelagoClient::onLegendOption(const std::string& json) {
      ArchipelagoClient* const self = g_instance.load();
      if (self == nullptr) {
          return;
      }
      const std::optional<bool> enabled = parseBoolOption(json); // same parse the other toggles use
      if (!enabled) {
          log::warn("Archipelago: Slot data '{}' is not a boolean or 0/1; treated as off",
                    kLegendRandomizationKey);
      }
      const bool on = enabled.value_or(false);
      self->m_legendRandomization.store(on);
      log::info("Archipelago: Slot option '{}' is {}", kLegendRandomizationKey, on ? "on" : "off");
  }
  ```
  NOTE: match whatever boolean-parse expression `onGargoyleKeyOption` uses verbatim (it is the function that produces `enabled` there). If it inlines the parse rather than calling a helper, inline the identical code here.

- [ ] **Step 9: Register the key for slot-data callbacks.** In `ArchipelagoClient::init()`, add `kLegendRandomizationKey` to the key list in the registration loop:
  ```cpp
          for (const std::string_view key : {kLevelUnlockItemsKey, kRealmUnlockItemsKey,
                                             kShardRandomizationKey, kGargoyleKeyRandomizationKey,
                                             kLegendRandomizationKey}) {
              AP_RegisterSlotDataRawCallback(std::string(key), optionHandler(key));
          }
  ```

- [ ] **Step 10: Add the option-handler table entry.** In `ArchipelagoClient::optionHandler(...)`, add to the `kTable`, after the gargoyle-key entry:
  ```cpp
          {kLegendRandomizationKey, &ArchipelagoClient::onLegendOption},
  ```

- [ ] **Step 11: Reset the flag on every (re)connection.** In the `onItemClear` path where `m_gargoyleKeyRandomization.store(false)` runs (directly after it), add:
  ```cpp
      self->m_legendRandomization.store(false);
  ```

- [ ] **Step 12: Build and run the tag.** Build (capture/filter/exit as in the verification rules), then:
  ```powershell
  $o = & build\windows-ninja-debug\bin\tests.exe "[archipelago]" 2>&1
  "exit=$LASTEXITCODE"; $o | Select-String "test cases:|failed|All tests passed"
  ```
  Expect `All tests passed` and `exit=0`.

- [ ] **Step 13: Format changed lines** (per-file `--lines` loop; verification-reference "Formatting").

- [ ] **Step 14: Commit.**
  ```powershell
  git add src/engine/archipelago/ArchipelagoClient.h src/engine/archipelago/ArchipelagoClient.cpp tests/engine/archipelago/ArchipelagoClientTests.cpp
  git commit -m "feat(archipelago): add legend_randomization slot-data toggle"
  ```

---

### Task 3: Include eligible Legend locations in scouting

A Legend location is scoutable only when `legend_randomization` is on AND its id is in `valid_locations`, mirroring the gargoyle-key rule in `scoutableLocationIds()`.

**Files:**
- Modify: `src/engine/archipelago/ArchipelagoClient.cpp` (`scoutableLocationIds()`)
- Test: `tests/engine/archipelago/ArchipelagoClientTests.cpp`

Pick a real Legend location id for the tests: `1077` is `"Town - Cemetary - Legend"` (type 4) from `ArchipelagoLocations.inc`.

- [ ] **Step 1: Write the failing tests.**
  ```cpp
  TEST_CASE("legend locations are scoutable only when randomized and valid", "[archipelago]") {
      ArchipelagoClient client;
      client.markActive();
      // 1077 is the Cemetary legend (type 4); 2 is a chest.
      ArchipelagoClient::ingestValidLocationsForTest("[2, 1077]");

      // Legend off: 1077 is excluded, the chest remains.
      CHECK(client.scoutableLocationIds() == std::set<int64_t>{2});

      // Legend on: 1077 joins the set.
      CHECK(client.ingestSlotOptionForTest("legend_randomization", "1"));
      CHECK(client.scoutableLocationIds() == std::set<int64_t>{2, 1077});
  }

  TEST_CASE("legend locations not in valid list stay out of scouting", "[archipelago]") {
      ArchipelagoClient client;
      client.markActive();
      CHECK(client.ingestSlotOptionForTest("legend_randomization", "1"));
      ArchipelagoClient::ingestValidLocationsForTest("[2]"); // legend 1077 not listed
      CHECK(client.scoutableLocationIds() == std::set<int64_t>{2});
  }
  ```

- [ ] **Step 2: Run the tests to verify they fail** (1077 is not yet scoutable even when on):
  ```powershell
  $o = & build\windows-ninja-debug\bin\tests.exe "legend locations*" 2>&1
  "exit=$LASTEXITCODE"; $o | Select-String "test cases:|failed|All tests passed"
  ```
  (Build first if sources changed.) Expect a failing assertion on the `{2, 1077}` expectation.

- [ ] **Step 3: Add the Legend branch to `scoutableLocationIds()`.** It currently computes `keysOn` and `swappable`. Add a legend flag and extend `swappable`:
  ```cpp
  std::set<int64_t> ArchipelagoClient::scoutableLocationIds() const {
      std::set<int64_t> ids;
      const bool keysOn = m_gargoyleKeyRandomization.load();
      const bool legendsOn = m_legendRandomization.load();
      const std::scoped_lock lock(m_validMutex);
      for (const auto& [name, info] : LOCATION_NAME_TO_ID) {
          const bool swappable = info.type == kLocationTypeChest ||
                                 info.type == kLocationTypeRunestone ||
                                 (keysOn && info.type == kLocationTypeGargoyleKey) ||
                                 (legendsOn && info.type == kLocationTypeLegend);
          if (swappable && m_validLocations.contains(info.archipelagoId)) {
              ids.insert(info.archipelagoId);
          }
      }
      return ids;
  }
  ```

- [ ] **Step 4: Run the tests to verify they pass.**
  ```powershell
  $o = & build\windows-ninja-debug\bin\tests.exe "[archipelago]" 2>&1
  "exit=$LASTEXITCODE"; $o | Select-String "test cases:|failed|All tests passed"
  ```
  Expect `All tests passed` + `exit=0`.

- [ ] **Step 5: Format changed lines** (per-file `--lines` loop).

- [ ] **Step 6: Commit.**
  ```powershell
  git add src/engine/archipelago/ArchipelagoClient.cpp tests/engine/archipelago/ArchipelagoClientTests.cpp
  git commit -m "feat(archipelago): scout legend locations when randomized and valid"
  ```

---

### Task 4: Gate in-level Legend replacement and expose `applyLegendOverrides`

Add a Legend branch to the shared `forEachLevelLocation` (keep vanilla unless legend randomization on AND id valid), add Legend to the art pre-pass type list in `assignedRecordNames`, and add the public `applyLegendOverrides` apply pass.

**Files:**
- Modify: `src/engine/archipelago/ArchipelagoClient.h`
- Modify: `src/engine/archipelago/ArchipelagoClient.cpp`
- Test: `tests/engine/archipelago/ArchipelagoClientTests.cpp`

- [ ] **Step 1: Write the failing tests.** Add a Legend apply helper beside the existing `runRunestones` helper (in the same anonymous namespace, using the same `Applied` struct). Then add gating tests that follow the runestone tests. `1077` is the Cemetary legend; its local `ItemInstance` id is `441` and its level is `LEVELG3` (from `ArchipelagoLocations.inc`).
  ```cpp
  // place next to runRunestones(...)
  std::vector<Applied> runLegends(ArchipelagoClient& client, std::string_view level = "LEVELG3") {
      std::vector<Applied> calls;
      client.applyLegendOverrides(level, [&](int64_t instanceId, const ItemMapping& item) {
          calls.push_back({instanceId, item});
          return true;
      });
      return calls;
  }
  ```
  ```cpp
  TEST_CASE("legends stay vanilla unless randomized and listed", "[archipelago][legend]") {
      ArchipelagoClient client;
      startSeed(client);
      client.cacheAssignmentForTest(1077, "Apple");

      // Not randomized, not listed -> vanilla.
      CHECK(runLegends(client).empty());

      // Listed but randomization still off -> vanilla.
      ArchipelagoClient::ingestValidLocationsForTest("[1077]");
      CHECK(runLegends(client).empty());

      // Randomization on but not listed -> vanilla.
      ArchipelagoClient::ingestValidLocationsForTest("[2]");
      CHECK(client.ingestSlotOptionForTest("legend_randomization", "1"));
      CHECK(runLegends(client).empty());
  }

  TEST_CASE("legends are replaced when randomized and listed", "[archipelago][legend]") {
      ArchipelagoClient client;
      startSeed(client);
      CHECK(client.ingestSlotOptionForTest("legend_randomization", "1"));
      ArchipelagoClient::ingestValidLocationsForTest("[1077]");
      client.cacheAssignmentForTest(1077, "Apple");

      const auto calls = runLegends(client);
      REQUIRE(calls.size() == 1);
      CHECK(calls[0].instanceId == 441);          // the Cemetary legend's ItemInstance id
      CHECK(calls[0].item.recordName == "APPLE");
      CHECK(runLegends(client, "levelg3").size() == 1); // level match ignores case
  }

  TEST_CASE("assignedRecordNames lists valid legend records when randomized",
            "[archipelago][legend]") {
      ArchipelagoClient client;
      startSeed(client);
      CHECK(client.ingestSlotOptionForTest("legend_randomization", "1"));
      ArchipelagoClient::ingestValidLocationsForTest("[1077]");
      client.cacheAssignmentForTest(1077, "Apple");
      const std::vector<std::string> expected{"APPLE"};
      CHECK(client.assignedRecordNames("LEVELG3") == expected);
  }
  ```

- [ ] **Step 2: Run the tests to verify they fail** (no `applyLegendOverrides` yet — expect a compile error):
  ```powershell
  $o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
  $o | Select-String -Pattern "error|FAILED" | Select-Object -First 30; "exit=$LASTEXITCODE"
  ```
  Expect unresolved `applyLegendOverrides`.

- [ ] **Step 3: Declare `applyLegendOverrides`.** In `ArchipelagoClient.h`, directly after the `applyGargoyleKeyOverrides` declaration:
  ```cpp
    /**
     * Like applyGargoyleKeyOverrides, for the standing legend items of levelName. Resolves a
     * location only when legend randomization is on and the seed reported the location as valid;
     * any other stays vanilla. Calls applyOne with the legend item's ItemInstance id and the item
     * to put there.
     */
    void applyLegendOverrides(std::string_view levelName, const ChestOverrideFn& applyOne);
  ```

- [ ] **Step 4: Implement `applyLegendOverrides`.** In `ArchipelagoClient.cpp`, directly after `applyGargoyleKeyOverrides`:
  ```cpp
  void ArchipelagoClient::applyLegendOverrides(std::string_view levelName,
                                               const ChestOverrideFn& applyOne) {
      applyOverrides(levelName, kLocationTypeLegend, "Legend", applyOne);
  }
  ```

- [ ] **Step 5: Add the Legend gating branch to `forEachLevelLocation`.** Directly after the existing gargoyle-key branch, add the parallel legend branch:
  ```cpp
          if (type == kLocationTypeLegend &&
              (!m_legendRandomization.load() || !isValidLocation(location.archipelagoId))) {
              if (logSkips) {
                  log::trace("Archipelago: {} kept vanilla (legend not randomized)", name);
              }
              visit(name, location, nullptr);
              continue;
          }
  ```

- [ ] **Step 6: Add Legend to the art pre-pass.** In `assignedRecordNames`, add `kLocationTypeLegend` to the type list it loops over:
  ```cpp
      for (const int32_t type :
           {kLocationTypeChest, kLocationTypeRunestone, kLocationTypeGargoyleKey,
            kLocationTypeLegend}) {
  ```

- [ ] **Step 7: Run the tests to verify they pass.**
  ```powershell
  $o = & build\windows-ninja-debug\bin\tests.exe "[archipelago]" 2>&1
  "exit=$LASTEXITCODE"; $o | Select-String "test cases:|failed|All tests passed"
  ```
  Expect `All tests passed` + `exit=0`.

- [ ] **Step 8: Format changed lines** (per-file `--lines` loop).

- [ ] **Step 9: Commit.**
  ```powershell
  git add src/engine/archipelago/ArchipelagoClient.h src/engine/archipelago/ArchipelagoClient.cpp tests/engine/archipelago/ArchipelagoClientTests.cpp
  git commit -m "feat(archipelago): gate and expose in-level legend item replacement"
  ```

---

### Task 5: Update the client log strings that enumerate swappable types

Keep logs accurate now that Legend joins chests, runestones, and gargoyle keys.

**Files:**
- Modify: `src/engine/archipelago/ArchipelagoClient.cpp`

- [ ] **Step 1: Update the scout-request log.** In `requestChestLocationScouts()`, change the success log to include legends, e.g.:
  ```cpp
          log::info("Archipelago: Requested scouts for {} chest, runestone, gargoyle key and "
                    "legend locations",
                    locationIds.size());
  ```

- [ ] **Step 2: Update the "no valid locations" warning.** In `pollScouts()`, change the warning text to include legends:
  ```cpp
          log::warn("Archipelago: Seed reported no valid chest, runestone, gargoyle key or legend "
                    "locations (slot data '{}'); items stay vanilla",
                    kValidLocationsKey);
  ```

- [ ] **Step 3: Build and run the tag** (log-only change; confirm nothing regressed):
  ```powershell
  $o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
  $o | Select-String -Pattern "error|FAILED" | Select-Object -First 30; $o | Select-Object -Last 2; "exit=$LASTEXITCODE"
  $o2 = & build\windows-ninja-debug\bin\tests.exe "[archipelago]" 2>&1
  "exit=$LASTEXITCODE"; $o2 | Select-String "test cases:|failed|All tests passed"
  ```

- [ ] **Step 4: Format changed lines** (per-file `--lines` loop).

- [ ] **Step 5: Commit.**
  ```powershell
  git add src/engine/archipelago/ArchipelagoClient.cpp
  git commit -m "chore(archipelago): mention legend locations in scout logs"
  ```

---

### Task 6: Wire Legend replacement into level loading

Add `applyArchipelagoLegends()` and `replaceLegend()` to `LevelWorld`, cloning the gargoyle-key pair, and call it during level load next to the runestone and gargoyle-key passes.

**Files:**
- Modify: `src/game/world/LevelWorld.h`
- Modify: `src/game/world/LevelWorld.cpp`

Note: this layer is validated by real-asset level tests (verification-reference §8). There is no cheap unit seam here, so verify by building and running the `[levelworld]` tag; the client-level behavior is already covered by Tasks 2-4.

- [ ] **Step 1: Declare the methods.** In `LevelWorld.h`, directly after the `replaceGargoyleKey` declaration:
  ```cpp
    /** Points the level's listed, assigned legend items at the Archipelago items placed there.
     * Runs alongside applyArchipelagoRunestones, after the art loads and before pickups bind. */
    void applyArchipelagoLegends();

    /** Points legend item instance @p instance at the record @p recordName (item @p itemName,
     * for the log); false, leaving it vanilla, when that cannot be done. */
    bool replaceLegend(int64_t instance, std::string_view itemName, std::string_view recordName);
  ```

- [ ] **Step 2: Call it during load.** In `LevelWorld.cpp`, directly after the `applyArchipelagoGargoyleKeys();` call in the load sequence:
  ```cpp
      applyArchipelagoLegends();
  ```

- [ ] **Step 3: Implement `applyArchipelagoLegends`.** In `LevelWorld.cpp`, directly after `applyArchipelagoGargoyleKeys()`'s definition, clone it:
  ```cpp
  void LevelWorld::applyArchipelagoLegends() {
      auto* const client = archipelago::ArchipelagoClient::current();
      if (m_archipelagoBase < 0 || client == nullptr) {
          return;
      }
      client->applyLegendOverrides(
          m_ref.directoryName(), [&](int64_t instance, const archipelago::ItemMapping& item) {
              // A Time Bomb cannot lie on the floor: a Rotten Apple stands in for it.
              const std::string_view recordName =
                  item.recordName == "TIMEBOMB" ? "GAPPLE" : std::string_view{item.recordName};
              return replaceLegend(instance, item.name, recordName);
          });
  }
  ```

- [ ] **Step 4: Implement `replaceLegend`.** Directly after `replaceGargoyleKey`'s definition, clone it, changing only the subtype guard and the log nouns:
  ```cpp
  bool LevelWorld::replaceLegend(int64_t instance, std::string_view itemName,
                                 std::string_view recordName) {
      const auto& instances = m_layout.itemInstances();
      const auto& infos = m_layout.itemInfos();
      if (instance < 0 || static_cast<usize>(instance) >= instances.size()) {
          return false;
      }
      const s32 vanilla = instances[static_cast<usize>(instance)].info;
      if (vanilla < 0 || static_cast<usize>(vanilla) >= infos.size() ||
          infos[static_cast<usize>(vanilla)].type != ItemInfo::kPowerup ||
          infos[static_cast<usize>(vanilla)].subtype != ItemInfo::kLegend) {
          log::warn("Level: instance {} is not a legend item; it stays vanilla", instance);
          return false;
      }
      const s32 record = archipelagoRecord(recordName);
      if (record < 0 || !archipelagoArtReachable(recordName)) {
          log::warn("Level: legend item {} stays vanilla; {} is unavailable", instance, recordName);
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
                    : std::format("{} legend item {}", m_ref.directoryName(), instance),
                vanillaName, itemName, recordName);
      return true;
  }
  ```
  IMPORTANT: open `replaceGargoyleKey` in `LevelWorld.cpp` and copy its body exactly, changing only: the subtype check to `ItemInfo::kLegend`, the two warning nouns to "legend item", and the fallback log noun to "legend item". Do not let the clone drift from the live source.

- [ ] **Step 5: Build the tests target** (capture/filter/exit; `timeout` ≥ 600000 ms):
  ```powershell
  $o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
  $o | Select-String -Pattern "error|FAILED" | Select-Object -First 30; $o | Select-Object -Last 2; "exit=$LASTEXITCODE"
  ```
  Confirm `exit=0`.

- [ ] **Step 6: Run the level-world and archipelago tags** (real-asset tests may take ~2 min; set `timeout` ≥ 300000 ms; verification-reference §6, §8). Catch2 may report skips when assets are absent — that is fine, but the summary must say `All tests passed`, not `failed`:
  ```powershell
  $o = & build\windows-ninja-debug\bin\tests.exe "[levelworld]" 2>&1
  "exit=$LASTEXITCODE"; $o | Select-String "test cases:|failed|All tests passed"
  $o2 = & build\windows-ninja-debug\bin\tests.exe "[archipelago]" 2>&1
  "exit=$LASTEXITCODE"; $o2 | Select-String "test cases:|failed|All tests passed"
  ```

- [ ] **Step 7: Format changed lines** (per-file `--lines` loop).

- [ ] **Step 8: Commit.**
  ```powershell
  git add src/game/world/LevelWorld.h src/game/world/LevelWorld.cpp
  git commit -m "feat(archipelago): replace legend items in level when randomized"
  ```

---

### Task 7: Final verification

**Files:** none (verification only)

- [ ] **Step 1: Full archipelago + legend suite.** Confirm no regressions across the client tests:
  ```powershell
  $o = & build\windows-ninja-debug\bin\tests.exe "[archipelago]" 2>&1
  "exit=$LASTEXITCODE"; $o | Select-String "test cases:|failed|All tests passed"
  ```
  Expect `All tests passed` + `exit=0`.

- [ ] **Step 2: Confirm the one known failure (if a broad run is used) is pre-existing.** If you run anything beyond the `[archipelago]`/`[levelworld]` tags and see a single failure in `PlaySceneLocalRewindTests.cpp:109` (`level := "G2"`, SIGSEGV), it is the documented pre-existing crash, not this change (verification-reference "Known pre-existing test failure"). Any other failure is yours — fix it.

- [ ] **Step 3: Lint (optional, matches the pre-push hook).** Set the clang-tidy path and run the quick profile (verification-reference "Lint"):
  ```powershell
  $env:CLANG_TIDY = "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\Llvm\x64\bin\clang-tidy.exe"
  python scripts/lint.py --changed origin/main --quick --profile fast
  ```

- [ ] **Step 4: Confirm scope.** Grep the diff to prove the future-story boundary holds: no new item-grant or location-check logic was added for legends. The only new behavior is choosing/showing the replacement item. (`git diff feat/archipelago -- src` and read it.)

---

## Self-Review

**Spec coverage:**
- FR-001/FR-002 (read `legend_randomization`, expose state) → Task 2.
- FR-003/FR-005 (gate on on+valid, else vanilla) → Task 3 (scouting) + Task 4 (`forEachLevelLocation` branch).
- FR-004/FR-006 (show assigned item + art; scout eligible ids) → Task 3 (scout), Task 4 (art pre-pass + apply pass), Task 6 (in-level replacement).
- FR-007 (reset per reconnection) → Task 2 Step 11.
- FR-008 (no grant, no check) → not implemented by design; guarded by Task 7 Step 4.
- FR-009 (other types unchanged) → covered by the existing tests re-run in every task plus the additive-only branches.
- AC-001..AC-006 → Tasks 2-4 and 6 tests. AC-007 → Task 7 Step 4.

**Placeholder scan:** No TBD/TODO; every code step shows the exact code. The two "copy the live gargoyle source verbatim" notes (Task 4 Step 1 helper, Task 6 Step 4) are guards against drift, not placeholders — the surrounding code to clone is fully specified.

**Type/name consistency:** `kLegendRandomizationKey` / `m_legendRandomization` / `legendRandomization()` / `onLegendOption` / `applyLegendOverrides` / `applyArchipelagoLegends` / `replaceLegend` / `kLocationTypeLegend` (already exists in the header) / `ItemInfo::kLegend` are used consistently across all tasks. The test helper is `runLegends` throughout.

**Open items:** `parseBoolOption` in Task 2 Step 8 is a placeholder name for whatever boolean-parse expression `onGargoyleKeyOption` already uses; the step directs copying that function's exact parse so the two handlers stay identical.

---

## Execution Handoff

Plan complete and saved to `Doc/11-3-2026_archipelago-legend-item-randomization/2026-11-3-archipelago-legend-item-randomization-plan.md`. Two execution options:

1. **Subagent-Driven (recommended)** — a fresh subagent per task with a two-stage review between tasks.
2. **Inline Execution** — execute tasks in this session with checkpoints for review.

Which approach?
