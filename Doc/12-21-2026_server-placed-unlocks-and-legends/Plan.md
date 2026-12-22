# Always Honor Server-Placed Level Unlocks, Realm Unlocks, and Legend Items Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** In Archipelago mode, level portals and realm doors always require their unlock items and legend locations always follow the server's location list, with no dependence on the `level_unlock_items`, `realm_unlock_items`, or `legend_randomization` slot options.

**Architecture:** `ArchipelagoClient::progression()` already stamps `active = true` for an Archipelago session and returns an all-default snapshot otherwise. It will also stamp `levelUnlocks` and `realmUnlocks` true, so every existing consumer (portal access, crystal doors, announcements) keeps reading the same fields and needs no logic change. The three option handlers, their slot-data registrations, their key constants, and the legend toggle (`legendRandomization()` and its flag) are deleted. Legend locations become gated by the server's valid-location list alone, exactly like runestones.

**Tech Stack:** C++ (C++latest, MSVC), CMake + Ninja, Catch2 tests. Spec: `Spec.md` in this folder. Intent: `intent.md` in this folder.

**Tracking:** This work is tracked in Plane as GAUNTLETDA-11, not Jira. The AGENTS.md Jira steps (verify or create a ticket through the Jira REST API, `Jira: ARCH-1234` in commit bodies) do not apply. The commit body uses `Plane: GAUNTLETDA-11`.

**Verified against:** `feat/archipelago` at `b5f5c299` (after the custom Archipelago library replacement and the item-collection-text merge). The library replacement changed `init()` to register slot data through `m_session->registerSlotData(...)`. The plan edits only the key list in that loop, which is unchanged.

**Test-change authorization:** The user replied "I UNDERSTAND - this is a breaking change." and asked that tests which only exist to exercise the three options being off or toggled be removed. Delete or edit only the tests this plan names. Flag the break in the PR description.

---

## Spec Coverage

| Spec | Task |
|-|-|
| FR-001 (legend always server-placed) | Task 3, Task 6 |
| FR-002, FR-003 (portals and doors always gated) | Task 1, Task 2 |
| FR-004 (crystal-count suppression always on) | Task 1 (via the same flag), Task 5 |
| FR-005 (options unused, any value ignored) | Task 1, Task 2 |
| FR-006 (unlisted locations stay vanilla) | Task 3 |
| FR-007 (non-Archipelago unchanged) | Task 1 |
| FR-008 (shards, gargoyle, barrel, chest unchanged) | Task 7 (full run) |
| Documentation (Spec section 17) | Task 8 |

## File Structure

Source files modified (no new files):

- `src/engine/archipelago/ProgressionState.h` and `.cpp`: drop the level and realm option kinds; document the stamped fields.
- `src/engine/archipelago/ArchipelagoClient.h` and `.cpp`: stamp the unlock flags, delete three option handlers and keys, delete the legend toggle.
- `src/game/level/ArchipelagoLocationChecks.cpp`: legend has no toggle.
- `src/game/level/TowerAccess.cpp`, `src/game/level/LevelTriggers.cpp`, `src/game/party/PartyPickups.cpp`: comment updates only.

Test files modified: listed per task. No `tests/CMakeLists.txt` change.

## Conventions used in this plan

- Run build and test commands from the repository root in a Visual Studio developer shell (the build uses MSVC; `python scripts/configure.py` sets one up).
- Build: `cmake --build build\windows-ninja-debug --target tests`
- Find the test executable once: `Get-ChildItem build\windows-ninja-debug -Recurse -Filter tests.exe | Select-Object -First 1 -ExpandProperty FullName`. The steps below call it `$TESTS`.
- Tests tagged `[assets]` skip themselves without the game data. Note which ones skip in your environment during the baseline run so skips are not mistaken for passes.
- Source files use LF line endings.

---

### Task 0: Worktree and baseline

**Files:** none changed.

- [ ] **Step 1: Create a feature worktree off `Fork/feat/archipelago`.** The current checkout (`feat/archipelago`) holds unrelated uncommitted changes, so do not work there. Base the branch on `Fork/feat/archipelago`, not `origin/HEAD`: the previous features (gargoyle mini-boss drops, item collection text, the library replacement) were all merged into `feat/archipelago` on the `Fork` remote, and `Fork/main` is not an ancestor of it. The existing sibling worktrees use the `gdl-` prefix.

```powershell
git fetch Fork
git worktree add ..\gdl-server-placed-unlocks -b feat/GAUNTLETDA-11-server-placed-unlocks Fork/feat/archipelago
Set-Location ..\gdl-server-placed-unlocks
```

Expected: `Preparing worktree (new branch 'feat/GAUNTLETDA-11-server-placed-unlocks')` and `HEAD is now at b5f5c299` or a later commit. The `Doc/12-21-2026_server-placed-unlocks-and-legends/` folder is untracked in the original checkout; copy it into the worktree so the plan travels with the work:

```powershell
Copy-Item -Recurse ..\Gauntlet-Dark-Legacy-PC-Port\Doc\12-21-2026_server-placed-unlocks-and-legends Doc\
```

The untracked `external/APCpp` folder in the original checkout is a leftover from the replaced library. Nothing builds from it any more, so the worktree does not need it. The first configure in the worktree runs vcpkg again and takes a few minutes.

- [ ] **Step 2: Configure and build, then run the baseline.**

```powershell
python scripts/configure.py
cmake --build build\windows-ninja-debug --target tests
$TESTS = Get-ChildItem build\windows-ninja-debug -Recurse -Filter tests.exe | Select-Object -First 1 -ExpandProperty FullName
& $TESTS "[archipelago]" 2>&1 | Select-Object -Last 8
```

Expected: all pass. Record the totals. Any failure here is pre-existing and not part of this work.

- [ ] **Step 3: Run the full suite once and keep the log.**

```powershell
& $TESTS 2>&1 | Tee-Object build\baseline-full.log | Select-Object -Last 6
```

Expected: all pass (or a known baseline list). The log lets Task 7 tell new failures from old ones.

---

### Task 1: Gate unlocks on the Archipelago session (red, then green)

**Files:**

- Modify: `tests/engine/archipelago/ArchipelagoProgressionTests.cpp`
- Modify: `src/engine/archipelago/ArchipelagoClient.cpp` (`progression()`)

- [ ] **Step 1: Write the failing tests.** In `tests/engine/archipelago/ArchipelagoProgressionTests.cpp`, add directly after the `option(...)` helper's closing `}` and the `} // namespace` line, before the first existing `TEST_CASE`:

```cpp
TEST_CASE("unlock gating is on for a whole Archipelago session whatever the slot data says",
          "[archipelago][progression]") {
    ModeClient mode;
    CHECK(ArchipelagoClient::progression().levelUnlocks);
    CHECK(ArchipelagoClient::progression().realmUnlocks);
    // The retired options have no handler any more: they are rejected and change nothing.
    CHECK_FALSE(ArchipelagoClient::ingestSlotOptionForTest("level_unlock_items", "false"));
    CHECK_FALSE(ArchipelagoClient::ingestSlotOptionForTest("realm_unlock_items", "0"));
    CHECK_FALSE(ArchipelagoClient::ingestSlotOptionForTest("legend_randomization", "false"));
    CHECK(ArchipelagoClient::progression().levelUnlocks);
    CHECK(ArchipelagoClient::progression().realmUnlocks);
}

TEST_CASE("unlock gating is off outside Archipelago mode", "[archipelago][progression]") {
    ModeClient mode(false);
    CHECK_FALSE(ArchipelagoClient::progression().levelUnlocks);
    CHECK_FALSE(ArchipelagoClient::progression().realmUnlocks);
    ArchipelagoClient::resetSessionForTest();
    CHECK_FALSE(ArchipelagoClient::progression().levelUnlocks);
    CHECK_FALSE(ArchipelagoClient::progression().realmUnlocks);
}
```

- [ ] **Step 2: Build and run to verify it fails.**

```powershell
cmake --build build\windows-ninja-debug --target tests
& $TESTS "unlock gating*" 2>&1 | Select-Object -Last 15
```

Expected: the first test FAILS (`levelUnlocks` is false, and `ingestSlotOptionForTest("level_unlock_items", ...)` returns true). The second test passes.

- [ ] **Step 3: Stamp the flags.** In `src/engine/archipelago/ArchipelagoClient.cpp`, in `ArchipelagoClient::progression()`, replace

```cpp
    items.active = true;
    return items;
```

with

```cpp
    items.active = true;
    // The server always places level and realm unlocks (in their vanilla locations when
    // randomization is off), so every Archipelago session gates portals and doors on the items.
    items.levelUnlocks = true;
    items.realmUnlocks = true;
    return items;
```

- [ ] **Step 4: Run to verify the first test still fails for the right remaining reason.** The `CHECK_FALSE(ingestSlotOptionForTest(...))` lines still fail until Task 2 removes the handlers. The two `progression().levelUnlocks` checks now pass.

```powershell
cmake --build build\windows-ninja-debug --target tests
& $TESTS "unlock gating*" 2>&1 | Select-Object -Last 15
```

Expected: only the three `CHECK_FALSE(ingestSlotOptionForTest(...))` assertions fail.

---

### Task 2: Remove the level and realm option handlers

**Files:**

- Modify: `src/engine/archipelago/ProgressionState.h`
- Modify: `src/engine/archipelago/ProgressionState.cpp`
- Modify: `src/engine/archipelago/ArchipelagoClient.h`
- Modify: `src/engine/archipelago/ArchipelagoClient.cpp`

- [ ] **Step 1: ProgressionState.h.** Replace the two field comments and the option enum.

Replace

```cpp
    bool levelUnlocks = false; ///< slot option: level portals need their unlock items
    bool realmUnlocks = false; ///< slot option: realm doors need their unlock items
```

with

```cpp
    // Level portals and realm doors need their unlock items. Never stored by ProgressionState:
    // ArchipelagoClient::progression() sets both for every Archipelago session (the server
    // always places these items), and they stay false outside one.
    bool levelUnlocks = false;
    bool realmUnlocks = false;
```

Replace

```cpp
    enum class Option { LevelUnlocks, RealmUnlocks, Shards };
```

with

```cpp
    enum class Option { Shards };
```

- [ ] **Step 2: ProgressionState.cpp.** In `ProgressionState::setOption`, replace

```cpp
    case Option::LevelUnlocks: flag = &m_access.levelUnlocks; break;
    case Option::RealmUnlocks: flag = &m_access.realmUnlocks; break;
    case Option::Shards: flag = &m_access.shards; break;
```

with

```cpp
    case Option::Shards: flag = &m_access.shards; break;
```

- [ ] **Step 3: ArchipelagoClient.h.** Make these edits.

Replace

```cpp
    /** Slot data keys of the three progression toggles. Each value is a JSON boolean or an
     * integer where non-zero means on. Anything else, or no value, means off. */
    static constexpr std::string_view kLevelUnlockItemsKey = "level_unlock_items";
    static constexpr std::string_view kRealmUnlockItemsKey = "realm_unlock_items";
    static constexpr std::string_view kShardRandomizationKey = "shard_item_randomization";
```

with

```cpp
    /** Slot data key of the shard toggle (logged for support only). The value is a JSON boolean
     * or an integer where non-zero means on. Anything else, or no value, means off. The level
     * unlock, realm unlock, and legend toggles are not read: the server always places those. */
    static constexpr std::string_view kShardRandomizationKey = "shard_item_randomization";
```

Delete the whole legend key block:

```cpp
    /** Slot data key for the legend item location randomization toggle. Same encoding as the
     * other toggles (JSON boolean or non-zero integer); absent/invalid means off. Like the
     * gargoyle key toggle it does not feed ProgressionState: it only gates legend item
     * scouting and in-level replacement. */
    static constexpr std::string_view kLegendRandomizationKey = "legend_randomization";
```

Delete the getter and its comment:

```cpp
    /** Whether the seed turned on legend item location randomization. Thread-safe. */
    bool legendRandomization() const;
```

Delete the member:

```cpp
    std::atomic<bool> m_legendRandomization{false};      // network-written, read anywhere
```

Delete the declarations:

```cpp
    static void onLevelUnlockOption(const std::string& json);
    static void onRealmUnlockOption(const std::string& json);
```

and

```cpp
    static void onLegendOption(const std::string& json);
```

- [ ] **Step 4: ArchipelagoClient.cpp.** Make these edits.

In `init()`, replace the registration loop

```cpp
        for (const std::string_view key :
             {kLevelUnlockItemsKey, kRealmUnlockItemsKey, kShardRandomizationKey,
              kGargoyleKeyRandomizationKey, kLegendRandomizationKey, kBarrelRandomizationKey,
              kChestRandomizationKey}) {
```

with

```cpp
        for (const std::string_view key :
             {kShardRandomizationKey, kGargoyleKeyRandomizationKey, kBarrelRandomizationKey,
              kChestRandomizationKey}) {
```

Delete the accessor:

```cpp
bool ArchipelagoClient::legendRandomization() const {
    return m_legendRandomization.load();
}
```

In `onItemClear()`, delete the line `self->m_legendRandomization.store(false);`.

Delete the three handlers `onLevelUnlockOption`, `onRealmUnlockOption`, and `onLegendOption` (each is a complete function; `onLegendOption` is the one that stores `m_legendRandomization`).

In `optionHandler()`, delete these three table rows:

```cpp
        {kLevelUnlockItemsKey, &ArchipelagoClient::onLevelUnlockOption},
        {kRealmUnlockItemsKey, &ArchipelagoClient::onRealmUnlockOption},
```

```cpp
        {kLegendRandomizationKey, &ArchipelagoClient::onLegendOption},
```

(The compile in Task 3 will fail until legend uses of `m_legendRandomization` are gone; do Task 3 before building.)

---

### Task 3: Legend locations follow the server's list alone

**Files:**

- Modify: `src/engine/archipelago/ArchipelagoClient.cpp` (`scoutableLocationIds`, `swapBlockedReason`)
- Modify: `src/game/level/ArchipelagoLocationChecks.cpp`
- Modify: `tests/engine/archipelago/ArchipelagoClientTests.cpp`

- [ ] **Step 1: Write the failing tests first.** In `tests/engine/archipelago/ArchipelagoClientTests.cpp`, replace the three tests `legend randomization option defaults off`, `legend randomization option reads boolean and integer forms`, and `legend randomization option treats junk as off` (they exist only to test the removed option; their authorized removal is covered by the user's confirmation) with:

```cpp
TEST_CASE("legend locations need no toggle, only the seed's list", "[archipelago][legend]") {
    ArchipelagoClient client;
    client.markActive();
    // The retired option is rejected as an unknown key.
    CHECK_FALSE(client.ingestSlotOptionForTest("legend_randomization", "true"));
    ArchipelagoClient::ingestValidLocationsForTest("[1077]");
    CHECK(client.scoutableLocationIds() == std::set<int64_t>{1077}); // no option set
}
```

Replace the existing test `legend locations are scoutable only when randomized and valid` with:

```cpp
TEST_CASE("legend locations are scoutable when the seed lists them", "[archipelago]") {
    ArchipelagoClient client;
    client.markActive();
    client.ingestSlotOptionForTest("chest_randomization", "1"); // chest 2 is the control
    // 1077 is the Cemetary legend (type 4); 2 is a chest.
    ArchipelagoClient::ingestValidLocationsForTest("[2, 1077]");
    CHECK(client.scoutableLocationIds() == std::set<int64_t>{2, 1077});
    ArchipelagoClient::ingestValidLocationsForTest("[2]"); // 1077 not listed
    CHECK(client.scoutableLocationIds() == std::set<int64_t>{2});
}
```

Replace `legend locations not in valid list stay out of scouting` with the version that no longer sets the option (the test still proves unlisted legends stay out):

```cpp
TEST_CASE("legend locations not in valid list stay out of scouting", "[archipelago]") {
    ArchipelagoClient client;
    client.markActive();
    client.ingestSlotOptionForTest("chest_randomization", "1"); // chest 2 is the control
    ArchipelagoClient::ingestValidLocationsForTest("[2]"); // legend 1077 not listed
    CHECK(client.scoutableLocationIds() == std::set<int64_t>{2});
}
```

Replace the test `legends stay vanilla unless randomized and listed` (the one that checks "listed but randomization off") with:

```cpp
TEST_CASE("legends stay vanilla unless listed", "[archipelago][legend]") {
    ArchipelagoClient client;
    startSeed(client);
    client.cacheAssignmentForTest(1077, "Apple");
    CHECK(runLegends(client).empty()); // not listed
    ArchipelagoClient::ingestValidLocationsForTest("[2]");
    CHECK(runLegends(client).empty()); // another location listed, not this one
    ArchipelagoClient::ingestValidLocationsForTest("[1077]");
    CHECK(runLegends(client).size() == 1); // listed: replaced, no toggle needed
}
```

In `legends are replaced when randomized and listed` and `assignedRecordNames lists valid legend records when randomized`, delete the line `CHECK(client.ingestSlotOptionForTest("legend_randomization", "1"));` and rename them to `legends are replaced when listed` and `assignedRecordNames lists valid legend records`.

- [ ] **Step 2: Run to verify they fail** (this needs Task 2's source edits applied and Step 3 below not yet applied, so the build may fail first on `m_legendRandomization`; in that case do Step 3, then run).

- [ ] **Step 3: Source edits.** In `ArchipelagoClient.cpp` `scoutableLocationIds()`, delete `const bool legendsOn = m_legendRandomization.load();` and replace

```cpp
        const bool swappable =
            (chestsOn && info.type == kLocationTypeChest) || info.type == kLocationTypeRunestone ||
            (keysOn &&
             (info.type == kLocationTypeGargoyleKey || info.type == kLocationTypeGargoyleBoss)) ||
            (legendsOn && info.type == kLocationTypeLegend) ||
            (barrelsOn && info.type == kLocationTypeBarrel);
```

with

```cpp
        const bool swappable =
            (chestsOn && info.type == kLocationTypeChest) || info.type == kLocationTypeRunestone ||
            info.type == kLocationTypeLegend ||
            (keysOn &&
             (info.type == kLocationTypeGargoyleKey || info.type == kLocationTypeGargoyleBoss)) ||
            (barrelsOn && info.type == kLocationTypeBarrel);
```

In `swapBlockedReason()`, replace

```cpp
    case kLocationTypeRunestone: return listed ? "" : "not in this seed";
```

with

```cpp
    case kLocationTypeRunestone:
    case kLocationTypeLegend: return listed ? "" : "not in this seed";
```

and delete

```cpp
    case kLocationTypeLegend:
        return m_legendRandomization.load() && listed ? "" : "legend not randomized";
```

In `src/game/level/ArchipelagoLocationChecks.cpp`, replace the comment and cases in `typeRandomizationOn`:

```cpp
// Mirrors ArchipelagoClient::forEachLevelLocation: a toggle-gated type must have its toggle on;
// runestones have no toggle (valid-locations membership is their only gate). Beat/crystal/shard
// locations do not flow through this resolver. Unknown/other types are not sent here.
```

becomes

```cpp
// Mirrors ArchipelagoClient::forEachLevelLocation: a toggle-gated type must have its toggle on;
// runestones and legends have no toggle (valid-locations membership is their only gate).
// Beat/crystal/shard locations do not flow through this resolver. Unknown/other types are not
// sent here.
```

and

```cpp
    case kLocationTypeLegend: return client.legendRandomization();
    case kLocationTypeGargoyleKey:
    case kLocationTypeGargoyleBoss: return client.gargoyleKeyRandomization();
    case kLocationTypeRunestone: return true; // no separate toggle
```

becomes

```cpp
    case kLocationTypeGargoyleKey:
    case kLocationTypeGargoyleBoss: return client.gargoyleKeyRandomization();
    case kLocationTypeRunestone:
    case kLocationTypeLegend: return true; // no separate toggle
```

- [ ] **Step 4: Build.** The test target will still not compile until Tasks 4 to 6 fix tests that reference removed names. Build only the engine library to check the source edits:

```powershell
cmake --build build\windows-ninja-debug --target engine game
```

Expected: builds clean. (If the target names differ, run `cmake --build build\windows-ninja-debug --target help | Select-String "engine|game"` and use the matching library targets.)

---

### Task 4: Migrate tests that referenced the removed keys (mechanical)

**Files (modify):** `tests/game/scenes/PlaySceneProgressionTests.cpp`, `tests/game/level/LevelTriggersProgressionTests.cpp`, `tests/game/level/LevelTriggersRefusalArchipelagoTests.cpp`, `tests/game/level/TowerAccessProgressionTests.cpp`, `tests/game/scenes/PartyPickupsArchipelagoTests.cpp`, `tests/game/scenes/PartyPickupsGenericItemTests.cpp`, `tests/game/level/ArchipelagoGenericLevelTests.cpp`, `tests/engine/archipelago/ArchipelagoGenericOverrideTests.cpp`, `tests/engine/archipelago/ArchipelagoProgressionTests.cpp`, `tests/engine/archipelago/ProgressionStateTests.cpp`, `tests/game/scenes/PartyPickupsAnnounceArchipelagoTests.cpp`.

- [ ] **Step 1: Define two helpers in your PowerShell session.**

```powershell
$utf8 = [System.Text.UTF8Encoding]::new($false)
function Remove-Pattern([string]$Path, [string]$Pattern) {
    $text = [System.IO.File]::ReadAllText((Resolve-Path $Path))
    $new = [regex]::Replace($text, $Pattern, '')
    if ($new -eq $text) { throw "no match in $Path" }
    [System.IO.File]::WriteAllText((Resolve-Path $Path), $new, $utf8)
}
function Remove-TestCase([string]$Path, [string]$Name) {
    $text = [System.IO.File]::ReadAllText((Resolve-Path $Path))
    $pattern = '(?ms)^TEST_CASE\("' + [regex]::Escape($Name) + '".*?^}\r?\n'
    $new = [regex]::Replace($text, $pattern, '', 1)
    if ($new -eq $text) { throw "test case not found: $Name in $Path" }
    [System.IO.File]::WriteAllText((Resolve-Path $Path), $new, $utf8)
}
```

- [ ] **Step 2: Remove the lines that only turned the level or realm option on.** They are no longer needed: an Archipelago session gates by default.

```powershell
$ingest = '(?m)^[ \t]*REQUIRE\(ArchipelagoClient::ingestSlotOptionForTest\(ArchipelagoClient::k(?:Level|Realm)UnlockItemsKey,\s*"true"\)\);[^\r\n]*\r?\n'
$seedOn = '(?m)^[ \t]*Seed::on\(ArchipelagoClient::k(?:Level|Realm)UnlockItemsKey\);[^\r\n]*\r?\n'
foreach ($f in 'tests\game\scenes\PlaySceneProgressionTests.cpp',
               'tests\game\level\LevelTriggersProgressionTests.cpp',
               'tests\game\level\LevelTriggersRefusalArchipelagoTests.cpp') {
    Remove-Pattern $f $ingest
}
Remove-Pattern 'tests\game\level\TowerAccessProgressionTests.cpp' $seedOn
```

- [ ] **Step 3: Delete the tests that only assert behavior with the option off.** These are the authorized removals.

```powershell
Remove-TestCase 'tests\game\scenes\PlaySceneProgressionTests.cpp' 'an unlock item changes nothing in the tower while the level option is off'
Remove-TestCase 'tests\game\level\LevelTriggersProgressionTests.cpp' 'the level option alone leaves crystal doors on crystals'
Remove-TestCase 'tests\game\level\LevelTriggersRefusalArchipelagoTests.cpp' 'with realm unlocks off a short crystal door still refuses for crystals'
Remove-TestCase 'tests\game\level\TowerAccessProgressionTests.cpp' 'with the realm option off the crystal gate is unchanged'
Remove-TestCase 'tests\game\level\TowerAccessProgressionTests.cpp' 'with the level option off the beaten chain is unchanged'
```

- [ ] **Step 4: Rename tests whose titles say the option is "on" or "off" so they describe the new behavior.** Use these replacements (text search and replace of the quoted title only):

| File | Old title | New title |
|-|-|-|
| `LevelTriggersProgressionTests.cpp` | `with realm unlocks on a crystal door opens only for its item` | `a crystal door opens only for its item` |
| `LevelTriggersProgressionTests.cpp` | `with realm unlocks on a gate outside the realm items keeps the vanilla rule` | `a gate outside the realm items keeps the vanilla rule` |
| `LevelTriggersProgressionTests.cpp` | `with realm unlocks on the Town door needs the Town item` | `the Town door needs the Town item` |
| `LevelTriggersProgressionTests.cpp` | `without the Archipelago mode selected the realm option is ignored` | `without the Archipelago mode selected the realm items are ignored` |
| `LevelTriggersRefusalArchipelagoTests.cpp` | `with realm unlocks on a short visitor is not told it needs crystals` | `a short visitor is not told it needs crystals` |
| `LevelTriggersRefusalArchipelagoTests.cpp` | `with realm unlocks on enough crystals without the item neither admit nor refuse` | `enough crystals without the item neither admit nor refuse` |
| `LevelTriggersRefusalArchipelagoTests.cpp` | `with realm unlocks on the owned item admits the door without a refusal` | `the owned item admits the door without a refusal` |
| `PlaySceneProgressionTests.cpp` | `a shard item counts and queues its ceremony with the shard option off too` | keep as is |

```powershell
function Rename-Title([string]$Path, [string]$Old, [string]$New) {
    $text = [System.IO.File]::ReadAllText((Resolve-Path $Path))
    $new = $text.Replace('TEST_CASE("' + $Old + '"', 'TEST_CASE("' + $New + '"')
    if ($new -eq $text) { throw "title not found: $Old" }
    [System.IO.File]::WriteAllText((Resolve-Path $Path), $new, $utf8)
}
$t = 'tests\game\level\LevelTriggersProgressionTests.cpp'
Rename-Title $t 'with realm unlocks on a crystal door opens only for its item' 'a crystal door opens only for its item'
Rename-Title $t 'with realm unlocks on a gate outside the realm items keeps the vanilla rule' 'a gate outside the realm items keeps the vanilla rule'
Rename-Title $t 'with realm unlocks on the Town door needs the Town item' 'the Town door needs the Town item'
Rename-Title $t 'without the Archipelago mode selected the realm option is ignored' 'without the Archipelago mode selected the realm items are ignored'
$t = 'tests\game\level\LevelTriggersRefusalArchipelagoTests.cpp'
Rename-Title $t 'with realm unlocks on a short visitor is not told it needs crystals' 'a short visitor is not told it needs crystals'
Rename-Title $t 'with realm unlocks on enough crystals without the item neither admit nor refuse' 'enough crystals without the item neither admit nor refuse'
Rename-Title $t 'with realm unlocks on the owned item admits the door without a refusal' 'the owned item admits the door without a refusal'
```

- [ ] **Step 5: Legend fixtures stop passing a toggle key.** Each fixture treats an empty toggle as "no option", so passing nothing is correct.

In `tests/game/scenes/PartyPickupsArchipelagoTests.cpp` replace

```cpp
    FloorLocation g3("G3", 1077, "Key Ring", ArchipelagoClient::kLegendRandomizationKey);
```

with

```cpp
    FloorLocation g3("G3", 1077, "Key Ring");
```

In `tests/game/scenes/PartyPickupsGenericItemTests.cpp` replace

```cpp
    FloorLocation g3("G3", 1077, "Key", kOther, ArchipelagoClient::kLegendRandomizationKey);
```

with

```cpp
    FloorLocation g3("G3", 1077, "Key", kOther);
```

In `tests/game/level/ArchipelagoGenericLevelTests.cpp` replace

```cpp
    const GenericLevel g3(root, "G3", 1077, "Key", kOther,
                          ArchipelagoClient::kLegendRandomizationKey);
```

with

```cpp
    const GenericLevel g3(root, "G3", 1077, "Key", kOther);
```

In `tests/engine/archipelago/ArchipelagoGenericOverrideTests.cpp` replace

```cpp
        {kLocationTypeLegend, 1077, 441, "LEVELG3", ArchipelagoClient::kLegendRandomizationKey},
```

with

```cpp
        {kLocationTypeLegend, 1077, 441, "LEVELG3", {}},
```

(The table's `toggle` column is documented "empty: the type has no toggle"; legends now have none, and the loop already skips the "toggled off: not visited" block for empty toggles.)

- [ ] **Step 6: ArchipelagoProgressionTests.cpp edits.**

Replace `allOff` with:

```cpp
bool allOff(const ProgressionAccess& access) {
    return !access.shards && access.realmMask == 0 && access.shardMask == 0 &&
           access.levelMask == 0;
}
```

Replace the test `progression toggles read booleans and 0/1 integers` with:

```cpp
TEST_CASE("the shard toggle reads booleans and 0/1 integers", "[archipelago][progression]") {
    ModeClient mode;
    CHECK(allOff(ArchipelagoClient::progression()));
    option(ArchipelagoClient::kShardRandomizationKey, "2"); // any non-zero integer is on
    CHECK(ArchipelagoClient::progression().shards);
    option(ArchipelagoClient::kShardRandomizationKey, "0");
    CHECK_FALSE(ArchipelagoClient::progression().shards);
    option(ArchipelagoClient::kShardRandomizationKey, "true");
    CHECK(ArchipelagoClient::progression().shards);
    option(ArchipelagoClient::kShardRandomizationKey, "false");
    CHECK_FALSE(ArchipelagoClient::progression().shards);
}
```

Replace the test `malformed toggle values are treated as off` with:

```cpp
TEST_CASE("malformed toggle values are treated as off", "[archipelago][progression]") {
    ModeClient mode;
    for (const char* bad : {"\"yes\"", "not json", "1.5", "[]", "null", ""}) {
        option(ArchipelagoClient::kShardRandomizationKey, "true");
        option(ArchipelagoClient::kShardRandomizationKey, bad);
        INFO("value " << bad);
        CHECK_FALSE(ArchipelagoClient::progression().shards);
    }
}
```

In `everything is off unless Archipelago mode is selected`, replace the body's option lines

```cpp
    option(ArchipelagoClient::kLevelUnlockItemsKey, "true");
    option(ArchipelagoClient::kRealmUnlockItemsKey, "true");
    option(ArchipelagoClient::kShardRandomizationKey, "true");
    ArchipelagoClient::ingestItemReceivedForTest(1102);
    CHECK(allOff(ArchipelagoClient::progression()));
    mode.client.setArchipelagoModeSelected(true);
    CHECK(ArchipelagoClient::progression().levelOwned(7, 0));
    CHECK(ArchipelagoClient::progression().levelUnlocks); // it was recorded, just hidden
```

with

```cpp
    option(ArchipelagoClient::kShardRandomizationKey, "true");
    ArchipelagoClient::ingestItemReceivedForTest(1102);
    CHECK(allOff(ArchipelagoClient::progression()));
    CHECK_FALSE(ArchipelagoClient::progression().levelUnlocks);
    CHECK_FALSE(ArchipelagoClient::progression().realmUnlocks);
    mode.client.setArchipelagoModeSelected(true);
    CHECK(ArchipelagoClient::progression().levelOwned(7, 0)); // it was recorded, just hidden
    CHECK(ArchipelagoClient::progression().levelUnlocks);
```

In `received unlock items are owned until the next connection clears them`, delete the line `option(ArchipelagoClient::kLevelUnlockItemsKey, "true");`.

In `shutdown forgets options and items`, replace `option(ArchipelagoClient::kRealmUnlockItemsKey, "true");` with `option(ArchipelagoClient::kShardRandomizationKey, "true");`.

In `mirror shard locations are never scouted or item-swapped`, delete the `ArchipelagoClient::kLegendRandomizationKey,` entry from the key list (leave the other four keys).

- [ ] **Step 7: ProgressionStateTests.cpp edits.** Replace the test `options change the snapshot and bump the revision only when they change` with:

```cpp
TEST_CASE("the shard option changes the snapshot and bumps the revision only when it changes",
          "[archipelago][progression]") {
    ProgressionState state;
    const auto start = state.access().revision;
    state.setOption(ProgressionState::Option::Shards, true);
    CHECK(state.access().shards);
    CHECK(state.access().revision == start + 1);
    state.setOption(ProgressionState::Option::Shards, true);
    CHECK(state.access().revision == start + 1);
    state.setOption(ProgressionState::Option::Shards, false);
    CHECK_FALSE(state.access().shards);
    CHECK(state.access().revision == start + 2);
}
```

In `clearItems keeps the options and reset clears both`, replace the body's option handling:

```cpp
    state.setOption(ProgressionState::Option::RealmUnlocks, true);
    state.addItem(1094);
    state.clearItems();
    CHECK(state.access().realmUnlocks);
    CHECK_FALSE(state.access().realmOwned(1));
    state.addItem(1094);
    state.reset();
    CHECK_FALSE(state.access().realmUnlocks);
    CHECK_FALSE(state.access().realmOwned(1));
```

with

```cpp
    state.setOption(ProgressionState::Option::Shards, true);
    state.addItem(1094);
    state.clearItems();
    CHECK(state.access().shards);
    CHECK_FALSE(state.access().realmOwned(1));
    state.addItem(1094);
    state.reset();
    CHECK_FALSE(state.access().shards);
    CHECK_FALSE(state.access().realmOwned(1));
```

Search the same file for any other `Option::LevelUnlocks` or `Option::RealmUnlocks` (line ~147 area) and replace with `Option::Shards` plus the matching `.shards` check; the command in Step 9 finds leftovers.

- [ ] **Step 8: PartyPickupsArchipelagoTests.cpp and PartyPickupsAnnounceArchipelagoTests.cpp.**

In `PartyPickupsArchipelagoTests.cpp`, in the test containing the two SECTIONs (`with the option off the count is announced as before` and `with the option on the realm opens through its item and stays quiet`), delete the first SECTION entirely and unwrap the second. Replace

```cpp
    SECTION("with the option off the count is announced as before") {
        REQUIRE(PartyPickups::announceTowerUnlock(players, services));
        CHECK(pages == std::vector<usize>{kRealm});
    }
    SECTION("with the option on the realm opens through its item and stays quiet") {
        REQUIRE(ArchipelagoClient::ingestSlotOptionForTest(ArchipelagoClient::kRealmUnlockItemsKey,
                                                           "true"));
        CHECK_FALSE(PartyPickups::announceTowerUnlock(players, services));
        CHECK(pages.empty());
        CHECK(players[0].actor.save().progress().crystals[kRealm] == needed);
    }
```

with

```cpp
    // The realm opens through its item, so the crystal count is not announced.
    CHECK_FALSE(PartyPickups::announceTowerUnlock(players, services));
    CHECK(pages.empty());
    CHECK(players[0].actor.save().progress().crystals[kRealm] == needed);
```

Rename that test's title if it says "option" (read the `TEST_CASE(` line just above the `constexpr usize kRealm` line and drop wording about the option being on or off).

In `PartyPickupsAnnounceArchipelagoTests.cpp`:

- Change the `Seed` constructor to take no argument and remove the option branch. Replace

```cpp
    explicit Seed(bool realmOption) {
```

with

```cpp
    Seed() {
```

and delete

```cpp
        if (realmOption) {
            REQUIRE(ArchipelagoClient::ingestSlotOptionForTest(
                ArchipelagoClient::kRealmUnlockItemsKey, "true"));
        }
```

- Delete the whole test `with realm unlocks off the crystal that completes a gate in a level announces it` (an option-off assertion).
- In the two remaining tests change `Seed seed(true);` to `Seed seed;` (one of them is written `const Seed seed(true);`, which becomes `const Seed seed;`; if the compiler rejects a const object without an initializer, drop the `const`) and rename them: `with realm unlocks on the crystal that completes a gate in a level stays quiet` becomes `the crystal that completes a gate in a level stays quiet`, and `with realm unlocks on the gate's crystal location is still detected` becomes `the gate's crystal location is still detected`.

```powershell
Remove-TestCase 'tests\game\scenes\PartyPickupsAnnounceArchipelagoTests.cpp' 'with realm unlocks off the crystal that completes a gate in a level announces it'
```

- [ ] **Step 9: Confirm no reference to a removed name remains in tests or source.**

```powershell
rg -n "kLevelUnlockItemsKey|kRealmUnlockItemsKey|kLegendRandomizationKey|legendRandomization\(|Option::LevelUnlocks|Option::RealmUnlocks|m_legendRandomization|onLegendOption" src tests
```

Expected: no output. Fix any leftover by applying the same rule (drop a line that only enabled the option, or delete a test that only asserted the option-off behavior).

---

### Task 5: Update stale comments

**Files:** `src/game/level/TowerAccess.cpp`, `src/game/level/LevelTriggers.cpp`, `src/game/party/PartyPickups.cpp`.

- [ ] **Step 1: TowerAccess.cpp.** Replace

```cpp
 * anyone holds reaching what the gate wants (towerLevelStatus, then the best). With the
 * seed's realm option on, only the gate's realm-unlock item opens it. */
```

with

```cpp
 * anyone holds reaching what the gate wants (towerLevelStatus, then the best). In an
 * Archipelago session only the gate's realm-unlock item opens it. */
```

- [ ] **Step 2: LevelTriggers.cpp.** Replace

```cpp
    // With the seed's realm option on, only the gate's realm-unlock item opens it.
```

with

```cpp
    // In an Archipelago session only the gate's realm-unlock item opens it.
```

and replace the `shouldRefuse` doc comment line

```cpp
 * and is not a realm crystal door that the seed's realm-unlock item (not crystals) opens. */
```

with

```cpp
 * and is not a realm crystal door that the session's realm-unlock item (not crystals) opens. */
```

- [ ] **Step 3: PartyPickups.cpp.** Replace

```cpp
    // The realm's unlock item opens its door when the seed turns realm unlocks on, so there is
    // no "gate opened" notice for reaching the crystal count.
```

with

```cpp
    // In an Archipelago session the realm's unlock item opens its door, so there is no
    // "gate opened" notice for reaching the crystal count.
```

---

### Task 6: Build, fix fallout, and prove each acceptance criterion

**Files:** tests that fail after Task 4 (named by the run).

- [ ] **Step 1: Build the tests.**

```powershell
cmake --build build\windows-ninja-debug --target tests 2>&1 | Select-Object -Last 25
```

Expected: builds clean. A compile error names a leftover removed symbol; apply the Task 4 rule.

- [ ] **Step 2: Run the Archipelago-tagged tests.**

```powershell
& $TESTS "[archipelago]" 2>&1 | Tee-Object build\after-archipelago.log | Select-Object -Last 30
```

Expected: all pass, including the two new `unlock gating ...` tests and the legend tests from Task 3.

- [ ] **Step 3: Triage any failure with this rule only.** Every failure should be an existing test that was written for an Archipelago session with the level or realm option left off (a test that creates a `Seed`, `ModeClient`, or `ClientGuard` in Archipelago mode and then expects vanilla portal or crystal-door behavior).
  - If the test's purpose is to assert the option-off behavior, delete it with `Remove-TestCase`.
  - If the test's purpose is something else (for example shards or runes) and it only fails because portals now need items, give it the item it needs with `Seed::own(...)` or `ArchipelagoClient::ingestItemReceivedForTest(...)` using the item ids already defined in that file.
  - Do not weaken an assertion. Do not touch a test that fails for any other reason; investigate it as a real regression.
  - List every test you deleted or edited in the PR description.

- [ ] **Step 4: Prove each acceptance criterion with a named test.** Run each and confirm it passes:

| Acceptance criterion | Command |
|-|-|
| Legend listed, option off or absent, is scouted | `& $TESTS "legend locations are scoutable when the seed lists them"` |
| Legend swapped and reported when listed | `& $TESTS "legends are replaced when listed"` |
| Unlisted legend stays vanilla | `& $TESTS "legends stay vanilla unless listed"` |
| Portals need their item | `& $TESTS "level unlock items replace the beaten chain, even for the first portal"` |
| Realm doors need their item | `& $TESTS "realm unlock items replace the crystal gate"` |
| No "gate opened" notice | `& $TESTS "the crystal that completes a gate in a level stays quiet"` |
| Retired options ignored | `& $TESTS "unlock gating is on for a whole Archipelago session whatever the slot data says"` |
| Non-Archipelago unchanged | `& $TESTS "unlock gating is off outside Archipelago mode"` and `& $TESTS "without the Archipelago mode selected the realm items are ignored"` |

Tests tagged `[assets]` skip without game data. If any of the rows above reports `skipped`, say so in the PR description instead of counting it as covered.

---

### Task 7: Full verification

- [ ] **Step 1: Run the whole suite and compare with the baseline.**

```powershell
& $TESTS 2>&1 | Tee-Object build\after-full.log | Select-Object -Last 8
```

Expected: no failures beyond those in `build\baseline-full.log`. Gargoyle key, barrel, chest, and shard tests (Spec FR-008) must pass without edits. `git diff --stat -- tests` should show changes only in the files named in Tasks 3 and 4.

- [ ] **Step 2: Format and lint.** The repo has `.clang-format` and `.clang-tidy`.

```powershell
git diff --name-only | Where-Object { $_ -match '\.(cpp|h)$' } | ForEach-Object { clang-format -i $_ }
git diff --stat
```

Expected: no new unrelated diffs from formatting. Run `clang-tidy` on the changed source files with the build's `compile_commands.json` if the repo's CI does (`.github` workflows list the exact command), and fix findings in changed lines.

---

### Task 8: Documentation and handoff

**Files:** `Doc/` entries that describe gating by these options.

- [ ] **Step 1: Find outdated documentation.**

```powershell
rg -n -i "level_unlock_items|realm_unlock_items|legend_randomization|legendRandomization" docs Doc README.md --glob "!Doc/12-21-2026_server-placed-unlocks-and-legends/*"
```

For each hit in a current reference document (not a historical plan), add a one-line note such as "Superseded by GAUNTLETDA-11: the client no longer reads this option; the server always places these locations." Leave historical plans and specs untouched except for a pointer line at the top of `Doc/11-3-2026_archipelago-legend-item-randomization/Spec.md` saying the legend gating rule `eligible = legendRandomizationOn AND validLocations.contains(id)` is replaced by `validLocations.contains(id)` (GAUNTLETDA-11).

- [ ] **Step 2: Squash to one conventional commit and commit.**

```powershell
git add -A src tests Doc
git commit -m "feat: always honor server-placed unlocks and legends" -m "The server always places level unlocks, realm unlocks, and legend items (in their vanilla locations when randomization is off). The client no longer reads level_unlock_items, realm_unlock_items, or legend_randomization. In an Archipelago session portals and realm doors always need their unlock items and legend locations follow the server's list. Breaking: tests that only asserted behavior with those options off were removed (approved by the developer)." -m "Plane: GAUNTLETDA-11"
```

Expected: one commit on `feat/GAUNTLETDA-11-server-placed-unlocks`.

- [ ] **Step 3: QA review and PR.** Per AGENTS.md, run the `qa-review` skill with the acceptance criteria from `Spec.md` section 18, the diff (`git diff Fork/feat/archipelago...HEAD`), and the changed test files. Resolve all critical and high findings, then open the PR against the branch the earlier features were merged into, not the fork's default branch (`main`):

```powershell
gh pr create --fill --repo Levoni/Gauntlet-Dark-Legacy-PC-Port_Archipelago --base feat/archipelago
```

Confirm this base with the developer before running it. The PR description must state: the breaking test change and the list of deleted tests from Task 4 and Task 6; that old-server seeds with the options off are unsupported (Spec D-1); and the QA review counts.

---

## Self-Review

**Spec coverage:** FR-001 to FR-003 are covered by Tasks 1 to 3 (the consumers are unchanged because they read the stamped fields). FR-004 (crystal-count suppression) is covered by the same `realmUnlocks` stamp, with the notice test named in Task 6. FR-005 is covered by the "retired options" test in Task 1. FR-006 is covered by "legends stay vanilla unless listed". FR-007 is covered by the "off outside Archipelago mode" tests. FR-008 is covered by the full run in Task 7. Documentation is Task 8. No gaps found.

**Placeholders:** No TBD or deferred items. Task 6 Step 3 is a rule for fallout that can only be seen after building, with an explicit decision procedure.

**Name consistency:** `progression()` stamps `levelUnlocks` and `realmUnlocks` (Task 1); `ProgressionState::Option` keeps only `Shards` (Task 2); `ProgressionState` tests use `Option::Shards` (Task 4); the legend toggle is removed everywhere (`legendRandomization()`, `m_legendRandomization`, `kLegendRandomizationKey`, `onLegendOption`), and Task 4 Step 9 greps for all of them.

**Known risk:** Task 4 relies on the title text and code snippets as they exist in the working tree on 12-21-2026. If a snippet does not match exactly, the helper throws instead of silently skipping, so the mismatch is visible.
