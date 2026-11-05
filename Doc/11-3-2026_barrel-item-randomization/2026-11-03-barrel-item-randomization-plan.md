# Barrel Item Randomization Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use subagent-driven-development (recommended) or executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** When an Archipelago seed turns `barrel_randomization` on and lists a barrel's location as valid, breaking that eligible item-holding barrel yields the server-assigned item instead of its vanilla contents.

**Architecture:** Mirror the existing gargoyle-key / legend randomization pattern end to end. Add a `barrel_randomization` slot-data toggle and a `barrel` location type into the existing client pipeline (`ArchipelagoClient`), extend scouting, the per-level apply pass, and art-preload to cover barrels, then add a world-side replacement entry point. Unlike runestones/legends (floor instances retargeted in `LevelWorld`), barrels are owned by `Breakables` and bound in `LevelFixtures`, so the replacement method lives on `Breakables` and is driven from `LevelFixtures::applyArchipelagoBarrels` alongside `applyArchipelagoChests`.

**Tech Stack:** C++ (engine + game), Catch2 tests, CMake/Ninja via `scripts/devenv.py`, Windows/PowerShell.

---

## REQUIRED READING BEFORE ANY BUILD/TEST/FORMAT STEP

**Read `Doc/verification-reference.md` in full before running any build, test, or format command.** It documents the exact Windows/PowerShell commands that work in this repo and the mistakes that cost round trips. The critical rules every verification step in this plan depends on:

1. **Never run `cmake`/`ninja`/`cl`/`clang-format` directly.** They are not on PATH. Build only through `python scripts/devenv.py -- <command>`.
2. **Build command:** `python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests`
3. **Test binary path:** `build\windows-ninja-debug\bin\tests.exe` (NOT `build/windows-ninja-debug/tests`).
4. **Never trust the `execute_pwsh` wrapper's "Exit Code" line, and never trust a bare `echo exit=%errorlevel%`.** Always capture output first and print `"exit=$LASTEXITCODE"` as the last statement, then judge success on that PLUS the Catch2 `All tests passed` line (tests) or `Linking CXX executable bin\tests.exe` line (build). See verification-reference.md §3, §7, §10, and the "Gotcha" section.
5. **Build output is noisy** (hundreds of pre-existing `C4099` warnings). Filter with `Select-String -Pattern "error|FAILED"`. See §3.
6. **Use the narrowest test tag** (`[archipelago]`, `[levelworld]`, `[barrel]`). Broad tags load real assets and are slow (§5, §6). Run each tag in its own command (§11).
7. **Known pre-existing failure:** `PlaySceneLocalRewindTests.cpp:109` section `level := "G2"` crashes with a stack overflow on a clean checkout. A single failure in exactly that case is NOT yours (see "Known pre-existing test failure").
8. **Formatting:** `clang-format` is at `C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\Llvm\x64\bin\clang-format.exe`. Format only changed lines for tracked files (use the snippet in verification-reference.md "Formatting"); format new untracked files whole with `& $cf -i <file>`.

The canonical build command used throughout this plan (capture + filter + real exit code):

```powershell
$o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
$o | Select-String -Pattern "error|FAILED" | Select-Object -First 30
$o | Select-Object -Last 2
"exit=$LASTEXITCODE"
```

The canonical test command for a tag (capture + real exit code + summary):

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[archipelago]" 2>&1
"exit=$LASTEXITCODE"
$o | Select-String "All tests passed|test cases:|failed"
```

---

## File Structure

**Engine — client pipeline (the toggle + location type + apply pass):**

- Modify `src/engine/archipelago/ArchipelagoClient.h` — add `kBarrelRandomizationKey` constant, `barrelRandomization()` getter, `applyBarrelOverrides()` declaration, `onBarrelOption` handler declaration, and the `m_barrelRandomization` atomic member.
- Modify `src/engine/archipelago/ArchipelagoClient.cpp` — register the new key in `init()`, add it to the `optionHandler()` table, add `onBarrelOption()`, reset it in `onItemClear()`, include barrels in `scoutableLocationIds()`, add a barrel gating branch in `forEachLevelLocation()`, add the `applyBarrelOverrides()` wrapper, and add `kLocationTypeBarrel` to the `assignedRecordNames()` type loop.

**Game — world-side replacement (the actual barrel contents swap):**

- Modify `src/game/world/Breakables.h` — declare `applyArchipelagoItem(s32 instance, s32 record, s32 count)`.
- Modify `src/game/world/Breakables.cpp` — implement it: find the matching standing, Holding barrel by instance id and set its contents/count.
- Modify `src/game/screens/LevelFixtures.h` — declare `applyArchipelagoBarrels()`.
- Modify `src/game/screens/LevelFixtures.cpp` — implement `applyArchipelagoBarrels()` mirroring `applyArchipelagoChests()`, and call it right after the barrels bind.

**Tests:**

- Modify `tests/engine/archipelago/ArchipelagoClientTests.cpp` — toggle behavior, scouting, apply-pass gating, and `assignedRecordNames` coverage for barrels. Add a `runBarrels()` helper.
- Modify `tests/game/world/ArchipelagoLevelWorldTests.cpp` OR add barrel coverage where the barrel replacement is observable. (See Task 7 note: the replacement is in `LevelFixtures`/`Breakables`; pick the harness that can observe barrel contents.)

**No data changes.** `tools/archipelago/gen_archipelago_locations.py` already enumerates only item-holding container barrels (type 2, subtype 43) and excludes exploding/poison barrels. Task 8 is a verification task only.

---

## Reference: the exact pattern being cloned

The gargoyle-key toggle is the template. Its pieces, for reference while implementing:

- Key constant in `ArchipelagoClient.h`: `kGargoyleKeyRandomizationKey = "gargoyle_key_randomization"`.
- Getter: `bool gargoyleKeyRandomization() const;`
- Atomic member (private): `std::atomic<bool> m_gargoyleKeyRandomization{false};`
- Handler `onGargoyleKeyOption(const std::string& json)` — parses with `parseToggle`, stores into the atomic, logs.
- Registered in `init()` key loop and in the `optionHandler()` static table.
- Reset in `onItemClear()`: `self->m_gargoyleKeyRandomization.store(false);`
- Gated in `scoutableLocationIds()`: `(keysOn && info.type == kLocationTypeGargoyleKey)`.
- Gated in `forEachLevelLocation()`: a branch that resolves to `nullptr` unless `m_gargoyleKeyRandomization.load() && isValidLocation(location.archipelagoId)`.
- Apply wrapper: `applyGargoyleKeyOverrides()` → `applyOverrides(levelName, kLocationTypeGargoyleKey, "Gargoyle Key", applyOne)`.

`kLocationTypeBarrel = 2` **already exists** in `ArchipelagoClient.h`. Do not redefine it.

---

### Task 1: Barrel toggle — slot-data key, state, getter, handler, reset

**Files:**

- Modify: `src/engine/archipelago/ArchipelagoClient.h`
- Modify: `src/engine/archipelago/ArchipelagoClient.cpp`
- Test: `tests/engine/archipelago/ArchipelagoClientTests.cpp`

- [ ] **Step 1: Write the failing tests.** Add these three test cases to `tests/engine/archipelago/ArchipelagoClientTests.cpp` (anywhere after the existing legend toggle tests, before the final `}` of the file). They mirror the existing legend toggle tests exactly:

```cpp
TEST_CASE("barrel randomization defaults off", "[archipelago][barrel]") {
    ArchipelagoClient client;
    client.markActive();
    CHECK_FALSE(client.barrelRandomization());
}

TEST_CASE("barrel randomization option reads boolean and integer forms", "[archipelago][barrel]") {
    ArchipelagoClient client;
    client.markActive();
    CHECK(client.ingestSlotOptionForTest("barrel_randomization", "true"));
    CHECK(client.barrelRandomization());
    CHECK(client.ingestSlotOptionForTest("barrel_randomization", "false"));
    CHECK_FALSE(client.barrelRandomization());
    CHECK(client.ingestSlotOptionForTest("barrel_randomization", "1"));
    CHECK(client.barrelRandomization());
    CHECK(client.ingestSlotOptionForTest("barrel_randomization", "0"));
    CHECK_FALSE(client.barrelRandomization());
}

TEST_CASE("barrel randomization option treats junk as off", "[archipelago][barrel]") {
    ArchipelagoClient client;
    client.markActive();
    CHECK(client.ingestSlotOptionForTest("barrel_randomization", "1"));
    CHECK(client.ingestSlotOptionForTest("barrel_randomization", R"("yes")"));
    CHECK_FALSE(client.barrelRandomization());
}

TEST_CASE("a reconnect clears the barrel toggle", "[archipelago][barrel]") {
    ArchipelagoClient client;
    client.markActive();
    CHECK(client.ingestSlotOptionForTest("barrel_randomization", "true"));
    CHECK(client.barrelRandomization());
    ArchipelagoClient::ingestItemClearForTest(); // the start of the next connection
    CHECK_FALSE(client.barrelRandomization());
}
```

- [ ] **Step 2: Build and confirm the tests fail to compile** (`barrelRandomization` and `kBarrelRandomizationKey`/`barrel_randomization` wiring do not exist yet). Run the canonical build command. Expect a compile error such as `C2039 'barrelRandomization': is not a member of 'gdl::archipelago::ArchipelagoClient'` and `exit=2`. Per verification-reference.md §10, this red state is expected, not a tooling failure.

- [ ] **Step 3: Add the key constant and getter to `ArchipelagoClient.h`.** Immediately after the `kLegendRandomizationKey` constant (the one documented as "Slot data key for the legend item location randomization toggle"), add:

```cpp
    /** Slot data key for the barrel item location randomization toggle. Same encoding as the
     * other toggles (JSON boolean or non-zero integer); absent/invalid means off. Like the
     * gargoyle key and legend toggles it does not feed ProgressionState: it only gates barrel
     * location scouting and in-level replacement. */
    static constexpr std::string_view kBarrelRandomizationKey = "barrel_randomization";
```

Then, immediately after the `bool legendRandomization() const;` getter declaration, add:

```cpp
    /** Whether the seed turned on barrel item location randomization. Thread-safe. */
    bool barrelRandomization() const;
```

- [ ] **Step 4: Add the handler declaration and the atomic member to `ArchipelagoClient.h`.** In the private section, immediately after `static void onLegendOption(const std::string& json);`, add:

```cpp
    static void onBarrelOption(const std::string& json);
```

And immediately after the private member `std::atomic<bool> m_legendRandomization{false};      // network-written, read anywhere`, add:

```cpp
    std::atomic<bool> m_barrelRandomization{false};      // network-written, read anywhere
```

- [ ] **Step 5: Implement the handler and getter in `ArchipelagoClient.cpp`.** Immediately after the full definition of `ArchipelagoClient::onLegendOption(...)`, add:

```cpp
void ArchipelagoClient::onBarrelOption(const std::string& json) {
    ArchipelagoClient* const self = g_instance.load();
    if (self == nullptr) {
        return;
    }
    const std::optional<bool> enabled = parseToggle(json);
    if (!enabled) {
        log::warn("Archipelago: Slot data '{}' is not a boolean or 0/1; treated as off",
                  kBarrelRandomizationKey);
    }
    const bool on = enabled.value_or(false);
    self->m_barrelRandomization.store(on);
    log::info("Archipelago: Slot option '{}' is {}", kBarrelRandomizationKey, on ? "on" : "off");
}
```

Add the getter next to the existing `legendRandomization()` getter definition (search for `bool ArchipelagoClient::legendRandomization() const`):

```cpp
bool ArchipelagoClient::barrelRandomization() const {
    return m_barrelRandomization.load();
}
```

> If `legendRandomization()`/`gargoyleKeyRandomization()` are defined inline in the header rather than in the .cpp, define `barrelRandomization()` inline the same way instead and skip the .cpp getter. Match whatever the existing two getters do.

- [ ] **Step 6: Register the key in `init()` and the option table.** In `init()`, the key loop reads:

```cpp
        for (const std::string_view key :
             {kLevelUnlockItemsKey, kRealmUnlockItemsKey, kShardRandomizationKey,
              kGargoyleKeyRandomizationKey, kLegendRandomizationKey}) {
```

Add `kBarrelRandomizationKey` to that initializer list:

```cpp
        for (const std::string_view key :
             {kLevelUnlockItemsKey, kRealmUnlockItemsKey, kShardRandomizationKey,
              kGargoyleKeyRandomizationKey, kLegendRandomizationKey, kBarrelRandomizationKey}) {
```

In the `optionHandler()` static `kTable`, after the `{kLegendRandomizationKey, &ArchipelagoClient::onLegendOption},` row, add:

```cpp
        {kBarrelRandomizationKey, &ArchipelagoClient::onBarrelOption},
```

- [ ] **Step 7: Reset the toggle on reconnect.** In `onItemClear()`, immediately after `self->m_legendRandomization.store(false);`, add:

```cpp
    self->m_barrelRandomization.store(false);
```

- [ ] **Step 8: Build.** Run the canonical build command. Expect `Linking CXX executable bin\tests.exe` and `exit=0`.

- [ ] **Step 9: Run the barrel tests.**

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[barrel]" 2>&1
"exit=$LASTEXITCODE"
$o | Select-String "All tests passed|test cases:|failed"
```

Expect `All tests passed` and `exit=0`.

- [ ] **Step 10: Format changed lines** (verification-reference.md "Formatting" snippet) and **commit**: `git add src/engine/archipelago/ArchipelagoClient.h src/engine/archipelago/ArchipelagoClient.cpp tests/engine/archipelago/ArchipelagoClientTests.cpp` then `git commit -m "feat: add barrel_randomization slot-data toggle"`.

---

### Task 2: Scout barrel locations when the toggle is on

**Files:**

- Modify: `src/engine/archipelago/ArchipelagoClient.cpp` (`scoutableLocationIds()`)
- Test: `tests/engine/archipelago/ArchipelagoClientTests.cpp`

- [ ] **Step 1: Write the failing test.** Add to `tests/engine/archipelago/ArchipelagoClientTests.cpp`. Location id 29 is `Town - Fields - Barrel 1` (type 2) in `ArchipelagoLocations.inc`; location id 1 is a chest:

```cpp
TEST_CASE("barrel locations are scoutable only when the toggle is on", "[archipelago][barrel]") {
    ArchipelagoClient client;
    client.markActive();
    ArchipelagoClient::ingestValidLocationsForTest("[1, 29]");

    // Barrel off: 29 is excluded, the chest remains.
    CHECK(client.scoutableLocationIds() == std::set<int64_t>{1});

    // Barrel on: 29 joins the set.
    CHECK(client.ingestSlotOptionForTest("barrel_randomization", "1"));
    CHECK(client.scoutableLocationIds() == std::set<int64_t>{1, 29});
}

TEST_CASE("barrel locations not in valid list stay out of scouting", "[archipelago][barrel]") {
    ArchipelagoClient client;
    client.markActive();
    CHECK(client.ingestSlotOptionForTest("barrel_randomization", "1"));
    ArchipelagoClient::ingestValidLocationsForTest("[1]"); // barrel 29 not listed
    CHECK(client.scoutableLocationIds() == std::set<int64_t>{1});
}
```

- [ ] **Step 2: Build and confirm failure.** Run the canonical build command, then run `[barrel]`. The two new cases fail (barrel 29 is never scoutable yet). Expect `N failed` in the Catch2 summary and a nonzero test exit (e.g. `exit=42`), per verification-reference.md §10. (The build itself succeeds; only the assertions fail.)

- [ ] **Step 3: Implement the gating.** In `scoutableLocationIds()`, the current head reads:

```cpp
    std::set<int64_t> ids;
    const bool keysOn = m_gargoyleKeyRandomization.load();
    const bool legendsOn = m_legendRandomization.load();
    const std::scoped_lock lock(m_validMutex);
    for (const auto& [name, info] : LOCATION_NAME_TO_ID) {
        const bool swappable = info.type == kLocationTypeChest ||
                               info.type == kLocationTypeRunestone ||
                               (keysOn && info.type == kLocationTypeGargoyleKey) ||
                               (legendsOn && info.type == kLocationTypeLegend);
```

Add a `barrelsOn` local and a barrel clause:

```cpp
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
```

- [ ] **Step 4: Build, then run `[barrel]`.** Expect `All tests passed` and `exit=0`.

- [ ] **Step 5: Format changed lines and commit:** `git add src/engine/archipelago/ArchipelagoClient.cpp tests/engine/archipelago/ArchipelagoClientTests.cpp` then `git commit -m "feat: scout barrel locations when barrel_randomization is on"`.

---

### Task 3: Resolve barrel overrides in the per-level apply pass

**Files:**

- Modify: `src/engine/archipelago/ArchipelagoClient.h` (declare `applyBarrelOverrides`)
- Modify: `src/engine/archipelago/ArchipelagoClient.cpp` (`applyBarrelOverrides` wrapper + `forEachLevelLocation` gating)
- Test: `tests/engine/archipelago/ArchipelagoClientTests.cpp`

- [ ] **Step 1: Add the `runBarrels` helper and failing tests.** In the anonymous namespace in `ArchipelagoClientTests.cpp` that defines `runRunestones`/`runLegends` (search for `std::vector<Applied> runLegends`), add after `runLegends`:

```cpp
std::vector<Applied> runBarrels(ArchipelagoClient& client, std::string_view level = "LEVELG1") {
    std::vector<Applied> calls;
    client.applyBarrelOverrides(level, [&](int64_t instanceId, const ItemMapping& item) {
        calls.push_back({instanceId, item});
        return true;
    });
    return calls;
}
```

Then add these test cases (location id 29 = `Town - Fields - Barrel 1`, layout instance 14, in `LEVELG1`, per `ArchipelagoLocations.inc`):

```cpp
TEST_CASE("barrels stay vanilla unless randomized and listed", "[archipelago][barrel]") {
    ArchipelagoClient client;
    startSeed(client);
    client.cacheAssignmentForTest(29, "Apple");

    CHECK(runBarrels(client).empty()); // not randomized, not listed

    ArchipelagoClient::ingestValidLocationsForTest("[29]");
    CHECK(runBarrels(client).empty()); // listed but randomization off

    ArchipelagoClient::ingestValidLocationsForTest("[2]");
    CHECK(client.ingestSlotOptionForTest("barrel_randomization", "1"));
    CHECK(runBarrels(client).empty()); // randomized but not listed
}

TEST_CASE("barrels are resolved when randomized and listed", "[archipelago][barrel]") {
    ArchipelagoClient client;
    startSeed(client);
    CHECK(client.ingestSlotOptionForTest("barrel_randomization", "1"));
    ArchipelagoClient::ingestValidLocationsForTest("[29]");
    client.cacheAssignmentForTest(29, "Apple");

    const auto calls = runBarrels(client);
    REQUIRE(calls.size() == 1);
    CHECK(calls[0].instanceId == 14); // Barrel 1's localGameInstanceId
    CHECK(calls[0].item.recordName == "APPLE");
    CHECK(runBarrels(client, "levelg1").size() == 1); // level match ignores case
}

TEST_CASE("barrels skip foreign, unknown and missing assignments", "[archipelago][barrel]") {
    ArchipelagoClient client;
    startSeed(client);
    CHECK(client.ingestSlotOptionForTest("barrel_randomization", "1"));
    ArchipelagoClient::ingestValidLocationsForTest("[29]");
    CHECK(runBarrels(client).empty()); // no assignment yet

    client.cacheAssignmentForTest(29, "Key", ArchipelagoClient::kTestOwnSlot + 1);
    CHECK(runBarrels(client).empty()); // another player's item

    client.cacheAssignmentForTest(29, "Not An Item");
    CHECK(runBarrels(client).empty());
}
```

- [ ] **Step 2: Build and confirm it fails to compile** (`applyBarrelOverrides` does not exist). Expect `C2039`/"is not a member" and `exit=2`.

- [ ] **Step 3: Declare `applyBarrelOverrides` in `ArchipelagoClient.h`.** Immediately after the `applyLegendOverrides(...)` declaration (the one documented "Like applyGargoyleKeyOverrides, for the standing legend items"), add:

```cpp
    /**
     * Like applyLegendOverrides, for the item-holding barrels of levelName. Resolves a location
     * only when barrel randomization is on and the seed reported the location as valid; any other
     * stays vanilla. Calls applyOne with the barrel's ItemInstance id and the item to put there.
     */
    void applyBarrelOverrides(std::string_view levelName, const ChestOverrideFn& applyOne);
```

- [ ] **Step 4: Add the gating branch in `forEachLevelLocation()`.** Immediately after the legend gating branch:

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

add:

```cpp
        if (type == kLocationTypeBarrel &&
            (!m_barrelRandomization.load() || !isValidLocation(location.archipelagoId))) {
            if (logSkips) {
                log::trace("Archipelago: {} kept vanilla (barrel not randomized)", name);
            }
            visit(name, location, nullptr);
            continue;
        }
```

- [ ] **Step 5: Add the `applyBarrelOverrides` wrapper in `ArchipelagoClient.cpp`.** Immediately after the `applyLegendOverrides` definition:

```cpp
void ArchipelagoClient::applyBarrelOverrides(std::string_view levelName,
                                             const ChestOverrideFn& applyOne) {
    applyOverrides(levelName, kLocationTypeBarrel, "Barrel", applyOne);
}
```

- [ ] **Step 6: Build, then run `[barrel]`.** Expect `All tests passed` and `exit=0`.

- [ ] **Step 7: Format changed lines and commit:** `git add src/engine/archipelago/ArchipelagoClient.h src/engine/archipelago/ArchipelagoClient.cpp tests/engine/archipelago/ArchipelagoClientTests.cpp` then `git commit -m "feat: resolve barrel overrides in the apply pass"`.

---

### Task 4: Include barrel records in art preloading (`assignedRecordNames`)

**Files:**

- Modify: `src/engine/archipelago/ArchipelagoClient.cpp` (`assignedRecordNames`)
- Test: `tests/engine/archipelago/ArchipelagoClientTests.cpp`

`assignedRecordNames()` drives `LevelWorld::loadArchipelagoArt`, which loads the art for assigned items. If barrels are not in its type loop, an assigned barrel item's art is never loaded and the barrel always falls back to vanilla. Its current type loop is:

```cpp
    for (const int32_t type : {kLocationTypeChest, kLocationTypeRunestone, kLocationTypeGargoyleKey,
                               kLocationTypeLegend}) {
```

- [ ] **Step 1: Write the failing test.** Add to `ArchipelagoClientTests.cpp`:

```cpp
TEST_CASE("assignedRecordNames lists valid barrel records when randomized", "[archipelago][barrel]") {
    ArchipelagoClient client;
    startSeed(client);
    CHECK(client.ingestSlotOptionForTest("barrel_randomization", "1"));
    ArchipelagoClient::ingestValidLocationsForTest("[29]");
    client.cacheAssignmentForTest(29, "Apple");
    const std::vector<std::string> expected{"APPLE"};
    CHECK(client.assignedRecordNames("LEVELG1") == expected);
}

TEST_CASE("assignedRecordNames omits barrels when the toggle is off", "[archipelago][barrel]") {
    ArchipelagoClient client;
    startSeed(client);
    ArchipelagoClient::ingestValidLocationsForTest("[29]");
    client.cacheAssignmentForTest(29, "Apple");
    CHECK(client.assignedRecordNames("LEVELG1").empty()); // barrel toggle off
}
```

- [ ] **Step 2: Build, then run `[barrel]`, and confirm the first new case fails** (`assignedRecordNames` currently does not visit barrels, so it returns empty when it should list `APPLE`). Expect `N failed` and a nonzero test exit.

- [ ] **Step 3: Add `kLocationTypeBarrel` to the type loop.** Change the loop in `assignedRecordNames()` to:

```cpp
    for (const int32_t type : {kLocationTypeChest, kLocationTypeRunestone, kLocationTypeGargoyleKey,
                               kLocationTypeLegend, kLocationTypeBarrel}) {
```

- [ ] **Step 4: Build, then run `[barrel]`.** Expect `All tests passed` and `exit=0`.

- [ ] **Step 5: Run the broader client suite to confirm no regression** in the existing chest/runestone/legend record-name tests:

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[archipelago]" 2>&1
"exit=$LASTEXITCODE"
$o | Select-String "All tests passed|test cases:|failed"
```

Expect `All tests passed` and `exit=0`.

- [ ] **Step 6: Format changed lines and commit:** `git add src/engine/archipelago/ArchipelagoClient.cpp tests/engine/archipelago/ArchipelagoClientTests.cpp` then `git commit -m "feat: preload art for assigned barrel items"`.

---

### Task 5: `Breakables` barrel replacement entry point

**Files:**

- Modify: `src/game/world/Breakables.h` (declare `applyArchipelagoItem`)
- Modify: `src/game/world/Breakables.cpp` (implement it)
- Test: `tests/game/world/BreakablesTests.cpp` (existing) — add a unit test for the new method

Barrels are owned by `Breakables`, not `Chests` (`Chests::bind` explicitly skips subtype 43). A bound item-holding barrel has `kind == BreakableStrike::Kind::Holding`, a `contents` record index, a `count`, and an `instance` (its layout `ItemInstance` index). The new method finds the matching standing Holding barrel by instance id and sets its `contents`/`count`.

> First inspect `tests/game/world/BreakablesTests.cpp` to confirm the existing test harness and how a `Breakables` is bound in tests (what `bind` inputs the tests use, e.g. a `SampleLevel`). Model the new test on the existing binding test. If no unit harness can bind a Holding barrel conveniently, SKIP the standalone unit test here and rely on the integration test in Task 7; note that choice in the commit message. Do NOT weaken or fabricate a test to force it.

- [ ] **Step 1: Declare the method in `Breakables.h`.** In the `public:` section, after `void changeContents(usize index, s32 record)`, add:

```cpp
    /** Points the standing item-holding barrel at ItemInstance index @p instance at record
     * @p record with @p count (Archipelago replacement). False, leaving it vanilla, when no such
     * standing Holding barrel matches. */
    bool applyArchipelagoItem(s32 instance, s32 record, s32 count);
```

- [ ] **Step 2: Write the failing test** in `tests/game/world/BreakablesTests.cpp` (adapt the fixture to however that file binds a `Breakables` — the assertions below are the contract). The test binds a level that has at least one Holding barrel, records that barrel's `instance` and `contents`, applies a new record, and checks the contents changed; and checks a non-matching instance returns false and changes nothing:

```cpp
// Pseudocode contract — adapt binding to the existing BreakablesTests harness:
//   usize i = <index of a standing Holding barrel>;
//   s32 inst = breakables.barrel(i).instance;
//   CHECK(breakables.applyArchipelagoItem(inst, someRecord, 0));
//   CHECK(breakables.barrel(i).contents == someRecord);
//   CHECK_FALSE(breakables.applyArchipelagoItem(999999, someRecord, 0)); // no match
```

Write it as a real, compiling Catch2 test using the file's existing binding helper and a valid record index from the bound level's item infos.

- [ ] **Step 3: Build and confirm it fails to compile** (`applyArchipelagoItem` not defined). Expect `C2039` and `exit=2`.

- [ ] **Step 4: Implement the method in `Breakables.cpp`.** Add after `Breakables::strike(...)` (or near `changeContents` support code):

```cpp
bool Breakables::applyArchipelagoItem(s32 instance, s32 record, s32 count) {
    for (usize index = 0; index < m_sim.barrels.size(); ++index) {
        Barrel& barrel = m_sim.barrels[index];
        if (barrel.instance != instance || barrel.kind != BreakableStrike::Kind::Holding ||
            !standing(index)) {
            continue;
        }
        barrel.contents = record;
        barrel.count = count;
        return true;
    }
    return false;
}
```

- [ ] **Step 5: Build, then run the breakables tests:**

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[breakable],[barrel]" 2>&1
"exit=$LASTEXITCODE"
$o | Select-String "All tests passed|test cases:|failed"
```

> First confirm the Breakables tests' actual tag by running `build\windows-ninja-debug\bin\tests.exe --list-tests "[breakable]"`; if that tag is empty, open `tests/game/world/BreakablesTests.cpp` and use its real tag. Expect `All tests passed` and `exit=0`.

- [ ] **Step 6: Format changed lines and commit:** `git add src/game/world/Breakables.h src/game/world/Breakables.cpp tests/game/world/BreakablesTests.cpp` then `git commit -m "feat: add Breakables barrel Archipelago replacement"`.

---

### Task 6: Wire the barrel apply pass into `LevelFixtures`

**Files:**

- Modify: `src/game/screens/LevelFixtures.h` (declare `applyArchipelagoBarrels`)
- Modify: `src/game/screens/LevelFixtures.cpp` (implement + call it after barrels bind)

This mirrors `applyArchipelagoChests()`. The barrels are bound inside `LevelFixtures::bind` (the method containing `applyArchipelagoChests();` after `m_chests.bind(...)`). Find where `m_barrels.bind(...)` is called in that same method and add `applyArchipelagoBarrels();` right after it. Use the floor-pickup fallbacks: substitute `GAPPLE` for `TIMEBOMB` (barrel contents land on the floor), and leave vanilla when the record or its art is unavailable.

- [ ] **Step 1: Declare the method in `LevelFixtures.h`.** Right after the `void applyArchipelagoChests();` declaration, add:

```cpp
    /** In Archipelago mode, the client decides which item-holding barrels of this level hold
     * which item; each is converted right after the barrels bind. Does nothing otherwise. */
    void applyArchipelagoBarrels();
```

- [ ] **Step 2: Implement `applyArchipelagoBarrels()` in `LevelFixtures.cpp`.** Add immediately after the `applyArchipelagoChests()` definition. It mirrors the chest version but targets `m_barrels.applyArchipelagoItem` and uses the floor-pickup substitution (`TIMEBOMB` → `GAPPLE`) that runestones/legends/gargoyle keys use:

```cpp
void LevelFixtures::applyArchipelagoBarrels() {
    auto* client = archipelago::ArchipelagoClient::current();
    if (client == nullptr || !client->archipelagoModeSelected() || !m_resources.has_value()) {
        return;
    }
    LevelWorld& world = m_resources->world;
    const auto convert = [&](int64_t instance, const archipelago::ItemMapping& item) {
        // A Time Bomb cannot lie on the floor: a Rotten Apple stands in for it (as floor pickups do).
        const std::string_view recordName =
            item.recordName == "TIMEBOMB" ? "GAPPLE" : std::string_view{item.recordName};
        if (!world.archipelagoArtReachable(recordName)) {
            log::warn("Level: barrel {} stays vanilla; the art for {} is unavailable", instance,
                      recordName);
            return false;
        }
        const s32 record = world.archipelagoRecord(recordName);
        if (record < 0) {
            return false;
        }
        // A scroll opens at its first page; every other pickup takes no count.
        const s32 count = recordName == "SCROLL" ? 1 : 0;
        if (!m_barrels.applyArchipelagoItem(static_cast<s32>(instance), record, count)) {
            return false;
        }
        log::info("Archipelago: {} barrel {} now holds {} [{}]", world.ref().directoryName(),
                  instance, item.name, recordName);
        return true;
    };
    client->applyBarrelOverrides(world.ref().directoryName(), convert);
}
```

> Verify the exact names against the chest version while implementing: `world.archipelagoArtReachable`, `world.archipelagoRecord`, `world.ref().directoryName()`, and the member `m_barrels`. Match whatever `applyArchipelagoChests()` uses (e.g. if it reads `m_resources->world` into a local `world` and a `device`, follow that). The `SCROLL`/`TIMEBOMB` handling must match the runestone/chest conventions exactly.

- [ ] **Step 3: Call it after the barrels bind.** In `LevelFixtures::bind`, locate the line that binds barrels (`m_barrels.bind(...)`). Immediately after it, add:

```cpp
    applyArchipelagoBarrels();
```

> If barrels are bound before `applyArchipelagoChests()` currently runs, keep the barrel apply right after the barrel bind regardless of chest ordering. The art must already be loaded by this point: `LevelWorld` loads Archipelago art during its own `load()` (via `loadArchipelagoArt`/`assignedRecordNames`, which Task 4 extended to barrels), before `LevelFixtures::bind` runs. Confirm this ordering by checking that `LevelFixtures::bind` runs after `LevelWorld::load` completes.

- [ ] **Step 4: Build.** Run the canonical build command. Expect `Linking CXX executable bin\tests.exe` and `exit=0`.

- [ ] **Step 5: Run the level/world integration tests to confirm nothing regressed:**

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[levelworld]" 2>&1
"exit=$LASTEXITCODE"
$o | Select-String "All tests passed|test cases:|failed"
```

Expect `All tests passed` and `exit=0`.

- [ ] **Step 6: Format changed lines and commit:** `git add src/game/screens/LevelFixtures.h src/game/screens/LevelFixtures.cpp` then `git commit -m "feat: apply barrel item overrides at level setup"`.

---

### Task 7: Integration test — a randomized barrel yields the assigned item

**Files:**

- Test: `tests/game/world/ArchipelagoLevelWorldTests.cpp` (or the fixtures-level test file that can observe barrel contents)

This is the end-to-end acceptance test for AC-001 through AC-006. It must observe the barrel's actual contents after level load with the toggle on and a valid, own-slot assignment.

- [ ] **Step 1: Choose the harness.** Barrel replacement runs inside `LevelFixtures::bind`, not `LevelWorld::load`. Inspect `tests/game/world/ArchipelagoLevelWorldTests.cpp` and the fixtures test files (search for a test that constructs a `LevelFixtures` and binds a real level, e.g. grep `tests` for `LevelFixtures` + `bind`). Use the harness that both (a) binds `LevelFixtures` against real G1 and (b) can read a barrel's contents (via `Breakables::barrel(index).contents` or a strike result). If `ArchipelagoLevelWorldTests.cpp` only exercises `LevelWorld`, add the integration test to the fixtures-level suite instead. Model the setup on the `GargoyleKeyG1` fixture struct (own slot, mode on, toggle via `ingestSlotOptionForTest(kBarrelRandomizationKey, "true")`, `ingestValidLocationsForTest`, `cacheAssignmentForTest`).

- [ ] **Step 2: Write the failing/real test.** Using Barrel 1 of G1 (location id 29, layout instance 14, realm `LEVELG1`), assign a distinctive item (e.g. `"Apple"` → record `APPLE`) and assert the bound barrel's contents resolve to that record. Also assert the toggle-off and not-listed cases keep vanilla contents. Concretely (adapt the fixture type to the chosen harness):

```cpp
// With barrel_randomization on, valid location 29, own-slot assignment "Apple":
//   the barrel at layout instance 14 holds the APPLE record (not its vanilla contents).
// With the toggle off (or 29 not listed): the barrel at instance 14 holds its vanilla contents.
```

Write these as real Catch2 cases tagged `"[barrel][levelworld]"` (or the fixtures suite's tags plus `[barrel]`), guarded by `realRoot()`/`assetOrSkip` exactly as the existing `RealG1`/`GargoyleKeyG1` cases are. Read the vanilla contents of instance 14 before enabling randomization so the off-case assertion compares against the real baseline rather than a hard-coded record.

- [ ] **Step 3: Build, then run the integration tag:**

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[barrel][levelworld]" 2>&1
"exit=$LASTEXITCODE"
$o | Select-String "All tests passed|test cases:|failed|skipped"
```

Expect `All tests passed` and `exit=0`. Per verification-reference.md §8, if the summary says `skipped`, the game data was absent — note it; a skip is not a pass. On the implementer's machine the real G1 data is present, so it should run.

- [ ] **Step 4: Format changed lines and commit:** `git add tests/game/world/ArchipelagoLevelWorldTests.cpp` (or the chosen file) then `git commit -m "test: barrel randomization yields the assigned item end to end"`.

---

### Task 8: Verify the location data already excludes hazard barrels (no edit)

**Files:**

- Read-only verification: `tools/archipelago/gen_archipelago_locations.py`, `src/engine/archipelago/ArchipelagoLocations.inc`, `assets/archipelago/archipelago_locations.json`

This satisfies AC-009. No data change is expected. If a mismatch is found, STOP and raise it with the user — fixing it is out of scope for this story.

- [ ] **Step 1: Confirm the generator rule.** In `tools/archipelago/gen_archipelago_locations.py`, confirm `is_kind(..., TYPE_BARREL)` returns `item_type == CONTAINER_TYPE (2) and subtype == BARREL_SUBTYPE (43)`. This already excludes exploding (44) and poison (45) barrels, which are not container type.

- [ ] **Step 2: Confirm the generator output matches the committed data (no drift).** Regenerate and check that git reports no changes:

```powershell
python tools/archipelago/gen_archipelago_locations.py
git status --short -- src/engine/archipelago/ArchipelagoLocations.inc src/engine/archipelago/ArchipelagoLevels.inc assets/archipelago/archipelago_locations.json assets/archipelago/archipelago_items.json
```

Expect **no output** from `git status` (the committed data already matches the generator). If there IS output, the committed data was stale — STOP, restore with `git checkout -- <files>`, and raise it with the user; do not fold an unrelated data regeneration into this story.

- [ ] **Step 3: Spot-check the .inc.** Confirm every `type 2` row in `ArchipelagoLocations.inc` is a `... - Barrel N` name and that no exploding/poison barrels appear as locations. (The header comment already states `type ... 2 = barrel`.)

- [ ] **Step 4: No commit** (verification only, no files changed). If `git checkout` was needed in Step 2, that only restores committed state; still no commit.

---

### Task 9: Full regression pass and final checks

**Files:** none (verification)

- [ ] **Step 1: Run the full archipelago suite:**

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[archipelago]" 2>&1
"exit=$LASTEXITCODE"
$o | Select-String "All tests passed|test cases:|failed"
```

Expect `All tests passed` and `exit=0`.

- [ ] **Step 2: Run the level/world and breakables suites** (each in its own command, per verification-reference.md §11):

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[levelworld]" 2>&1
"exit=$LASTEXITCODE"; $o | Select-String "All tests passed|failed"
```

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[barrel]" 2>&1
"exit=$LASTEXITCODE"; $o | Select-String "All tests passed|failed"
```

Expect `All tests passed` and `exit=0` from each.

- [ ] **Step 3: Confirm the one known pre-existing failure is unrelated.** If any full-suite run surfaces `PlaySceneLocalRewindTests.cpp:109` section `level := "G2"` crashing (`SIGSEGV`/stack overflow), that is the documented pre-existing failure (verification-reference.md "Known pre-existing test failure"), not caused by this change. Confirm it is the only failure and that it reproduces on a clean checkout per the isolation steps there before accepting it.

- [ ] **Step 4: Lint the changed files** (set the clang-tidy path first, per verification-reference.md "Lint"):

```powershell
$env:CLANG_TIDY = "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\Llvm\x64\bin\clang-tidy.exe"
python scripts/lint.py --changed origin/main --quick --profile fast
```

Resolve any lint errors on the touched lines. The project enforces `complexity: 10`; the added functions are small clones of existing ones and should pass.

- [ ] **Step 5: Confirm the working tree is clean and all work is committed:** `git status --short`. Expect only intended, already-committed changes (no stray files; stage by name, never `git add .`).

---

## Self-Review (completed by plan author)

**Spec coverage:**

- FR-001/FR-002 (toggle, encoding, reset) → Task 1.
- FR-003 (scout when on) → Task 2.
- FR-004 (apply-pass gating: toggle AND valid AND own-slot) → Task 3.
- FR-005 (breaking yields assigned item) → Tasks 5–7.
- FR-006 (floor-pickup fallback / TIMEBOMB→GAPPLE / vanilla when art unavailable) → Task 6.
- FR-007 (item-holding only; exclude exploding/poison) → Task 5 (`kind == Holding` guard) + Task 8 (data excludes hazard types).
- FR-008 (own-slot / unknown-item → vanilla) → Task 3 (reuses `resolveOverride`).
- FR-009 (art preload covers barrels) → Task 4.
- FR-010 (no location check sent on break) → unchanged by design; nothing in this plan sends a check, and `onLocationChecked` is untouched.
- AC-009 (data verified, not edited) → Task 8.

**Placeholder scan:** No `TBD`/`TODO`/"add error handling"/"similar to Task N" left as code substitutes. Two tasks (5 and 7) intentionally instruct inspecting the existing test harness before writing a test, because the exact binding helper differs per suite; the assertion contract and the production code are fully specified.

**Type consistency:** `barrelRandomization()`, `kBarrelRandomizationKey` = `"barrel_randomization"`, `onBarrelOption`, `m_barrelRandomization`, `applyBarrelOverrides`, `applyArchipelagoBarrels`, and `Breakables::applyArchipelagoItem(s32 instance, s32 record, s32 count)` are used consistently across every task. `kLocationTypeBarrel` is reused (already defined; not redefined).

---

## Execution Handoff

Plan complete and saved to `Doc/11-3-2026_barrel-item-randomization/2026-11-03-barrel-item-randomization-plan.md`. Two execution options:

1. **Subagent-Driven (recommended)** — I dispatch a fresh subagent per task, review between tasks, fast iteration.
2. **Inline Execution** — Execute tasks in this session with checkpoints for review.

Which approach?
