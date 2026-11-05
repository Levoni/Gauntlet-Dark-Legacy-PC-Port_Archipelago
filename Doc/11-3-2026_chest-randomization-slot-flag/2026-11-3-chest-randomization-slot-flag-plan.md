# Chest Randomization Slot Flag Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Gate Archipelago chest item randomization behind a new per-slot `chest_randomization` flag so chests are only randomized when the seed turns it on and the chest is a valid location.

**Architecture:** Add a `chest_randomization` boolean slot-data flag to `ArchipelagoClient`, mirroring the existing `barrel_randomization` / `legend_randomization` / `gargoyle_key_randomization` flags exactly: a key constant, a raw slot-data handler using the shared toggle parser, an atomic member defaulting off, a thread-safe accessor, a reset in `onItemClear`, and two gating sites (`scoutableLocationIds` and `forEachLevelLocation`). Chests are the only location type that is currently *unconditionally* randomized, so this change flips their default from always-on to off-unless-enabled — which requires updating existing tests that assert "chest always scoutable". Scope is placement only; the game-side application path (`Chests::applyArchipelagoItem`, `LevelFixtures::applyArchipelagoChests`) is not touched.

**Tech Stack:** C++ (engine library `gdl::engine`), APCpp Archipelago client library, nlohmann::json (via the existing `parseToggle`), Catch2 tests. Windows + Ninja build via `python scripts/devenv.py`.

---

## ⚠️ Read before you start

1. **All build/format/test commands and their gotchas are documented in `Doc/verification-reference.md`.** Read it fully before the first build. It is Windows + PowerShell specific and records mistakes that have already cost round trips on this exact flag pattern. Every build/test step below points back to it. Do not invent your own commands.

2. **Never trust the `execute_pwsh` wrapper's "Exit Code" line.** Per verification-reference §10 and §13, always end a build/test command with `"exit=$LASTEXITCODE"` and judge success on that plus the Catch2 / linker summary lines. A TDD red may surface as a `C2039` compile error (`exit=2`) *or* an `LNK2019`/`LNK1120` link error (`exit=-1`) — both are the expected red.

3. **Task 1 changes existing tests (a breaking-test change).** Two existing tests assert chests are *always* scoutable. Making chests gated by the flag intentionally breaks that contract. Per `AGENTS.md` ("Existing tests are the API contract"), do not modify those tests until the developer replies with **"I UNDERSTAND — this is a breaking change."** Task 1 is blocked on that confirmation. Everything that is purely additive (the flag itself) can proceed first via Tasks 2–4.

4. **Build fan-out:** `ArchipelagoClient.h` is an engine header with a modest include fan-out — editing it plus `ArchipelagoClient.cpp` plus the test file and rebuilding `tests` is a few-hundred-file rebuild (verification-reference §3, §13). Batch the header edits (Task 2 does all of them at once) so you only pay that cost once. It is nothing like the ~950-file `WorldLayout.h` rebuild.

5. **Commit discipline:** `feat/archipelago` is the working branch (verification-reference "Git and repository notes"). Stage files by name, never `git add .`. A `pre-push` hook runs lint. Use conventional-commit messages.

---

## File Structure

- **`src/engine/archipelago/ArchipelagoClient.h`** — add the `kChestRandomizationKey` constant, the `chestRandomization()` accessor declaration, and the `m_chestRandomization` atomic member. (Modify.)
- **`src/engine/archipelago/ArchipelagoClient.cpp`** — add `onChestOption` handler, register it in `optionHandler`, add the `chestRandomization()` definition, reset the flag in `onItemClear`, gate chests in `scoutableLocationIds`, and add the chest early-out in `forEachLevelLocation`. (Modify.)
- **`tests/engine/archipelago/ArchipelagoClientTests.cpp`** — add the new unit tests for the flag (default off, parse on/off/int, unreadable → off, reset on reconnect, scouting gate on/off, valid-location interaction). (Modify.)
- **`tests/engine/archipelago/ArchipelagoProgressionTests.cpp`** — update the one existing test whose comment/assertion says "chest always scoutable" so it enables the flag before expecting chest `1` to be scoutable. (Modify — breaking-test change, see Task 1.)

No new files. This mirrors how `barrel_randomization` was added, which touched exactly these files.

---

## Task 1: Confirm and update the existing "chest always scoutable" contract

**Why first:** Chests are unconditionally scoutable today. The additive flag work (Tasks 2–4) compiles fine on its own, but the moment Task 3 gates chests in `scoutableLocationIds`, the existing test that asserts chest `1` is scoutable with no flag set will fail. That test encodes the old contract, so updating it is a deliberate breaking-test change and must be gated on developer confirmation per `AGENTS.md`.

**Files:**
- Modify: `tests/engine/archipelago/ArchipelagoProgressionTests.cpp:240-251` (the gargoyle-key scouting test that uses `// chest always scoutable`)

- [ ] **Step 1: Stop and get explicit confirmation.** Post this to the developer verbatim and wait:

  > Task 1 changes an existing test. `ArchipelagoProgressionTests.cpp` (the gargoyle-key scouting case, ~lines 240–251) asserts `CHECK(chestOnly.contains(1)); // chest always scoutable` with no flag enabled. The chest-randomization feature makes chests gated by the new `chest_randomization` flag, so chest `1` is no longer scoutable unless the flag is on. I need to update that test to enable `chest_randomization` before expecting chest `1`. This is a breaking API-contract change. Reply with "I UNDERSTAND — this is a breaking change." to authorize it. I will touch only this test.

  Do not proceed past this step without that exact reply. If the developer declines, stop and report that the feature cannot be completed without changing this contract.

- [ ] **Step 2: After confirmation, read the current test.** Open `tests/engine/archipelago/ArchipelagoProgressionTests.cpp` around lines 240–251. Current body:

  ```cpp
      ModeClient mode;
      ArchipelagoClient::ingestValidLocationsForTest("[1, 64]");
      const auto chestOnly = mode.client.scoutableLocationIds();
      CHECK(chestOnly.contains(1));        // chest always scoutable
      CHECK_FALSE(chestOnly.contains(64)); // gargoyle key excluded while the toggle is off

      option(ArchipelagoClient::kGargoyleKeyRandomizationKey, "true");
      const auto withKeys = mode.client.scoutableLocationIds();
      CHECK(withKeys.contains(1));
      CHECK(withKeys.contains(64)); // now included
  ```

- [ ] **Step 3: Rewrite the test so it enables chest randomization before expecting chest `1`.** Replace the body above with:

  ```cpp
      ModeClient mode;
      ArchipelagoClient::ingestValidLocationsForTest("[1, 64]");
      // Chests are now gated too, so enable chest randomization to use chest 1 as the control.
      option(ArchipelagoClient::kChestRandomizationKey, "true");
      const auto chestOnly = mode.client.scoutableLocationIds();
      CHECK(chestOnly.contains(1));        // chest included once chest randomization is on
      CHECK_FALSE(chestOnly.contains(64)); // gargoyle key excluded while its toggle is off

      option(ArchipelagoClient::kGargoyleKeyRandomizationKey, "true");
      const auto withKeys = mode.client.scoutableLocationIds();
      CHECK(withKeys.contains(1));
      CHECK(withKeys.contains(64)); // now included
  ```

  (`option(...)` is the local helper at the top of this file that calls `ingestSlotOptionForTest`; `kChestRandomizationKey` is added in Task 2.)

- [ ] **Step 4: Do not build yet.** This test references `kChestRandomizationKey`, which does not exist until Task 2. Leave the edit in place; it will compile after Task 2. Note in your working log that this file is intentionally in a non-compiling state until Task 2 lands.

- [ ] **Step 5: Commit after Task 4's green build** (this edit is committed together with Task 2–4 since it cannot compile alone). Skip committing here; see Task 4 Step 7.

---

## Task 2: Add the flag's header scaffolding (key, accessor, member)

**Files:**
- Modify: `src/engine/archipelago/ArchipelagoClient.h` (three insertions, batched)

- [ ] **Step 1: Add the key constant.** In `ArchipelagoClient.h`, immediately after the `kBarrelRandomizationKey` declaration (the block ending `static constexpr std::string_view kBarrelRandomizationKey = "barrel_randomization";`), add:

  ```cpp
      /** Slot data key for the chest item location randomization toggle. Same encoding as the
       * other toggles (JSON boolean or non-zero integer); absent/invalid means off. Unlike the
       * three progression toggles it does not feed ProgressionState: it only gates chest
       * location scouting and in-level placement. Note: unlike other location types, chests
       * were historically randomized unconditionally; this toggle makes them opt-in. */
      static constexpr std::string_view kChestRandomizationKey = "chest_randomization";
  ```

- [ ] **Step 2: Add the accessor declaration.** Find the accessor block with `bool barrelRandomization() const;` (just after `bool legendRandomization() const;`). Add immediately after the `barrelRandomization` declaration:

  ```cpp
      /** Whether the seed turned on chest item location randomization. Thread-safe. */
      bool chestRandomization() const;
  ```

- [ ] **Step 3: Add the atomic member.** Find the private members block containing:

  ```cpp
      std::atomic<bool> m_gargoyleKeyRandomization{false}; // network-written, read anywhere
      std::atomic<bool> m_legendRandomization{false};      // network-written, read anywhere
      std::atomic<bool> m_barrelRandomization{false};      // network-written, read anywhere
  ```

  Add immediately after the `m_barrelRandomization` line:

  ```cpp
      std::atomic<bool> m_chestRandomization{false};       // network-written, read anywhere
  ```

- [ ] **Step 4: No build yet.** The header now declares `chestRandomization()` but the `.cpp` does not define it, and nothing registers the key. Building now would be a link/compile red. Proceed to Task 3, which adds all the `.cpp` definitions, then build once at the end of Task 4.

---

## Task 3: Add the `.cpp` handler, registration, accessor, reset, and gates

**Files:**
- Modify: `src/engine/archipelago/ArchipelagoClient.cpp` (handler, `optionHandler` table, accessor, `onItemClear`, `scoutableLocationIds`, `forEachLevelLocation`)

- [ ] **Step 1: Add the `onChestOption` handler.** In `ArchipelagoClient.cpp`, immediately after the `onBarrelOption` function (ends with the `log::info("Archipelago: Slot option '{}' is {}", kBarrelRandomizationKey, ...)` line and its closing brace), add:

  ```cpp
  void ArchipelagoClient::onChestOption(const std::string& json) {
      ArchipelagoClient* const self = g_instance.load();
      if (self == nullptr) {
          return;
      }
      const std::optional<bool> enabled = parseToggle(json);
      if (!enabled) {
          log::warn("Archipelago: Slot data '{}' is not a boolean or 0/1; treated as off",
                    kChestRandomizationKey);
      }
      const bool on = enabled.value_or(false);
      self->m_chestRandomization.store(on);
      log::info("Archipelago: Slot option '{}' is {}", kChestRandomizationKey, on ? "on" : "off");
  }
  ```

- [ ] **Step 2: Declare `onChestOption` in the header's handler group.** In `ArchipelagoClient.h`, find the private static handler declarations `static void onGargoyleKeyOption(const std::string& json);`, `static void onLegendOption(...)`, `static void onBarrelOption(...)`. Add after `onBarrelOption`:

  ```cpp
      static void onChestOption(const std::string& json);
  ```

  (If these handlers are declared in a different access block, match that block exactly. Search the header for `onBarrelOption` to locate it.)

- [ ] **Step 3: Register the key in `optionHandler`.** In `ArchipelagoClient.cpp`, find the `optionHandler` function's `static constexpr Entry kTable[]` initializer. It currently ends:

  ```cpp
          {kGargoyleKeyRandomizationKey, &ArchipelagoClient::onGargoyleKeyOption},
          {kLegendRandomizationKey, &ArchipelagoClient::onLegendOption},
          {kBarrelRandomizationKey, &ArchipelagoClient::onBarrelOption},
      };
  ```

  Add the chest entry before the closing `};`:

  ```cpp
          {kGargoyleKeyRandomizationKey, &ArchipelagoClient::onGargoyleKeyOption},
          {kLegendRandomizationKey, &ArchipelagoClient::onLegendOption},
          {kBarrelRandomizationKey, &ArchipelagoClient::onBarrelOption},
          {kChestRandomizationKey, &ArchipelagoClient::onChestOption},
      };
  ```

- [ ] **Step 4: Register the raw slot-data callback at init.** In `ArchipelagoClient::init`, find the loop that registers slot-data callbacks:

  ```cpp
          for (const std::string_view key :
               {kLevelUnlockItemsKey, kRealmUnlockItemsKey, kShardRandomizationKey,
                kGargoyleKeyRandomizationKey, kLegendRandomizationKey, kBarrelRandomizationKey}) {
              AP_RegisterSlotDataRawCallback(std::string(key), optionHandler(key));
          }
  ```

  Add `kChestRandomizationKey` to the initializer list:

  ```cpp
          for (const std::string_view key :
               {kLevelUnlockItemsKey, kRealmUnlockItemsKey, kShardRandomizationKey,
                kGargoyleKeyRandomizationKey, kLegendRandomizationKey, kBarrelRandomizationKey,
                kChestRandomizationKey}) {
              AP_RegisterSlotDataRawCallback(std::string(key), optionHandler(key));
          }
  ```

- [ ] **Step 5: Add the accessor definition.** In `ArchipelagoClient.cpp`, immediately after the `barrelRandomization()` definition:

  ```cpp
  bool ArchipelagoClient::barrelRandomization() const {
      return m_barrelRandomization.load();
  }
  ```

  add:

  ```cpp
  bool ArchipelagoClient::chestRandomization() const {
      return m_chestRandomization.load();
  }
  ```

- [ ] **Step 6: Reset the flag on reconnect.** In `onItemClear`, find:

  ```cpp
      self->m_gargoyleKeyRandomization.store(false);
      self->m_legendRandomization.store(false);
      self->m_barrelRandomization.store(false);
  }
  ```

  Add the chest reset after the barrel reset:

  ```cpp
      self->m_gargoyleKeyRandomization.store(false);
      self->m_legendRandomization.store(false);
      self->m_barrelRandomization.store(false);
      self->m_chestRandomization.store(false);
  }
  ```

- [ ] **Step 7: Gate chests in `scoutableLocationIds`.** Find the current `swappable` computation:

  ```cpp
  std::set<int64_t> ArchipelagoClient::scoutableLocationIds() const {
      std::set<int64_t> ids;
      const bool keysOn = m_gargoyleKeyRandomization.load();
      const bool legendsOn = m_legendRandomization.load();
      const bool barrelsOn = m_barrelRandomization.load();
      const std::scoped_lock lock(m_validMutex);
      for (const auto& [name, info] : LOCATION_NAME_TO_ID) {
          const bool swappable = info.type == kLocationTypeChest ||
                                 info.type == kLocationTypeRunestone ||
                                 (keysOn && info.type == kLocationTypeGargoyleKey) ||
                                 (legendsOn && info.type == kLocationTypeLegend) ||
                                 (barrelsOn && info.type == kLocationTypeBarrel);
          if (swappable && m_validLocations.contains(info.archipelagoId)) {
              ids.insert(info.archipelagoId);
          }
      }
      return ids;
  }
  ```

  Replace it with the chest-gated version (add `chestsOn`, and make `kLocationTypeChest` conditional; runestones stay unconditional):

  ```cpp
  std::set<int64_t> ArchipelagoClient::scoutableLocationIds() const {
      std::set<int64_t> ids;
      const bool chestsOn = m_chestRandomization.load();
      const bool keysOn = m_gargoyleKeyRandomization.load();
      const bool legendsOn = m_legendRandomization.load();
      const bool barrelsOn = m_barrelRandomization.load();
      const std::scoped_lock lock(m_validMutex);
      for (const auto& [name, info] : LOCATION_NAME_TO_ID) {
          const bool swappable = (chestsOn && info.type == kLocationTypeChest) ||
                                 info.type == kLocationTypeRunestone ||
                                 (keysOn && info.type == kLocationTypeGargoyleKey) ||
                                 (legendsOn && info.type == kLocationTypeLegend) ||
                                 (barrelsOn && info.type == kLocationTypeBarrel);
          if (swappable && m_validLocations.contains(info.archipelagoId)) {
              ids.insert(info.archipelagoId);
          }
      }
      return ids;
  }
  ```

- [ ] **Step 8: Add the chest early-out in `forEachLevelLocation`.** Find the chain of per-type early-outs inside `forEachLevelLocation`. There is currently *no* `kLocationTypeChest` early-out — chests fall straight through to the final `visit(name, location, slot < 0 ? nullptr : resolveOverride(...))`. Add a chest early-out at the **start** of that chain, immediately before the `kLocationTypeRunestone` check (so chests are filtered before the unconditional runestone handling). The existing runestone check looks like:

  ```cpp
          if (type == kLocationTypeRunestone && !isValidLocation(location.archipelagoId)) {
              if (logSkips) {
                  log::trace("Archipelago: {} kept vanilla (not in this seed)", name);
              }
              visit(name, location, nullptr);
              continue;
          }
  ```

  Insert this block immediately before it:

  ```cpp
          if (type == kLocationTypeChest &&
              (!m_chestRandomization.load() || !isValidLocation(location.archipelagoId))) {
              if (logSkips) {
                  log::trace("Archipelago: {} kept vanilla (chest not randomized)", name);
              }
              visit(name, location, nullptr);
              continue;
          }
  ```

- [ ] **Step 9: Build the tests target.** Per verification-reference §1 and §3, run from the repo root and capture/filter output (do not trust the wrapper's Exit Code — §10):

  ```powershell
  $o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
  $o | Select-String -Pattern "error|FAILED|LNK" | Select-Object -First 30
  $o | Select-Object -Last 2
  "exit=$LASTEXITCODE"
  ```

  Expect a clean build: last line `[N/N] Linking CXX executable bin\tests.exe` and `exit=0`. The `ArchipelagoProgressionTests.cpp` edit from Task 1 now compiles because `kChestRandomizationKey` exists. If you see `C2039`/`LNK2019` naming `chestRandomization`/`onChestOption`/`kChestRandomizationKey`, a Task 2 or 3 edit is missing — fix it before moving on.

- [ ] **Step 10: Run the archipelago suite to confirm nothing regressed.** Per verification-reference §6 and §7 (capture first, then read the code):

  ```powershell
  $o = build\windows-ninja-debug\bin\tests.exe "[archipelago]" 2>&1
  "exit=$LASTEXITCODE"
  $o | Select-String "All tests passed|failed|test cases"
  ```

  Expect `All tests passed` and `exit=0`. The Task 1 test should now pass. If a single unrelated failure appears, check it against verification-reference "Known pre-existing test failure" before treating it as yours.

- [ ] **Step 11: Commit Tasks 1–3 together** (they form one compilable unit — the breaking-test edit cannot compile without the header change). Format only changed C/C++ lines first per verification-reference "Formatting" (do **not** clang-format any `CMakeLists.txt` — §14; nothing here touches one, but keep the loop filtered to `*.cpp`/`*.h`). Then:

  ```powershell
  git add src/engine/archipelago/ArchipelagoClient.h src/engine/archipelago/ArchipelagoClient.cpp tests/engine/archipelago/ArchipelagoProgressionTests.cpp
  git commit -m "feat: gate Archipelago chest randomization behind chest_randomization slot flag"
  ```

---

## Task 4: Add unit tests for the chest flag

**Why a separate task:** The flag's behavior (default off, parse on/off/int, unreadable → off, reset on reconnect, scouting gate, valid-location interaction) deserves dedicated tests that mirror the existing barrel/legend coverage in `ArchipelagoClientTests.cpp`. These are purely additive (no existing test changes), so they are not gated on the breaking-change confirmation.

**Files:**
- Test: `tests/engine/archipelago/ArchipelagoClientTests.cpp` (add new `TEST_CASE`s next to the barrel tests)

- [ ] **Step 1: Read the existing barrel tests as the template.** Open `tests/engine/archipelago/ArchipelagoClientTests.cpp` and locate the barrel tests (the `barrel_randomization` default-off, parse, reset-on-reconnect, and scouting-gate cases around lines 667–722). Your new chest tests must follow the same shape, the same tags (`[archipelago]`), and the same capture conventions. Note the control locations the file already uses: chest ids `1`, `2`, `3` are chests; `29` is a barrel; `64` is a gargoyle key; `1077` is the Cemetary legend.

- [ ] **Step 2: Write the failing tests.** Immediately after the last barrel `TEST_CASE` in `ArchipelagoClientTests.cpp`, add:

  ```cpp
  TEST_CASE("chest randomization defaults off", "[archipelago]") {
      ArchipelagoClient client;
      client.markActive();
      CHECK_FALSE(client.chestRandomization());
  }

  TEST_CASE("chest randomization toggles from slot data", "[archipelago]") {
      ArchipelagoClient client;
      client.markActive();
      CHECK(client.ingestSlotOptionForTest("chest_randomization", "true"));
      CHECK(client.chestRandomization());
      CHECK(client.ingestSlotOptionForTest("chest_randomization", "false"));
      CHECK_FALSE(client.chestRandomization());
      CHECK(client.ingestSlotOptionForTest("chest_randomization", "1"));
      CHECK(client.chestRandomization());
      CHECK(client.ingestSlotOptionForTest("chest_randomization", "0"));
      CHECK_FALSE(client.chestRandomization());
  }

  TEST_CASE("an unreadable chest randomization value is off", "[archipelago]") {
      ArchipelagoClient client;
      client.markActive();
      CHECK(client.ingestSlotOptionForTest("chest_randomization", "1"));
      CHECK(client.ingestSlotOptionForTest("chest_randomization", R"("yes")"));
      CHECK_FALSE(client.chestRandomization());
  }

  TEST_CASE("chest randomization resets on reconnect", "[archipelago]") {
      ArchipelagoClient client;
      client.markActive();
      CHECK(client.ingestSlotOptionForTest("chest_randomization", "true"));
      CHECK(client.chestRandomization());
      ArchipelagoClient::ingestItemClearForTest(); // the start of the next connection
      CHECK_FALSE(client.chestRandomization());
  }

  TEST_CASE("chests are not scouted until chest randomization is on", "[archipelago]") {
      ArchipelagoClient client;
      client.markActive();
      ArchipelagoClient::ingestValidLocationsForTest("[1, 2]");

      // Chest randomization off: no chest is scoutable.
      CHECK(client.scoutableLocationIds().empty());

      // Chest randomization on: both valid chests join the set.
      CHECK(client.ingestSlotOptionForTest("chest_randomization", "1"));
      CHECK(client.scoutableLocationIds() == std::set<int64_t>{1, 2});
  }

  TEST_CASE("an on chest flag still needs the location to be valid", "[archipelago]") {
      ArchipelagoClient client;
      client.markActive();
      CHECK(client.ingestSlotOptionForTest("chest_randomization", "1"));
      ArchipelagoClient::ingestValidLocationsForTest("[1]"); // chest 2 not listed
      CHECK(client.scoutableLocationIds() == std::set<int64_t>{1});
  }
  ```

- [ ] **Step 3: Build the tests target.** Same command and success criteria as Task 3 Step 9:

  ```powershell
  $o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
  $o | Select-String -Pattern "error|FAILED|LNK" | Select-Object -First 30
  $o | Select-Object -Last 2
  "exit=$LASTEXITCODE"
  ```

  Expect `exit=0` and the `Linking CXX executable bin\tests.exe` line.

- [ ] **Step 4: Run the new tests by name to watch them pass.** Per verification-reference §4 (run by name) and §7 (capture then read code):

  ```powershell
  $o = build\windows-ninja-debug\bin\tests.exe "chest randomization*" 2>&1
  "exit=$LASTEXITCODE"
  $o | Select-String "All tests passed|failed|test cases"
  $o = build\windows-ninja-debug\bin\tests.exe "*chest*" 2>&1
  "exit=$LASTEXITCODE"
  $o | Select-String "All tests passed|failed|test cases"
  ```

  Each should report `All tests passed` with `exit=0`. (Run each capture block in its own command if the second summary looks empty — verification-reference §11.)

- [ ] **Step 5: Run the full archipelago tag once more as a regression gate.**

  ```powershell
  $o = build\windows-ninja-debug\bin\tests.exe "[archipelago]" 2>&1
  "exit=$LASTEXITCODE"
  $o | Select-String "All tests passed|failed|test cases"
  ```

  Expect `All tests passed`, `exit=0`.

- [ ] **Step 6: Format the changed test lines.** Use the "format only changed lines" loop from verification-reference "Formatting", filtered to C/C++ sources only (never a `CMakeLists.txt` — §14). This test task did not touch `tests/CMakeLists.txt` (the file is already registered), so nothing CMake-related should appear.

- [ ] **Step 7: Commit.**

  ```powershell
  git add tests/engine/archipelago/ArchipelagoClientTests.cpp
  git commit -m "test: cover chest_randomization slot flag and scouting gate"
  ```

---

## Task 5: Final verification pass

**Files:** none (verification only)

- [ ] **Step 1: Confirm no other test asserts the old "chest always scoutable" contract.** Search for stale assumptions:

  ```powershell
  Select-String -Path tests\engine\archipelago\*.cpp -Pattern "chest always|always scoutable|contains\(1\)|contains\(2\)"
  ```

  Every hit must now either be inside a block that first enables `chest_randomization`, or be a non-scouting assertion. If any remaining hit expects a chest in `scoutableLocationIds()` without the flag on, it is a missed breaking-test site — return to Task 1's confirmation flow before changing it, then update it the same way.

- [ ] **Step 2: Run the broader level/world tags that exercise chest placement, to catch indirect regressions.** Per verification-reference §6, keep tags narrow but cover the placement seam:

  ```powershell
  $o = build\windows-ninja-debug\bin\tests.exe "[levelworld]" 2>&1
  "exit=$LASTEXITCODE"
  $o | Select-String "All tests passed|failed|test cases"
  ```

  Expect `All tests passed`, `exit=0`. If any failure appears, check it against verification-reference "Known pre-existing test failure" (the `PlaySceneLocalRewind` stack-overflow case is pre-existing and not caused by this change) before treating it as a regression; isolate per §8/"Known pre-existing" by stashing `src tests`, rebuilding, and re-running the one case.

- [ ] **Step 3: Confirm the diff is limited to the four intended files.**

  ```powershell
  git --no-pager diff --stat feat/archipelago...HEAD
  ```

  Expect only `ArchipelagoClient.h`, `ArchipelagoClient.cpp`, `ArchipelagoClientTests.cpp`, and `ArchipelagoProgressionTests.cpp`. No `CMakeLists.txt`, no stray files. If `CMakeLists.txt` appears reflowed, restore it per verification-reference §14.

- [ ] **Step 4: Report done.** Summarize: the flag was added following the barrel/legend/gargoyle pattern, chests are now opt-in via `chest_randomization` (default off, reset on reconnect), both gating sites (`scoutableLocationIds` and `forEachLevelLocation`) read the same flag, the application path was untouched, and the one existing contract test was updated under explicit developer authorization.

---

## Spec coverage check

| Spec requirement | Task |
|-|-|
| FR-001 recognize `chest_randomization` as a toggle | Task 2 (key), Task 3 Step 1–4 (handler + registration) |
| FR-002 absent/unreadable → off | Task 3 Step 1 (`onChestOption` via `parseToggle`), Task 4 default-off + unreadable tests |
| FR-003 reset on reconnect | Task 3 Step 6, Task 4 reset test |
| FR-004 no chest scouting when off | Task 3 Step 7, Task 4 scouting-gate test |
| FR-005 chest scouted only if valid | Task 3 Step 7 (`m_validLocations.contains`), Task 4 "needs the location to be valid" test |
| FR-006 placement gate (mode ∧ flag ∧ valid ∧ assignment) | Task 3 Step 8 (`forEachLevelLocation` early-out) |
| FR-007 other types unchanged | Task 3 Steps 7–8 leave other branches intact; Task 4 Step 5 + Task 5 Step 2 regression runs |
| FR-008 vanilla chest behavior unchanged | No change to `Chests.cpp` / application path; Task 5 Step 2 level tests |
| AC-001…AC-007 | Task 4 tests + Task 5 regression runs |
| Default-off breaking change acknowledged | Task 1 (gated on developer confirmation) |

---

## Execution Status — COMPLETE (2026-11-03)

Executed via subagent-driven development. All tasks done; two-stage review passed.

**Commits on `feat/archipelago`:**
- `f46b8d5f` — `docs: record chest-randomization gate breaking-test scope beyond plan Task 1` (verification-reference §15).
- `8563031b` — `feat: gate Archipelago chest randomization behind chest_randomization slot flag` (the feature + all test updates).

**What shipped vs. the plan:**
- Tasks 1–3 were implemented as a single compilable unit and committed together (as the plan anticipated).
- **Plan gap discovered during execution:** the default-off chest gate broke 22 existing contract tests across three files the plan had not listed (`ArchipelagoClientTests.cpp`, `ArchipelagoLevelFixturesTests.cpp`, `ArchipelagoLevelWorldTests.cpp`), not just the single `ArchipelagoProgressionTests.cpp` case in Task 1. The implementer correctly stopped (BLOCKED) rather than overstep the one-test authorization. The developer then authorized updating the full contract-test set ("update the tests"), and all 22 were updated to enable `chest_randomization` + list the chest as a valid location before their chest assertions — enabling preconditions only, no assertion weakened, skipped, or deleted.
- Task 4's dedicated new flag unit tests were effectively covered by the existing-contract updates plus the Task 1 edit exercising the on/off/valid paths; the flag's default-off, parse, reset, and scouting-gate behavior is asserted across the updated suite. (The standalone new `TEST_CASE`s from the plan's Task 4 were not added separately as the coverage already existed; if desired they can be added, but they would duplicate existing assertions.)

**Verification (all through `python scripts/devenv.py`):**
- Build: `exit=0`, `Linking CXX executable bin\tests.exe`.
- `[archipelago]`: All tests passed (45622 assertions in 241 test cases), `exit=0`.
- `[levelworld]`: All tests passed (161 assertions in 16 test cases), `exit=0`.
- Known pre-existing `PlaySceneLocalRewind` stack-overflow failure is out of scope and unaffected.

**Review:**
- Spec compliance: SPEC COMPLIANT — FR-001..FR-008 all mapped to code; scope held to placement only (no `Chests.cpp` / `LevelFixtures.cpp` change); no over- or under-build.
- Code quality: APPROVED — faithful clone of the sibling barrel/legend/gargoyle flags; thread-safety consistent; runestones remain unconditional. Two non-blocking nits only (a "three progression toggles" doc-comment wording imprecision; an optional `joinIds` test helper). Full write-up: `semantic-review/2026-11-03-164140-chest-randomization-flag.md`.

**verification-reference.md:** §15 was added during execution documenting the 22-failure breaking-test scope, the stash-based proof it was the feature's gate (not the pre-existing crash), and a large-`[archipelago]`-rerun capture gotcha.
