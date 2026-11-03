# Runestone Location Randomization Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use subagent-driven-development (recommended) to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** In Archipelago runs, replace each standing runestone whose location is in the seed with its assigned item (spec: `Spec.md` in this folder). No location check is sent.

**Architecture:** Before the level's pickups and opponents bind, point the runestone's layout entry at the assigned item's record. The existing loaders then build an ordinary pickup, or for Death the vanilla frozen statue (`OpponentPlacements::load`, woken by `CritterStatues`). No new frozen logic and no change to `PlacedItems`. The client side extends scouting, per-level visiting and art preloading from chests to valid runestone locations.

**Tech Stack:** C++20, Catch2, CMake/Ninja.

---

## Ground rules

- Build tests: `cmake --build build/windows-ninja-debug --target tests` (from a VS developer shell). Run a tag: `build/windows-ninja-debug/tests "[runestone]"`. Run all Archipelago tests: `build/windows-ninja-debug/tests "[archipelago]"`.
- Existing tests are the API contract. If an existing test fails, stop and report it. Do not edit it.
- Commit once, in Task 4, on the current branch (`feat/archipelago`). There is no Jira ticket (developer's decision).
- Facts used below, all verified in the code: the 13 runestone rows are location type 3 in `ArchipelagoLocations.inc`. The Town - Fields runestone is location id `62`, instance `466`, level `LEVELG1`, vanilla record `RUNEC2`. Mausoleum is id `1565`, instance `453`, `LEVELG4`.

## File structure

| File | Change |
|-|-|
| `src/engine/assets/WorldLayout.h/.cpp` | Add `retargetItemInstance` |
| `src/engine/archipelago/ArchipelagoClient.h/.cpp` | Scout valid runestones, add `applyRunestoneOverrides`, include runestones in `assignedRecordNames`, only valid runestones resolve |
| `src/game/world/LevelWorld.h/.cpp` | Add `applyArchipelagoRunestones`, called before `m_placedItems.bind` |
| `tests/engine/assets/WorldLayoutTests.cpp` | Retarget tests |
| `tests/engine/archipelago/ArchipelagoClientTests.cpp` | Runestone client tests |
| `tests/game/world/ArchipelagoLevelWorldTests.cpp` | Real-G1 replacement tests |
| Docs and comments | Two stale "table-only" statements |

---

### Task 1: WorldLayout can retarget an item instance

**Files:**
- Modify: `src/engine/assets/WorldLayout.h` (after `itemInstances()`), `src/engine/assets/WorldLayout.cpp` (after `appendItemInfos`)
- Test: `tests/engine/assets/WorldLayoutTests.cpp`

- [ ] **Step 1: Write the failing test.** Append after the "appended item records" test:

```cpp
TEST_CASE("an item instance can be pointed at another record", "[assets][world][archipelago]") {
    const auto dir = sampleLayout("world-layout-retarget");
    WorldLayout layout;
    REQUIRE(layout.load(dir));
    const ItemInstance before = layout.itemInstances()[1]; // a named chest with minPlayers 12

    std::array<u8, 12> params{};
    params[0] = 1;
    REQUIRE(layout.retargetItemInstance(1, 0, params));
    const ItemInstance& after = layout.itemInstances()[1];
    CHECK(after.info == 0);
    CHECK(after.params[0] == 1);
    CHECK(after.name.empty()); // the old name would pick the old figure
    CHECK(after.position == before.position);
    CHECK(after.rotation == before.rotation);
    CHECK(after.minPlayers == before.minPlayers);

    // Out-of-range indices change nothing.
    CHECK_FALSE(layout.retargetItemInstance(99, 0, params));
    CHECK_FALSE(layout.retargetItemInstance(1, 99, params));
    CHECK_FALSE(layout.retargetItemInstance(1, -1, params));
    CHECK(layout.itemInstances()[1].info == 0);

    REQUIRE(layout.load(dir)); // a reload restores the authored layout
    CHECK(layout.itemInstances()[1].info == before.info);
}
```

Add `#include <array>` at the top if it is not already pulled in.

- [ ] **Step 2: Run it to see it fail.** `cmake --build build/windows-ninja-debug --target tests`. Expected: compile error, `retargetItemInstance` is not a member of `WorldLayout`.

- [ ] **Step 3: Implement.** In `WorldLayout.h`, after `const std::vector<ItemInstance>& itemInstances() const`:

```cpp
    /** Points instance @p index at item record @p info with @p params, and clears its own name
     * (which would otherwise choose the old figure). Position, rotation and minimum players are
     * kept. Returns false, changing nothing, when either index is out of range. load() discards
     * the change. */
    bool retargetItemInstance(usize index, s32 info, const std::array<u8, 12>& params);
```

In `WorldLayout.cpp`, after `appendItemInfos`:

```cpp
bool WorldLayout::retargetItemInstance(usize index, s32 info, const std::array<u8, 12>& params) {
    if (index >= m_itemInstances.size() || info < 0 ||
        static_cast<usize>(info) >= m_itemInfos.size()) {
        return false;
    }
    ItemInstance& instance = m_itemInstances[index];
    instance.info = info;
    instance.params = params;
    instance.name.clear();
    return true;
}
```

- [ ] **Step 4: Run.** Build, then `build/windows-ninja-debug/tests "[assets][world]"`. Expected: all pass.

---

### Task 2: Client scouts and visits valid runestone locations

**Files:**
- Modify: `src/engine/archipelago/ArchipelagoClient.h`, `src/engine/archipelago/ArchipelagoClient.cpp`
- Test: `tests/engine/archipelago/ArchipelagoClientTests.cpp`

- [ ] **Step 1: Write the failing tests.** Append to `ArchipelagoClientTests.cpp`:

```cpp
// --- runestone locations ---------------------------------------------------------------------

namespace {
std::vector<Applied> runRunestones(ArchipelagoClient& client, std::string_view level = "LEVELG1") {
    std::vector<Applied> calls;
    client.applyRunestoneOverrides(level, [&](int64_t instanceId, const ItemMapping& item) {
        calls.push_back({instanceId, item});
        return true;
    });
    return calls;
}

// A client in Archipelago mode that owns slot kTestOwnSlot and is the active session.
void startSeed(ArchipelagoClient& client) {
    client.markActive();
    client.setArchipelagoModeSelected(true);
    client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
}
} // namespace

TEST_CASE("scoutable ids include valid runestone locations", "[archipelago][runestone]") {
    ArchipelagoClient client;
    client.markActive();
    // 62 and 1565 are runestones; 63 is a beat-level row and stays out.
    ArchipelagoClient::ingestValidLocationsForTest("[2, 62, 63, 1565]");
    CHECK(client.scoutableLocationIds() == std::set<int64_t>{2, 62, 1565});
}

TEST_CASE("a valid own-slot runestone assignment is applied to its instance",
          "[archipelago][runestone]") {
    ArchipelagoClient client;
    startSeed(client);
    ArchipelagoClient::ingestValidLocationsForTest("[62, 1565]");
    client.cacheAssignmentForTest(62, "Apple");
    client.cacheAssignmentForTest(1565, "Key"); // LEVELG4, not the level asked for

    const auto calls = runRunestones(client);
    REQUIRE(calls.size() == 1);
    CHECK(calls[0].instanceId == 466);
    CHECK(calls[0].item.recordName == "APPLE");
    CHECK(runRunestones(client, "levelg4").size() == 1); // level match ignores case
}

TEST_CASE("runestones stay vanilla unless the seed lists them", "[archipelago][runestone]") {
    ArchipelagoClient client;
    startSeed(client);
    client.cacheAssignmentForTest(62, "Apple");
    CHECK(runRunestones(client).empty()); // no valid-location data received

    ArchipelagoClient::ingestValidLocationsForTest("[2]"); // data, but not this runestone
    CHECK(runRunestones(client).empty());
    CHECK(client.assignedRecordNames("LEVELG1").empty());

    ArchipelagoClient::ingestValidLocationsForTest("not json");
    CHECK(runRunestones(client).empty());
}

TEST_CASE("runestones skip foreign, unknown and missing assignments", "[archipelago][runestone]") {
    ArchipelagoClient client;
    startSeed(client);
    ArchipelagoClient::ingestValidLocationsForTest("[62]");
    CHECK(runRunestones(client).empty()); // no assignment yet

    client.cacheAssignmentForTest(62, "Key", ArchipelagoClient::kTestOwnSlot + 1);
    CHECK(runRunestones(client).empty()); // another player's item

    client.cacheAssignmentForTest(62, "Not An Item");
    CHECK(runRunestones(client).empty());
}

TEST_CASE("runestone overrides are a no-op without the mode or an empty callback",
          "[archipelago][runestone]") {
    ArchipelagoClient client;
    client.markActive();
    client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
    ArchipelagoClient::ingestValidLocationsForTest("[62]");
    client.cacheAssignmentForTest(62, "Apple");
    CHECK(runRunestones(client).empty()); // mode not selected

    client.setArchipelagoModeSelected(true);
    CHECK_NOTHROW(client.applyRunestoneOverrides("LEVELG1", {}));
}

TEST_CASE("chest overrides ignore runestone assignments", "[archipelago][runestone]") {
    ArchipelagoClient client;
    startSeed(client);
    ArchipelagoClient::ingestValidLocationsForTest("[62]");
    client.cacheAssignmentForTest(62, "Apple");
    CHECK(runOverrides(client).empty());
}

TEST_CASE("assignedRecordNames also lists valid runestone records", "[archipelago][runestone]") {
    ArchipelagoClient client;
    startSeed(client);
    ArchipelagoClient::ingestValidLocationsForTest("[62]");
    client.cacheAssignmentForTest(1, "Apple");       // a chest, valid-list independent
    client.cacheAssignmentForTest(62, "Rune B1");
    const std::vector<std::string> expected{"APPLE", "RUNEB1"};
    CHECK(client.assignedRecordNames("LEVELG1") == expected);
}
```

- [ ] **Step 2: Run to see it fail.** Build. Expected: compile error, no member `applyRunestoneOverrides`.

- [ ] **Step 3: Edit `ArchipelagoClient.h`.**

Replace the type-constant comment on line 24-26:

```cpp
/** LocationInfo::type values. Chests and runestones take part in item swapping; the rest are
 * table-only.
```

Keep the following comment lines and constants as they are. In the `requestChestLocationScouts` and `scoutableLocationIds` doc comments, change "chest locations" to "chest and runestone locations". After `applyChestOverrides`, add:

```cpp
    /**
     * Like applyChestOverrides, for the standing runestones of levelName. Only runestone
     * locations the seed reported as valid are resolved; any other stays vanilla. Calls applyOne
     * with the runestone's ItemInstance id and the item to put there.
     */
    void applyRunestoneOverrides(std::string_view levelName, const ChestOverrideFn& applyOne);
```

Update the `assignedRecordNames` comment: "assigned to our own chests and valid runestones in levelName". Replace the private `forEachLevelLocation` declaration and its comment with:

```cpp
    // Visits every location of levelName and the given type (case-insensitive) with its resolved
    // item (nullptr when vanilla or slot < 0); the one resolution shared by the apply passes and
    // assignedRecordNames. A runestone the seed did not list resolves to nullptr.
    void forEachLevelLocation(std::string_view levelName, int32_t type, int slot, bool logSkips,
                              const std::function<void(const std::string&, const LocationInfo&,
                                                       const ItemMapping*)>& visit) const;
    // The apply pass shared by chests and runestones; label names the kind in the summary log.
    void applyOverrides(std::string_view levelName, int32_t type, std::string_view label,
                        const ChestOverrideFn& applyOne);
```

- [ ] **Step 4: Edit `ArchipelagoClient.cpp`.**

In `scoutableLocationIds`, change the condition to:

```cpp
        const bool swappable =
            info.type == kLocationTypeChest || info.type == kLocationTypeRunestone;
        if (swappable && m_validLocations.contains(info.archipelagoId)) {
```

Replace `applyChestOverrides` (whole function) with:

```cpp
void ArchipelagoClient::applyChestOverrides(std::string_view levelName,
                                           const ChestOverrideFn& applyOne) {
    applyOverrides(levelName, kLocationTypeChest, "Chest", applyOne);
}

void ArchipelagoClient::applyRunestoneOverrides(std::string_view levelName,
                                               const ChestOverrideFn& applyOne) {
    applyOverrides(levelName, kLocationTypeRunestone, "Runestone", applyOne);
}

void ArchipelagoClient::applyOverrides(std::string_view levelName, int32_t type,
                                       std::string_view label, const ChestOverrideFn& applyOne) {
    if (!m_archipelagoModeSelected || !applyOne || levelName.empty()) {
        return;
    }
    pollScouts(); // last-chance trigger; no-op unless initialized and authenticated

    const int slot = ownSlot();
    if (slot < 0 && !m_loggedUnknownSlot) {
        m_loggedUnknownSlot = true;
        log::info("Archipelago: Own slot unknown; swapped items stay vanilla");
    }

    int applied = 0;
    int vanilla = 0;
    forEachLevelLocation(
        levelName, type, slot, true,
        [&](const std::string& name, const LocationInfo& location, const ItemMapping* item) {
            if (item != nullptr && applyOne(location.localGameInstanceId, *item)) {
                ++applied;
                return;
            }
            if (item != nullptr) {
                log::trace("Archipelago: {} kept vanilla (not in level)", name);
            }
            ++vanilla;
        });
    log::info("Archipelago: {} overrides applied={} vanilla={}", label, applied, vanilla);
}
```

Replace `forEachLevelLocation` with:

```cpp
void ArchipelagoClient::forEachLevelLocation(
    std::string_view levelName, int32_t type, int slot, bool logSkips,
    const std::function<void(const std::string&, const LocationInfo&, const ItemMapping*)>& visit)
    const {
    for (const auto& [name, location] : LOCATION_NAME_TO_ID) {
        if (location.type != type) {
            continue; // another kind of location; barrels are not item-swapped yet
        }
        if (!equalsIgnoreCase(location.level, levelName)) {
            continue; // belongs to another level; not counted as vanilla
        }
        if (type == kLocationTypeRunestone && !isValidLocation(location.archipelagoId)) {
            if (logSkips) {
                log::trace("Archipelago: {} kept vanilla (not in this seed)", name);
            }
            visit(name, location, nullptr);
            continue;
        }
        visit(name, location, slot < 0 ? nullptr : resolveOverride(location, slot, logSkips));
    }
}
```

In `assignedRecordNames`, replace the single `forEachLevelLocation(...)` call with a loop over both kinds:

```cpp
    // Silent: this pre-pass picks the art to load; the apply passes log the outcomes.
    for (const int32_t type : {kLocationTypeChest, kLocationTypeRunestone}) {
        forEachLevelLocation(levelName, type, slot, false,
                             [&](const std::string&, const LocationInfo&, const ItemMapping* item) {
                                 if (item != nullptr) {
                                     names.push_back(item->recordName);
                                 }
                             });
    }
```

(The `std::ranges::sort` and `unique` after it stay.) In `requestChestLocationScouts`, change the info log to `"Archipelago: Requested scouts for {} chest and runestone locations"` and the trace log to `"No valid locations to scout"`. In `pollScouts`, change the warning to `"Archipelago: Seed reported no valid chest or runestone locations (slot data '{}'); items stay vanilla"`.

- [ ] **Step 5: Run.** Build, then `build/windows-ninja-debug/tests "[archipelago]"`. Expected: the new `[runestone]` cases pass and every existing `[archipelago]` case still passes unedited.

---

### Task 3: LevelWorld replaces the runestone before pickups and opponents bind

**Files:**
- Modify: `src/game/world/LevelWorld.h` (private, next to `appendArchipelagoItems`), `src/game/world/LevelWorld.cpp`
- Test: `tests/game/world/ArchipelagoLevelWorldTests.cpp`

Mapping of assigned item to record: ordinary items use their own record; **Time Bomb becomes `GAPPLE`** (Rotten Apple); **Death stays `DEATH`**, which the vanilla loader stands as a frozen statue (its first parameter, the strength, is 0, so it sleeps); a **Scroll** needs page 1 in its first parameter; progression items already map to `APPLE`.

- [ ] **Step 1: Write the failing tests.** Add to `ArchipelagoLevelWorldTests.cpp`, inside the anonymous namespace after `RealG1`:

```cpp
/** Loads the real G1 with one assignment for its runestone: location 62, layout instance 466,
 * vanilla record RUNEC2. */
struct RunestoneG1 {
    static constexpr usize kInstance = 466;

    ArchipelagoClient client;
    test::FakeRenderDevice device;
    LevelWorld world;

    RunestoneG1(const std::filesystem::path& root, std::string_view item, bool listed = true,
                int player = ArchipelagoClient::kTestOwnSlot) {
        ArchipelagoClient::resetSessionForTest();
        client.markActive();
        client.setArchipelagoModeSelected(true);
        client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
        if (listed) {
            ArchipelagoClient::ingestValidLocationsForTest("[62]");
        }
        if (!item.empty()) {
            client.cacheAssignmentForTest(62, std::string(item), player);
        }
        LevelCatalog catalog;
        REQUIRE(catalog.load(root));
        REQUIRE(world.load(device, root, *catalog.byName("G1")));
    }

    /** The record the runestone's layout entry now names. */
    std::string record() const {
        const auto& layout = world.layout();
        return layout.itemInfos()[static_cast<usize>(layout.itemInstances()[kInstance].info)].name;
    }

    /** The placed pickup standing for the runestone's layout entry, or null. */
    const PlacedItems::Item* pickup() const {
        const PlacedItems& placed = world.placedItems();
        for (usize i = 0; i < placed.size(); ++i) {
            if (placed.item(i).instance == static_cast<s32>(kInstance)) {
                return &placed.item(i);
            }
        }
        return nullptr;
    }
};
```

and these cases at the end of the file:

```cpp
TEST_CASE("a listed runestone becomes its assigned pickup", "[archipelago][levelworld][runestone]") {
    const auto root = realRoot();
    SECTION("an ordinary item") {
        RunestoneG1 g1(root, "Apple");
        CHECK(g1.record() == "APPLE");
        const auto* pickup = g1.pickup();
        REQUIRE(pickup != nullptr);
        CHECK(pickup->name == "APPLE");
        CHECK(pickup->subtype == 3);
    }
    SECTION("a rune whose art lives in another realm's archive") {
        RunestoneG1 g1(root, "Rune B1");
        CHECK(g1.record() == "RUNEB1");
        REQUIRE(g1.pickup() != nullptr);
        CHECK(g1.pickup()->name == "RUNEB1");
    }
    SECTION("a progression item stands in as an Apple") {
        RunestoneG1 g1(root, "Mirror Shard - Town");
        CHECK(g1.record() == "APPLE");
        CHECK(g1.pickup() != nullptr);
    }
    SECTION("a scroll opens at its first page") {
        RunestoneG1 g1(root, "Scroll");
        REQUIRE(g1.pickup() != nullptr);
        CHECK(g1.pickup()->value == 1);
    }
}

TEST_CASE("a Time Bomb on a runestone becomes a Rotten Apple", "[archipelago][levelworld][runestone]") {
    RunestoneG1 g1(realRoot(), "Time Bomb");
    CHECK(g1.record() == "GAPPLE");
    REQUIRE(g1.pickup() != nullptr);
    CHECK(g1.pickup()->name == "GAPPLE");
}

TEST_CASE("Death on a runestone leaves the vanilla placed-enemy loader to stand it",
          "[archipelago][levelworld][runestone]") {
    RunestoneG1 g1(realRoot(), "Death");
    CHECK(g1.record() == "DEATH");
    const auto& infos = g1.world.layout().itemInfos();
    const auto& instance = g1.world.layout().itemInstances()[RunestoneG1::kInstance];
    CHECK(infos[static_cast<usize>(instance.info)].type == ItemInfo::kPlacedEnemy);
    CHECK(instance.params[0] == 0); // strength 0: the frozen statue
    CHECK(g1.pickup() == nullptr);  // no pickup remains
}

TEST_CASE("a runestone stays vanilla when it cannot be replaced", "[archipelago][levelworld][runestone]") {
    const auto root = realRoot();
    SECTION("not listed in the seed") {
        RunestoneG1 g1(root, "Apple", false);
        CHECK(g1.record() == "RUNEC2");
        CHECK(g1.pickup() != nullptr);
    }
    SECTION("another player's item") {
        RunestoneG1 g1(root, "Apple", true, ArchipelagoClient::kTestOwnSlot + 1);
        CHECK(g1.record() == "RUNEC2");
    }
    SECTION("no assignment yet") {
        RunestoneG1 g1(root, "");
        CHECK(g1.record() == "RUNEC2");
    }
    SECTION("Archipelago mode off") {
        RealG1 g1(root, nullptr);
        const auto& layout = g1.world.layout();
        CHECK(layout.itemInfos()[static_cast<usize>(layout.itemInstances()[466].info)].name ==
              "RUNEC2");
    }
}
```

- [ ] **Step 2: Run to see it fail.** Build, then `build/windows-ninja-debug/tests "[runestone]"`. Expected: the replacement cases fail (`record()` still `RUNEC2`); the vanilla cases pass.

- [ ] **Step 3: Declare in `LevelWorld.h`**, after `void appendArchipelagoItems();`:

```cpp
    /** Points the level's listed, assigned runestones at the Archipelago items placed there. Runs
     * after the art loads and before pickups and opponents bind. */
    void applyArchipelagoRunestones();
    bool replaceRunestone(int64_t instance, const archipelago::ItemMapping& item);
```

- [ ] **Step 4: Implement in `LevelWorld.cpp`**, after `appendArchipelagoItems`:

```cpp
void LevelWorld::applyArchipelagoRunestones() {
    auto* const client = archipelago::ArchipelagoClient::current();
    if (m_archipelagoBase < 0 || client == nullptr) {
        return;
    }
    client->applyRunestoneOverrides(
        m_ref.directoryName(), [&](int64_t instance, const archipelago::ItemMapping& item) {
            return replaceRunestone(instance, item);
        });
}

bool LevelWorld::replaceRunestone(int64_t instance, const archipelago::ItemMapping& item) {
    const auto& instances = m_layout.itemInstances();
    const auto& infos = m_layout.itemInfos();
    if (instance < 0 || static_cast<usize>(instance) >= instances.size()) {
        return false;
    }
    const s32 vanilla = instances[static_cast<usize>(instance)].info;
    if (vanilla < 0 || static_cast<usize>(vanilla) >= infos.size() ||
        infos[static_cast<usize>(vanilla)].type != ItemInfo::kPowerup ||
        infos[static_cast<usize>(vanilla)].subtype != ItemInfo::kRunestone) {
        log::warn("Level: instance {} is not a runestone; it stays vanilla", instance);
        return false;
    }
    // A Time Bomb cannot lie on the floor: a Rotten Apple stands in for it.
    const std::string_view recordName = item.recordName == "TIMEBOMB" ? "GAPPLE" : item.recordName;
    const s32 record = archipelagoRecord(recordName);
    if (record < 0 || !archipelagoArtReachable(recordName)) {
        log::warn("Level: runestone {} stays vanilla; {} is unavailable", instance, recordName);
        return false;
    }
    std::array<u8, 12> params{};
    if (recordName == "SCROLL") {
        params[0] = 1; // a scroll's page counts from one
    }
    if (!m_layout.retargetItemInstance(static_cast<usize>(instance), record, params)) {
        return false;
    }
    const auto* const location = archipelago::ArchipelagoClient::findLocation(
        m_ref.directoryName(), instance);
    log::info("Archipelago: {} replaced {} with {} [{}]",
              location != nullptr ? location->name : std::format("{} runestone {}", m_ref.directoryName(), instance),
              infos[static_cast<usize>(vanilla)].name, item.name, recordName);
    return true;
}
```

Call it in `LevelWorld::load`, directly after `loadArchipelagoArt(unpackedRoot, archives);` and before `m_placedItems.bind(...)`:

```cpp
    applyArchipelagoRunestones();
```

Add `#include <array>` and `#include <format>` to `LevelWorld.cpp` if absent. Also update the comment in `loadArchipelagoArt` ("Chests in this level may hold runestones") to "Chests and runestone spots in this level may hold runestones".

- [ ] **Step 5: Run.** Build, then `build/windows-ninja-debug/tests "[runestone]"` then `"[archipelago]"`. Expected: all pass, including the unchanged existing cases (`ArchipelagoLevelWorldTests`, `ChestsArchipelagoTests`, `ArchipelagoLevelFixturesTests`).

---

### Task 4: Docs, full verification and commit

**Files:**
- Modify: `Doc/10-31-2026_archipelago-progression-items-locations/Spec.md` (line 139 area), this folder's docs

- [ ] **Step 1: Fix the stale spec text.** In `Doc/10-31-2026_archipelago-progression-items-locations/Spec.md`, line 139 says gargoyle keys, "Like runestones and legend items, ... are table-only". Change "Like runestones and legend items, they are" to "Like legend items, they are" and append "Runestones are item-swapped, see `Doc/11-2-2026_runestone-location-randomization/Spec.md`." Line 142 ("Types 5 and 6 are not chest locations") stays.

- [ ] **Step 2: Format.** Run clang-format over the touched C++ files, for example `clang-format -i src/engine/assets/WorldLayout.cpp src/engine/assets/WorldLayout.h src/engine/archipelago/ArchipelagoClient.cpp src/engine/archipelago/ArchipelagoClient.h src/game/world/LevelWorld.cpp src/game/world/LevelWorld.h tests/engine/assets/WorldLayoutTests.cpp tests/engine/archipelago/ArchipelagoClientTests.cpp tests/game/world/ArchipelagoLevelWorldTests.cpp`. Rebuild.

- [ ] **Step 3: Full test run.** `ctest --preset windows-ninja-debug`. Expected: all pass. Existing tests must be unedited (`git diff --stat -- tests` shows only additions in the three test files above).

- [ ] **Step 4: Manual check in the game (cannot be automated here).** Connect to an Archipelago seed that lists the Town - Fields runestone, then load Town - Fields. Confirm: the runestone is replaced; collecting it grants no rune; a Death assignment shows a Death statue that wakes when you approach or touch it; a Time Bomb assignment shows a Rotten Apple. Check the log for `Archipelago: Town - Fields - Runestone replaced RUNEC2 with ...`. Also confirm the other 12 runestone levels load and that rune hints and the level exit speech still work in a level where the runestone was replaced (spec AC-16).

- [ ] **Step 5: Commit on the current branch.**

```
git add Doc/11-2-2026_runestone-location-randomization Doc/10-31-2026_archipelago-progression-items-locations/Spec.md src/engine/assets/WorldLayout.h src/engine/assets/WorldLayout.cpp src/engine/archipelago/ArchipelagoClient.h src/engine/archipelago/ArchipelagoClient.cpp src/game/world/LevelWorld.h src/game/world/LevelWorld.cpp tests/engine/assets/WorldLayoutTests.cpp tests/engine/archipelago/ArchipelagoClientTests.cpp tests/game/world/ArchipelagoLevelWorldTests.cpp
git commit -m "feat: randomize standing runestones from Archipelago assignments" -m "Replaces each seed-listed runestone with its assigned item. No location check is sent. No Jira ticket for this work."
```

---

## Self-review against the spec

| Spec item | Covered by |
|-|-|
| FR-001, FR-010 (valid only, else vanilla) | Task 2 `forEachLevelLocation` validity check; Task 3 vanilla cases |
| FR-002 (scout runestones) | Task 2 `scoutableLocationIds` |
| FR-003 to FR-005 (replace, keep position and visibility, no vanilla rune) | Task 1 keeps position, rotation, minPlayers; Task 3 retarget |
| FR-006, FR-007 (ordinary and progression items) | Task 3 tests (Apple, Rune B1, shard, Scroll) |
| FR-008 (frozen Death, vanilla behavior) | Task 3 Death case, vanilla `OpponentPlacements::load`; Task 4 manual check |
| FR-009 (Time Bomb to Rotten Apple) | Task 3 `replaceRunestone`, test |
| FR-011, FR-012 (mode off, chests unchanged) | Task 2 chest test, Task 3 "mode off", unedited existing tests |
| Journey E (duplicate rune), AC-10 to AC-12 | Unchanged vanilla pickup rules; nothing sends a check. No new code. |
| AC-15, AC-16 (rewind, hints, exit speech) | Layout change precedes binding, so existing checkpoint code applies unchanged. Task 4 manual check for hints and speech. |

Known limit: if the vanilla opponent loader cannot stand a Death, it logs and no runestone remains (spec section 10).
