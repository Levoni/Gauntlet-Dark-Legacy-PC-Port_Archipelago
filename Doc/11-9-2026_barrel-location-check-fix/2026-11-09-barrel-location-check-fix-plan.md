# Barrel Location Check Fix Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Collecting the item dropped by a randomized item-holding barrel sends that barrel's Archipelago location check, once.

**Architecture:** A broken barrel drops its item as a new floor pickup that carries no layout instance, so the pickup-taken step cannot find a location. Follow the chest precedent (`Chests::hold` / `instanceHolding`): the barrel records the placed-item number of its drop (`Barrel::released`), and `reportTakenLocation` asks the barrels which barrel dropped the taken pickup. `released` is barrel state, so it is rewound with the barrels (checkpoint and packet code carry it). A fixed-after-bind list records which barrels the seed swapped, so a listed barrel that stayed vanilla reports with `obtained = false` (Spec A2).

**Tech Stack:** C++20, Catch2, CMake presets (`windows-ninja-debug`). Spec: `Spec.md` in this folder. Commands and pitfalls: `Doc/verification-reference.md` (read it, do not re-discover).

---

## Ground rules (from `AGENTS.md`, `Doc/verification-reference.md`)

- **Existing tests are the API contract.** Do not edit, delete, skip or weaken any existing test. Only add tests. Adding a test case to `tests/game/level/BreakablesArchipelagoTests.cpp` is allowed (additive). If an existing test fails because of this change, stop and ask the user to reply "I UNDERSTAND — this is a breaking change."
- **Jira:** the user confirmed there is no ticket. Commits carry no `Jira:` trailer. Branch: `feat/archipelago`. Commit only when the user has authorized commits; stage files by name, never `git add .`.
- **Build/test through the wrapper**, and judge success by the captured `$LASTEXITCODE`, never the tool's own "Exit Code" line (verification-reference §1, §3, §10, §13).
- **Batch header edits** before the first build: `Breakables.h` is the only header that changes (small fan-out, §13).
- **Never run clang-format on `CMakeLists.txt`** (§14).

Build command used throughout (run from the repository root):

```powershell
$o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
$o | Select-String -Pattern "error|FAILED|LNK" | Select-Object -First 30
$o | Select-Object -Last 2
"exit=$LASTEXITCODE"
```

Test command (one tag per call, §11):

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[barrel]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed"
```

## Acceptance-criteria test map (Spec Section 18)

| AC | Test | Where |
|-|-|-|
| AC-1 | `a broken barrel's item reports the barrel's location when taken` | new `ArchipelagoBarrelCheckTests.cpp` |
| AC-2 | Echo is suppressed by `checkLevelLocation(..., obtained = true)` for swapped barrels (existing `checkLocation` tests cover the client side). The `obtained` argument is `swapped(instance)`, unit-tested in Task 1. Manual confirmation in Task 4. | Task 1 unit test, Task 4 manual |
| AC-3 | Same test: taking again sends nothing more | new test file |
| AC-4 | `barrel randomization turned off after the bind sends nothing` | new test file |
| AC-5 | `a barrel that is no longer a valid location sends nothing` | new test file |
| AC-6 | `a barrel taken while not connected gives the item and sends nothing` | new test file |
| AC-7 | `a broken barrel whose item is left lying reports nothing` | new test file |
| AC-8 | `a second party member taking the item reports the check` | new test file |
| AC-9 | Existing suites `[archipelago]`, `[pickups]` pass unchanged | Task 4 |
| AC-10 | `a barrel's released pickup survives a checkpoint round trip` | Task 2 |
| AC-11 | Manual run against a server | Task 4 |

## File structure

| File | Change | Responsibility |
|-|-|-|
| `src/game/level/Breakables.h` | modify | `Barrel::released`, `swapped`, `noteReleased`, `instanceReleasing`, `m_swapped` |
| `src/game/level/Breakables.cpp` | modify | implement the above; record swaps; reset on `clear()` |
| `tests/game/level/BreakablesCheckpoint.h` | modify | `Barrel::released` |
| `tests/game/level/BreakablesCheckpoint.cpp` | modify | compare, capture, validate, restore `released` |
| `tests/game/rollback/StageStatePacket.cpp` | modify | serialize `released` |
| `src/game/level/LevelFixtures.cpp` | modify | tie the dropped pickup to its barrel in `releaseBarrelContents` |
| `src/game/party/PartyPickups.cpp` | modify | report the barrel's location when its pickup is taken |
| `tests/game/level/BreakablesArchipelagoTests.cpp` | modify (add cases) | unit and checkpoint tests |
| `tests/game/scenes/ArchipelagoBarrelCheckTests.cpp` | create | scene tests, break a barrel and take the item |
| `tests/CMakeLists.txt` | modify (one line) | register the new test file |

---

### Task 1: Barrel remembers its drop and whether it was swapped

**Files:**
- Modify: `src/game/level/Breakables.h` (struct `Barrel` ~line 64-88, after `applyArchipelagoItem` ~line 104, private members ~line 158)
- Modify: `src/game/level/Breakables.cpp` (`applyArchipelagoItem` ~line 266-280, `clear()` ~line 149-157)
- Test: `tests/game/level/BreakablesArchipelagoTests.cpp`

- [ ] **Step 1: Write the failing tests**

In `tests/game/level/BreakablesArchipelagoTests.cpp` add `#include <optional>` after `#include <string_view>`, then add these cases inside the anonymous namespace after the last `TEST_CASE` (before `} // namespace`):

```cpp
TEST_CASE("a swapped barrel reports as swapped and the others do not", "[barrel][breakables]") {
    Fixture f("barrel-ap-swapped");
    CHECK_FALSE(f.barrels.swapped(1));
    REQUIRE(f.barrels.applyArchipelagoItem(1, 7, 0));
    CHECK(f.barrels.swapped(1));
    CHECK_FALSE(f.barrels.swapped(5));                    // a holding barrel left vanilla
    CHECK_FALSE(f.barrels.applyArchipelagoItem(0, 7, 0)); // a plain barrel is refused
    CHECK_FALSE(f.barrels.swapped(0));
}

TEST_CASE("a holding barrel remembers the pickup it dropped", "[barrel][breakables]") {
    Fixture f("barrel-ap-released");
    const usize holding = indexOfInstance(f.barrels, 1);
    CHECK(f.barrels.barrel(holding).released == -1);
    CHECK_FALSE(f.barrels.instanceReleasing(4).has_value());
    f.barrels.noteReleased(holding, 4);
    CHECK(f.barrels.barrel(holding).released == 4);
    CHECK(f.barrels.instanceReleasing(4) == std::optional<s32>{1});
    CHECK_FALSE(f.barrels.instanceReleasing(5).has_value());
}

TEST_CASE("only an item-holding barrel remembers a drop", "[barrel][breakables]") {
    Fixture f("barrel-ap-released-plain");
    const usize plain = indexOfInstance(f.barrels, 0);
    f.barrels.noteReleased(plain, 4);
    f.barrels.noteReleased(f.barrels.size(), 4); // out of range: ignored
    CHECK(f.barrels.barrel(plain).released == -1);
    CHECK_FALSE(f.barrels.instanceReleasing(4).has_value());
}
```

- [ ] **Step 2: Run the build to verify it fails**

Run the build command. Expected red: `C2039`/`C2065` ("`swapped`", "`noteReleased`", "`released`" is not a member), `exit=2` (verification-reference §10).

- [ ] **Step 3: Write the minimal implementation**

`src/game/level/Breakables.h`:

1. In `struct Barrel`, add the last member after `ItemSupport support;` and change the visitor count from 17 to 18:

```cpp
        ItemSupport support;
        s32 released = -1; ///< placed item number of what it dropped, once it broke
        bool operator==(const Barrel&) const = default;
        template <class Visitor>
        friend void visitNativeState(Visitor& visitor, const Barrel& value) {
            visitor.template fields<18>(value);
        }
```

2. After the declaration of `applyArchipelagoItem` (and before `const Barrel& barrel(usize index) const`), add:

```cpp
    /** Whether applyArchipelagoItem replaced the contents of the barrel whose ItemInstance
     * index is @p instance. Fixed once the level is bound, so it is not rewind state. */
    bool swapped(s32 instance) const;
    /** Records that the item-holding barrel at roster @p index dropped placed item number
     * @p item (what it released lies on the floor until taken). Ignored for an out-of-range
     * index or a barrel that holds no item. */
    void noteReleased(usize index, usize item);
    /** The ItemInstance index of the barrel that dropped placed item number @p item, or nullopt
     * when no barrel did. A taken barrel pickup reports its barrel's location through this. */
    std::optional<s32> instanceReleasing(usize item) const;
```

3. In the private section, next to `std::vector<ItemInfo> m_infos;`, add:

```cpp
    std::vector<s32> m_swapped; ///< ItemInstance indices Archipelago replaced; fixed after bind
```

`src/game/level/Breakables.cpp`:

1. In `applyArchipelagoItem`, record the swap before returning true:

```cpp
        barrel.contents = record;
        barrel.count = count;
        m_swapped.push_back(instance);
        return true;
```

2. In `clear()`, after `m_infos.clear();` add `m_swapped.clear();`.

3. After `applyArchipelagoItem` add:

```cpp
bool Breakables::swapped(s32 instance) const {
    return std::ranges::find(m_swapped, instance) != m_swapped.end();
}

void Breakables::noteReleased(usize index, usize item) {
    if (index >= m_sim.barrels.size() ||
        m_sim.barrels[index].kind != BreakableStrike::Kind::Holding) {
        return;
    }
    m_sim.barrels[index].released = static_cast<s32>(item);
}

std::optional<s32> Breakables::instanceReleasing(usize item) const {
    for (const Barrel& barrel : m_sim.barrels) {
        if (barrel.released >= 0 && static_cast<usize>(barrel.released) == item) {
            return barrel.instance;
        }
    }
    return std::nullopt;
}
```

(`<algorithm>` is already used in this file; add `#include <algorithm>` if the build says otherwise.)

- [ ] **Step 4: Run the tests to verify they pass**

Run the build command (expect `exit=0`, `Linking CXX executable bin\tests.exe`). Then:

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[barrel][breakables]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed"
```

Expected: `All tests passed`, `exit=0`. If `[breakables]` rejects `fields<18>`, `Barrel` has a different member count than 18: count the members of `struct Barrel` and set `fields<N>` to that count.

- [ ] **Step 5: Commit** (only when the user has authorized commits)

```powershell
git add src/game/level/Breakables.h src/game/level/Breakables.cpp tests/game/level/BreakablesArchipelagoTests.cpp
git commit -m "fix: remember which pickup a barrel dropped and whether it was swapped"
```

---

### Task 2: Carry `released` through barrel checkpoint and packet state

**Files:**
- Modify: `tests/game/level/BreakablesCheckpoint.h` (struct `Barrel`, after `Support support;`)
- Modify: `tests/game/level/BreakablesCheckpoint.cpp` (`barrelValues` ~line 71, `State::valid` ~line 130, `checkpoint()` ~line 187, `prepareRestore` ~line 226)
- Modify: `tests/game/rollback/StageStatePacket.cpp` (~line 690)
- Test: `tests/game/level/BreakablesArchipelagoTests.cpp`

- [ ] **Step 1: Write the failing test**

In `BreakablesArchipelagoTests.cpp` add `#include "game/level/BreakablesCheckpoint.h"` after `#include "game/level/Breakables.h"`, and add before `} // namespace`:

```cpp
TEST_CASE("a barrel's released pickup survives a checkpoint round trip",
          "[barrel][breakables][checkpoint]") {
    Fixture f("barrel-ap-checkpoint");
    BreakablesCheckpoint owner{f.barrels};
    const usize holding = indexOfInstance(f.barrels, 1);
    const auto before = owner.checkpoint();
    REQUIRE(before);
    f.barrels.noteReleased(holding, 4);
    const auto released = owner.checkpoint();
    REQUIRE(released);
    CHECK(released->barrels[holding].released == 4);
    CHECK_FALSE(*released == *before);
    REQUIRE(owner.restore(*before));
    CHECK_FALSE(f.barrels.instanceReleasing(4).has_value());
    REQUIRE(owner.restore(*released));
    CHECK(f.barrels.instanceReleasing(4) == std::optional<s32>{1});
}
```

If `owner.checkpoint()` returns `nullopt` in this fixture (it has no collision), copy the `Fixture` setup from `tests/game/level/BreakablesCheckpointTests.cpp` lines 33-78 into this case instead.

- [ ] **Step 2: Run the build to verify it fails**

Build command. Expected red: `C2039` (`released` is not a member of `BreakablesCheckpoint::Barrel`), `exit=2`.

- [ ] **Step 3: Write the minimal implementation**

`tests/game/level/BreakablesCheckpoint.h`, in `struct Barrel`, after `Support support;`:

```cpp
        Support support;
        s32 released = -1;
        bool operator==(const Barrel& /*other*/) const;
```

`tests/game/level/BreakablesCheckpoint.cpp`:

1. `barrelValues` tuple, add `value.released` at the end:

```cpp
                    value.gone, value.radius, value.height, value.collisionOffset, value.figure,
                    value.support, value.released);
```

2. In `State::valid()`, extend the barrel check by adding `barrel.released < -1 ||` just before `!barrel.figure.valid()`:

```cpp
            barrel.released < -1 || !barrel.figure.valid() || !shapeValid(barrel.box) ||
            !barrel.support.valid() || (!collision && barrel.support.object >= 0)) {
```

(this replaces the existing lines `!barrel.figure.valid() || !shapeValid(barrel.box) || !barrel.support.valid() ||` and `(!collision && barrel.support.object >= 0)) {`).

3. In `checkpoint()`, the aggregate is initialised in member order; append `source.released` after the support braces:

```cpp
             source.box,
             {support.m_object, support.m_local, support.m_boxOffset, support.m_boxYaw},
             source.released});
```

4. In `prepareRestore`, after `barrel.support.m_boxYaw = saved.support.boxYaw;` add `barrel.released = saved.released;`.

`tests/game/rollback/StageStatePacket.cpp`, extend the `BreakablesCheckpoint::Barrel` field list:

```cpp
               v.collisionOffset, v.figure, v.box, v.support, v.released);
```

- [ ] **Step 4: Run the tests to verify they pass**

Build command (`exit=0`). Then run each in its own call:

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[barrel]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed"
```

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[breakables]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed"
```

Then find and run the packet and rewind tests that cover stage state:

```powershell
build\windows-ninja-debug\bin\tests.exe --list-tests "*stage state*" | Select-Object -First 20
```

Run `tests.exe "*stage state*"` (or the tag the listing shows). Expected: all pass. If a packet test pins exact bytes of the old layout, that is a contract test: stop and ask the user for "I UNDERSTAND — this is a breaking change." before touching it.

- [ ] **Step 5: Commit** (only when authorized)

```powershell
git add tests/game/level/BreakablesCheckpoint.h tests/game/level/BreakablesCheckpoint.cpp tests/game/rollback/StageStatePacket.cpp tests/game/level/BreakablesArchipelagoTests.cpp
git commit -m "test: carry a barrel's released pickup through checkpoint and packet state"
```

---

### Task 3: Tie the drop to its barrel and report it when taken

**Files:**
- Modify: `src/game/level/LevelFixtures.cpp` (`releaseBarrelContents`, ~line 1238-1269)
- Modify: `src/game/party/PartyPickups.cpp` (`reportTakenLocation` ~line 127, call sites ~line 414 and ~line 430)
- Create: `tests/game/scenes/ArchipelagoBarrelCheckTests.cpp`
- Modify: `tests/CMakeLists.txt` (add one line after `game/scenes/PartyPickupsArchipelagoTests.cpp`, ~line 603)

- [ ] **Step 1: Write the failing tests**

Create `tests/game/scenes/ArchipelagoBarrelCheckTests.cpp`:

```cpp
#include <array>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "engine/archipelago/ArchipelagoClient.h"
#include "engine/core/Types.h"

#include "../../engine/world/SampleLevel.h"
#include "FakeRenderDevice.h"
#include "TestSupport.h"
#include "game/level/LevelFixtures.h"
#include "game/level/LevelWorld.h"
#include "game/party/PartyPickups.h"
#include "game/scenes/PlayScene.h"

namespace {
using namespace gdl;
using namespace gdl::game;
using gdl::archipelago::ArchipelagoClient;

// "Town - Fields - Barrel 1" is production location 29 at ItemInstance index 14 (the same
// level layout ArchipelagoBarrelFixturesTests.cpp builds).
constexpr s32 kBarrelInstance = 14;
constexpr s32 kBarrelLocation = 29;

std::filesystem::path barrelLevel(std::string_view name) {
    const auto directory = test::sampleLevel(name);
    std::string instances;
    for (s32 i = 0; i < kBarrelInstance; ++i) {
        instances += R"({"info":1,"position":[500,0,0],"params":[0,0,0,0,0,0,0,0,0,0,0,0]},)";
    }
    instances += R"({"info":0,"position":[0,0,0],"params":[1,0,0,0,0,0,0,0,0,0,0,0]})";
    writeTextFile(directory / "world.json",
                  R"({"objects":[{"name":"WALL","position":[0,0,0]}],
          "itemInfos":[
            {"type":2,"subtype":43,"name":"BARREL","radius":1,"height":2,"activeType":22},
            {"type":1,"subtype":2,"name":"KEY","radius":1,"value":1}],
          "itemInstances":[)" +
                      instances + "]}");
    return directory;
}

struct Options {
    bool ready = true; ///< the connection is Ready
};

/** A bound level whose barrel 14 was swapped to Gold, recording every location check sent.
 * Skips without the game data. */
struct BarrelDrop {
    ArchipelagoClient client;
    test::FakeRenderDevice device;
    LevelWorld world;
    ItemArchive weapons;
    EffectTrees effects;
    LevelSoundscape audio;
    LevelFixtures fixtures;
    std::vector<int64_t> sent;

    BarrelDrop(std::string_view name, const Options& options) {
        static_cast<void>(test::assetOrSkip("LEVELS/LEVELG1/WORLDS.PS2"));
        ArchipelagoClient::resetSessionForTest();
        client.markActive();
        client.setArchipelagoModeSelected(true);
        client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
        if (options.ready) {
            client.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready);
        }
        ArchipelagoClient::ingestSlotOptionForTest(ArchipelagoClient::kBarrelRandomizationKey,
                                                   "true");
        ArchipelagoClient::ingestValidLocationsForTest("[29]");
        client.cacheAssignmentForTest(kBarrelLocation, "Gold");
        client.setSendObserverForTest([this](int64_t id) { sent.push_back(id); });
        const LevelRef ref{"TEST", 0, "G1", "", "LEVELS/LEVELG1", "", "", 0};
        const auto directory = barrelLevel(std::string{name} + "/LEVELS/LEVELG1");
        REQUIRE(world.load(device, directory.parent_path().parent_path(), ref));
        fixtures.bind({device, world, weapons, effects, audio, 1});
        world.setPlayerCount(2);
        REQUIRE(fixtures.barrels().swapped(kBarrelInstance)); // the seed put Gold in the barrel
    }
    ~BarrelDrop() { ArchipelagoClient::resetSessionForTest(); }
    BarrelDrop(const BarrelDrop&) = delete;
    BarrelDrop& operator=(const BarrelDrop&) = delete;

    usize barrelIndex() const {
        const Breakables& barrels = fixtures.barrels();
        for (usize k = 0; k < barrels.size(); ++k) {
            if (barrels.barrel(k).instance == kBarrelInstance) {
                return k;
            }
        }
        FAIL("the level has no barrel at instance " << kBarrelInstance);
        return barrels.size();
    }

    /** Breaks the barrel; returns the placed item number of what it dropped. */
    usize breakBarrel() {
        const usize before = world.placedItems().size();
        fixtures.strikeBarrel(barrelIndex(), 10000, -1, {}, {});
        REQUIRE(world.placedItems().size() == before + 1);
        return before;
    }

    /** Party member @p who stands on placed pickup @p item and the party collects. Returns
     * whether it was taken. */
    bool collect(usize item, usize who = 0) {
        std::array<PlayerRuntime, 2> players;
        const Vec3 here = world.placedItems().item(item).position;
        for (usize i = 0; i < players.size(); ++i) {
            const Vec3 spot = i == who ? here : Vec3{5000.0f, 0.0f, 5000.0f};
            players[i].actor.spawn(static_cast<s32>(i), {}, nullptr, spot, 0);
        }
        PartyHud hud;
        LevelSoundscape sounds;
        const ClassDataSet classes;
        const PartyPickups::Services services{.world = world,
                                              .fixtures = fixtures,
                                              .hud = hud,
                                              .audio = sounds,
                                              .classes = classes,
                                              .sounds = nullptr,
                                              .help = {},
                                              .openMessage = {},
                                              .challengeCoin = {}};
        PartyPickups pickups;
        pickups.collect(device, players, services);
        return world.placedItems().item(item).taken;
    }
};
} // namespace

TEST_CASE("a broken barrel's item reports the barrel's location when taken",
          "[pickups][archipelago][location-check][barrel][assets]") {
    BarrelDrop f("barrel-check-reports", Options{});
    const usize item = f.breakBarrel();
    CHECK(f.sent.empty()); // lying on the floor reports nothing
    CHECK(f.collect(item));
    CHECK(f.sent == std::vector<int64_t>{kBarrelLocation});
    CHECK(f.collect(item)); // already taken: nothing more is sent
    CHECK(f.sent == std::vector<int64_t>{kBarrelLocation});
}

TEST_CASE("a broken barrel whose item is left lying reports nothing",
          "[pickups][archipelago][location-check][barrel][assets]") {
    BarrelDrop f("barrel-check-left", Options{});
    static_cast<void>(f.breakBarrel());
    CHECK(f.sent.empty());
}

TEST_CASE("barrel randomization turned off after the bind sends nothing",
          "[pickups][archipelago][location-check][barrel][assets]") {
    BarrelDrop f("barrel-check-off", Options{});
    ArchipelagoClient::ingestSlotOptionForTest(ArchipelagoClient::kBarrelRandomizationKey, "false");
    const usize item = f.breakBarrel();
    CHECK(f.collect(item));
    CHECK(f.sent.empty());
}

TEST_CASE("a barrel that is no longer a valid location sends nothing",
          "[pickups][archipelago][location-check][barrel][assets]") {
    BarrelDrop f("barrel-check-unlisted", Options{});
    ArchipelagoClient::ingestValidLocationsForTest("[1]");
    const usize item = f.breakBarrel();
    CHECK(f.collect(item));
    CHECK(f.sent.empty());
}

TEST_CASE("a barrel taken while not connected gives the item and sends nothing",
          "[pickups][archipelago][location-check][barrel][assets]") {
    BarrelDrop f("barrel-check-offline", Options{.ready = false});
    const usize item = f.breakBarrel();
    CHECK(f.collect(item));
    CHECK(f.sent.empty());
}

TEST_CASE("a second party member taking the item reports the check",
          "[pickups][archipelago][location-check][barrel][assets]") {
    BarrelDrop f("barrel-check-second", Options{});
    const usize item = f.breakBarrel();
    CHECK(f.collect(item, /*who=*/1));
    CHECK(f.sent == std::vector<int64_t>{kBarrelLocation});
}
```

Register it in `tests/CMakeLists.txt`: add `    game/scenes/ArchipelagoBarrelCheckTests.cpp` directly after the line `    game/scenes/PartyPickupsArchipelagoTests.cpp` (~line 603, the list that also holds `LevelFixturesTests.cpp`). Do not run clang-format on this file.

- [ ] **Step 2: Run the build and tests to verify they fail**

Build command should succeed (`exit=0`; the new code only uses members added in Task 1). Then:

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[barrel][location-check]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed|skipped"
```

Expected red: the "reports the barrel's location" and "second party member" cases fail (`sent` is empty, expected `{29}`); the "sends nothing" cases and the "left lying" case already pass. Verify that the failure is `sent`, not a setup failure: a `REQUIRE(world.placedItems().size() == before + 1)` failure means the Gold drop could not be placed (art unavailable); investigate before continuing (`Placed items: no archive holds` in the log). If cases are reported as skipped, the game data was not found (verification-reference §8).

- [ ] **Step 3: Write the implementation**

`src/game/level/LevelFixtures.cpp`, in `releaseBarrelContents`:

1. Replace the line

```cpp
    const s32 contents = Chests::contentsRecord(m_resources->world.layout().itemInfos(),
                                                struck.contents, struck.count);
```

with

```cpp
    const s32 contents = Chests::contentsRecord(m_resources->world.layout().itemInfos(),
                                                struck.contents, struck.count);
    const usize itemsBefore = m_resources->world.placedItems().size();
```

2. Replace

```cpp
    if (released) {
        for (usize i = 0; i < players.size(); ++i) {
```

with

```cpp
    // What came out lies loose; remember which barrel dropped it so that taking it reports the
    // barrel's location (a chest does the same through Chests::hold).
    const usize itemsAfter = m_resources->world.placedItems().size();
    if (released && itemsAfter > itemsBefore) {
        m_barrels.noteReleased(struck.index, itemsAfter - 1);
    }
    if (released) {
        for (usize i = 0; i < players.size(); ++i) {
```

`src/game/party/PartyPickups.cpp`:

1. Replace `reportTakenLocation` (and its comment) with:

```cpp
/** Reports the location a taken pickup stands for: the chest it came out of, the barrel it
 * came out of, else the floor location itself (runestone, legend, gargoyle key).
 * checkLevelLocation enforces the per-type toggle, seed validity and once-only dedupe, so a
 * pickup that is not a location, or whose toggle is off, sends nothing. */
void reportTakenLocation(const LevelWorld& world, const Chests& chests, const Breakables& barrels,
                         const Pickup& pickup) {
    const std::string_view level = world.ref().directoryName();
    if (const auto chest = chests.instanceHolding(pickup.item)) {
        checkLevelLocation(level, *chest); // a chest's item reports the chest's location
        return;
    }
    if (const auto barrel = barrels.instanceReleasing(pickup.item)) {
        // The player was handed the seed's item only when the barrel was swapped; a listed
        // barrel that kept its vanilla contents leaves the server's item to arrive by echo.
        checkLevelLocation(level, *barrel, barrels.swapped(*barrel));
        return;
    }
    checkLevelLocation(level, static_cast<int64_t>(world.placedItems().item(pickup.item).instance));
}
```

2. Update both callers (~lines 414 and 430) to pass the barrels:

```cpp
            reportTakenLocation(services.world, services.fixtures.chests(),
                                services.fixtures.barrels(), pickup);
```

```cpp
    reportTakenLocation(world, services.fixtures.chests(), services.fixtures.barrels(), pickup);
```

(`Breakables` comes in through `LevelFixtures.h`; add `#include "game/level/Breakables.h"` to `PartyPickups.cpp` if the build says it is undeclared.)

- [ ] **Step 4: Run the tests to verify they pass**

Build command (`exit=0`), then, one call each:

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[barrel][location-check]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed|skipped"
```

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[pickups][archipelago]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed|skipped"
```

Expected: `All tests passed` for both, no skipped cases.

- [ ] **Step 5: Commit** (only when authorized)

```powershell
git add src/game/level/LevelFixtures.cpp src/game/party/PartyPickups.cpp tests/game/scenes/ArchipelagoBarrelCheckTests.cpp tests/CMakeLists.txt
git commit -m "fix: report a barrel's location when its item is taken"
```

---

### Task 4: Documentation, full verification, QA review

**Files:**
- Modify: any `Doc/**` plan or reference that says barrels do not report their location
- Modify: `Doc/verification-reference.md` (only if a command failed and you found the fix)

- [ ] **Step 1: Find outdated docs**

```powershell
Select-String -Path "Doc\**\*.md" -Pattern "barrel" -CaseSensitive:$false | Select-Object -First 40
```

Update any statement that barrels are replaced but not reported (or that "barrels are not item-swapped yet" in a report context). In `Doc/10-31-2026_archipelago-progression-items-locations/2026-10-31-archipelago-progression-items-locations-plan.md`, if barrels are listed as a location type whose reporting is pending, mark it done. Mark the steps of this plan complete.

- [ ] **Step 2: Format only changed lines**

Use the loop in verification-reference "Formatting", filtered to `*.cpp`/`*.h` so `tests/CMakeLists.txt` is never formatted (§14). Format the new test file whole: `& $cf -i tests/game/scenes/ArchipelagoBarrelCheckTests.cpp` (`$cf` is the path in the Formatting section). Verify with `git --no-pager diff -- tests/CMakeLists.txt` that the CMake change is one `+` line.

- [ ] **Step 3: Full build and regression runs**

Build command (`exit=0`). Then one call each: `"[barrel]"`, `"[breakables]"`, `"[archipelago]"`, `"[pickups]"`, `"[chests]"`, `"[fixtures]"`, and the stage-state packet tests found in Task 2. Expected: `All tests passed` each. The only accepted pre-existing failure is `PlaySceneLocalRewindTests.cpp:109` (verification-reference "Known pre-existing test failure"); confirm it is the only failure if you run that suite.

- [ ] **Step 4: Lint**

```powershell
$env:CLANG_TIDY = "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\Llvm\x64\bin\clang-tidy.exe"
python scripts/lint.py --changed origin/main --quick --profile fast
```

Fix findings in changed code. Complexity limit applies to any new function (all added functions are small).

- [ ] **Step 5: Manual check (AC-11, AC-2)**

With a local or real Archipelago server and a seed with `barrel_randomization` on, in a level with a listed barrel: break it, take the item, and confirm (a) the server shows the location checked, (b) the item is granted once and is not granted again after the server echo, (c) with `barrel_randomization` off nothing is sent. Record the result in the PR description. If no server is available, say so in the PR; do not claim it was verified.

- [ ] **Step 6: QA review, then PR (only when the user asks)**

Run the `qa-review` skill with: Spec Section 18, `git diff origin/HEAD...HEAD`, and the test files above. Resolve or explicitly accept every `critical`/`high` finding in writing. Report coverage honestly: the repository has no coverage script listed in `Doc/verification-reference.md`, so the 85% threshold could not be measured; the new code is covered by the tests above. Open the PR with `gh pr create --fill` and the QA section filled in.

---

## Spec coverage check

| Spec item | Task |
|-|-|
| FR-001, FR-005 | Task 3 (`reportTakenLocation`, party member test) |
| FR-002, FR-004, FR-007 | Task 3 (existing `checkLevelLocation` gating, tests for off, unlisted, repeat) |
| FR-003 | Task 3 (`obtained` = `swapped`), Task 1 unit test, Task 4 manual |
| FR-006 | Task 3 (non-barrel path unchanged, `[pickups][archipelago]` regression) |
| FR-008 | Task 2 |
| Section 10 (both drop paths) | Task 3 edits the shared `releaseBarrelContents`, used by the ordinary and publisher paths |
| Section 15 (observability) | Reuses the existing location-check logging; the unlinked-drop warning from the spec is not added because `noteReleased` ignoring a drop is only possible for non-holding barrels, which never reach this path (YAGNI) |
| A1 (root cause) | Task 3 Step 2 is the reproduction: the new test fails before the fix |
| A2 (vanilla fallback) | Task 1 (`swapped`), Task 3 (`obtained = swapped`); echo behavior covered by existing `checkLocation` tests and the manual step |
