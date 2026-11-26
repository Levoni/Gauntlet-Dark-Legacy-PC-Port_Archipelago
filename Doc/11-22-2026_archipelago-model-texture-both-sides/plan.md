# Generic Archipelago Item Both-Faces Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Make the one generic Archipelago item figure render its texture from every angle by turning off its back-face culling, scoped to that figure only, and prove it with a test that asserts the drawn `DrawState::cullBack` is `false` for the generic figure and still `true` for a non-generic figure.

**Architecture:** The renderer already decides per-draw whether to cull back faces from a per-model flag (`TreeModel::m_cullBack`, default `true`), and `TreeModel::setDoubleSided(true)` is the existing setter whose stated purpose is exactly this case — "draws both faces of every part: a flat decal seen from either side" (`src/engine/world/TreeModel.h`). The generic figure's model is bound exactly once per level at `PlacedItems::makeFigure` and shared by every location that uses it (floor pickups and chest contents). We set that one figure's flag at its single bind point, guarded to the generic record (`kGenericItemRecord`), so no other model is affected and re-applying it across locations is a harmless no-op.

**Tech Stack:** C++23, CMake/Ninja (preset `windows-ninja-debug`), Catch2. No new dependency, art, setting or server behavior.

Source documents: `intent.md` and `Spec.md` in this folder. Command reference: `Doc/verification-reference.md` (read it before running anything; every command here follows it). Predecessor work: `Doc/11-10-2026_archipelago-generic-item-model/` (the `ARCHIPELAGO` record, its art and its fixtures this plan builds on).

---

## Ground rules (read once)

- Run every command from the repository root `c:\Users\levon\Documents\Repos\Gauntlet-Dark-Legacy-PC-Port`, in PowerShell.
- Branch: `feat/archipelago` (the working branch for this feature work). Commit messages are conventional commits. **Commit only after the developer has said commits are wanted;** stage files by name, never `git add .`.
- **Existing tests are the API contract (`AGENTS.md`).** Do not modify, delete, skip or weaken any existing test. Only add new test cases to the existing test file. If a task seems to need an existing test to change, STOP and ask the developer to reply "I UNDERSTAND — this is a breaking change."
- **Build/test command blocks** (used in every task, spelled out each time they appear):
  - Build: `python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests` with output captured (verification-reference §1, §3).
  - Run: `build\windows-ninja-debug\bin\tests.exe "[tag]"` with output captured (verification-reference §2, §7).
  - Judge success by `exit=$LASTEXITCODE` and the Catch2 summary, never the tool wrapper's own "Exit Code" line (§10).
  - Run one tag per command (§11). Use narrow tags (§6). Never run `ctest` for a quick check (§5).
  - **Edit, then build — never batch a file edit and its build in one parallel call** (the build can start before the edit lands; §17). Each task's edit step runs first; the build is the next step.
  - **Never run a broad tag in the foreground** — `tests.exe "[assets]"` or `"[unpacked]"` exceeds the 30-minute tool limit (§18). The asset-loading cases run through the narrow `[generic-item]` tag (Tasks 0/2/3), which is fine. If a broad or full-suite run is ever truly needed, run it **in the background** writing to a log and poll it, then `Get-Process ctest,tests | Stop-Process -Force` (§5, §18).
  - **A pre-existing failure is not yours** (§19 + "Known pre-existing test failure"): the `PlaySceneLocalRewind` stack overflow (`PlaySceneLocalRewindTests.cpp:109`) and the §19 list (`TitleSceneTests`, `PlaySceneTests`, `OnlineCompletionTests`, `NativeAgreementSceneTests`) fail on a clean checkout too. None are in this work's narrow tags, so they should not appear; if one does, confirm with the stash test (`git stash push -- src tests` → rebuild → re-run the one case → `git stash pop` → rebuild) before treating it as a regression.
  - **Skip the codegen / `unittest` checks** for this change: it touches no generated file (`ArchipelagoItemTable.cpp`) or generator (unlike the 11-10 work). Do not run `python -m unittest discover -s tests/scripts …` (§16); it reports `Exit Code: 1` on `OK` anyway because unittest writes to stderr.
- **Rebuild cost:** the only production edit is in `src/game/level/PlacedItems.cpp` (a `.cpp`). Adding `#include "game/level/ArchipelagoGenericItem.h"` to that `.cpp` does **not** touch a shared header, so there is no many-file rebuild — only `PlacedItems.cpp` and its dependents rebuild: a handful of steps under a minute, like the Breakables case in §13 — *not* the ~950-file `WorldLayout.h` rebuild of §3. Do not edit any `.h` under `src/`.
- **Formatting:** after each task format only changed lines of `.cpp`/`.h` files (script below). The script already filters to `*.cpp`/`*.h` — **keep that filter**: running `clang-format` over a `CMakeLists.txt` reflows the whole file into garbage (§14). New untracked files are formatted whole.

Format script (used by every task's formatting step):

```powershell
$cf = "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\Llvm\x64\bin\clang-format.exe"
foreach ($f in (git diff --name-only -- src tests | Where-Object { $_ -match '\.(cpp|h)$' })) {
  $r = @()
  foreach ($l in (git diff -U0 -- $f)) {
    if ($l -match '^@@ -\d+(?:,\d+)? \+(\d+)(?:,(\d+))? @@') {
      $s = [int]$Matches[1]; $c = if ($Matches[2]) { [int]$Matches[2] } else { 1 }
      if ($c -gt 0) { $r += "--lines=$s`: $($s + $c - 1)" }
    }
  }
  if ($r.Count) { & $cf -i @r $f }
}
# New untracked files: format whole, e.g. & $cf -i <file>
```

## Test derivation from the spec's acceptance criteria

| AC | Test strategy | Type | Task |
|---|---|---|---|
| AC-001 texture visible on all faces | draw the generic figure through `FakeRenderDevice`; assert every drawn part's `state.cullBack == false` | automated | 2 |
| AC-002 complete from front/back/sides, incl. while it spins | same double-sided draw assertion (spinning is animation, not draw state) | automated | 2 |
| AC-003 holds at each location type (chest, barrel, runestone, legend, gargoyle) | one shared figure; the `makeFigure` bind point is the single creation point all location types flow through, so asserting the shared figure covers all five | automated + manual in-game | 2, 3 |
| AC-004 equivalent items unchanged | existing `[generic-item]` fixtures (`Apple` stays `APPLE`) re-run unchanged | automated (existing) | 3 |
| AC-005 collect still sends check once, grants nothing | unchanged code path; existing pickup fixtures re-run unchanged | automated (existing) | 3 |
| AC-006 other models unaffected: a non-generic pickup still culls back faces | draw a non-generic (`APPLE`) figure; assert every part's `state.cullBack == true` | automated | 2 |
| AC-007 missing art keeps vanilla | existing "missing generic art leaves the location vanilla" test re-run unchanged | automated (existing) | 3 |
| AC-008 all existing tests pass | baseline vs final runs of the affected tags | automated | 0, 3 |

## File list (exact anchors; the production/test files are unmodified at plan time)

- Modify: `src/game/level/PlacedItems.cpp`
  - `#include "game/level/ArchipelagoGenericItem.h"` — add at line 11 (before `#include "game/level/Chests.h"`).
  - `makeFigure` — the `item.model = found->model;` line is at line 627; insert the guarded setter after it (between lines 627 and 628).
- Modify: `tests/game/level/ArchipelagoGenericLevelTests.cpp`
  - Add two `TEST_CASE`s immediately before `} // namespace` (currently line 165).
  - Reuse the existing `GenericLevel` fixture: `pickup(usize)` returns `const PlacedItems::Item*` (lines 72-80), `record(usize)` (lines 68-71), and `device` (a `test::FakeRenderDevice`, line 46). `PlacedItems::Item::model` is `std::shared_ptr<TreeModel>` (`src/game/level/PlacedItems.h:126`).
- No `.h` files under `src/` are edited. `tests/CMakeLists.txt` is unchanged (the test file is already built, see `tests/CMakeLists.txt:148`).

---

### Task 0: Baseline

**Files:** none changed.

- [ ] **Step 1: Confirm the branch and a clean starting point**

```powershell
git branch --show-current
git status --short
```

Expected: `feat/archipelago`. Untracked: `Doc/11-22-2026_archipelago-model-texture-both-sides/`. (If other work is dirty, do not stage it.)

- [ ] **Step 2: Build the tests target**

```powershell
$o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
$o | Select-String -Pattern "error|FAILED" | Select-Object -First 30
$o | Select-Object -Last 2
"exit=$LASTEXITCODE"
```

Expected: last lines `Linking CXX executable bin\tests.exe`, `exit=0`.

- [ ] **Step 3: Record the baseline for the tags this work touches (one tag per command)**

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[generic-item]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed" | Select-Object -Last 4
```

Repeat with `"[archipelago]"` and `"[model]"`. Expected: `All tests passed`, `exit=0` for each. Note any pre-existing failure so it can be told apart later.

---

### Task 1: Make the generic figure double-sided at its single bind point

**Files:**
- Modify: `src/game/level/PlacedItems.cpp` (include at line 11; setter after line 627)

- [ ] **Step 1: Add the include** (the guard constant lives here and is not currently visible in this translation unit)

In `src/game/level/PlacedItems.cpp`, in the `#include "game/level/…"` block, add `ArchipelagoGenericItem.h` (keeps the block alphabetical, before `Chests.h`):

```cpp
#include "game/level/ArchipelagoGenericItem.h"
#include "game/level/Chests.h"
```

- [ ] **Step 2: Set the flag in `makeFigure`**

In `src/game/level/PlacedItems.cpp`, `makeFigure`, immediately after `item.model = found->model;` (currently line 627), insert the guarded setter:

```cpp
    item.model = found->model;
    // The generic marker is a flat decal; draw both faces so it reads from every
    // angle. Scoped to the generic record so no other figure (or its shared model) changes.
    if (item.name == kGenericItemRecord) {
        item.model->setDoubleSided(true);
    }
    item.figure = &figure;
```

Notes for the executor:
- `kGenericItemRecord` is `"ARCHIPELAGO"` (`src/game/level/ArchipelagoGenericItem.h:14`); `item.name` is a `std::string`, so the comparison is well-formed.
- `setDoubleSided(bool)` sets `m_cullBack = !doubleSided` (`src/engine/world/TreeModel.h:106`); it is a one-line bool write, so calling it again for the same cached figure (other locations, chest contents) is a no-op (FR-008).
- Do **not** move the call inside the `if (found == m_figures.end())` block — leaving it after the cache check keeps it correct for the cached figure and for chest-contents reuse.
- Do **not** touch the `TreeModel::draw` path, `OpenGlRenderDevice`/`VulkanRenderDevice`, or any other model.

- [ ] **Step 3: Build and confirm it compiles**

```powershell
$o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
$o | Select-String -Pattern "error|FAILED" | Select-Object -First 30
"exit=$LASTEXITCODE"
```

Expected: `exit=0`. This is a fast relink (§13): recompile `PlacedItems.cpp` + the test object, then relink `game.lib` and `bin\tests.exe` — a handful of steps, each under a minute, not the §3 multi-file rebuild. (If it compiles, the setter call is wired correctly; the behavioral assertion comes in Task 2.)

- [ ] **Step 4: Format the changed lines** (format script from "Ground rules").

---

### Task 2: Assert the generic figure draws both-sided and a non-generic figure still culls

**Files:**
- Modify: `tests/game/level/ArchipelagoGenericLevelTests.cpp` (two new `TEST_CASE`s before `} // namespace`, currently line 165)

The `GenericLevel` fixture already provides everything: `pickup(instance)` (returns `const PlacedItems::Item*`), `record(instance)`, and `device` (a `FakeRenderDevice`). `TreeModel::draw` writes `DrawState::cullBack` from the model's `m_cullBack` (`src/engine/world/TreeModel.cpp:578`), and `FakeRenderDevice::draw` records it as `draws[i].state` (`tests/FakeRenderDevice.h:92`). `TreeModel::draw` is `const`, so drawing a `const Item*`'s `model` is fine.

- [ ] **Step 1: Add the generic-figure (double-sided) test**

Insert before `} // namespace` (line 165):

```cpp
TEST_CASE("the generic item figure is drawn double-sided",
          "[archipelago][generic-item][levelworld][assets]") {
    const auto root = realRoot();
    const ScopedGenericItemArtRootForTest art(GDL_TEST_ARCHIPELAGO_ART_DIR);
    GenericLevel g1(root, "G1", 62, "Key", kOther);
    CHECK(g1.record(kRunestone) == "ARCHIPELAGO");
    const PlacedItems::Item* pickup = g1.pickup(kRunestone);
    REQUIRE(pickup != nullptr);
    REQUIRE(pickup->model != nullptr);
    REQUIRE(pickup->model->bound());
    g1.device.draws.clear();
    pickup->model->draw(g1.device, Mat4{1.0f}, Mat4{1.0f});
    REQUIRE(!g1.device.draws.empty());
    for (const auto& draw : g1.device.draws) {
        CHECK_FALSE(draw.state.cullBack);
    }
}
```

- [ ] **Step 2: Add the non-generic-figure (still culling) regression test**

A vanilla in-game-equivalent item (`Apple` → `APPLE`) uses a different tree/archive, so it never shares the generic figure's model and must keep default back-face culling (AC-006):

```cpp
TEST_CASE("a non-generic pickup figure still culls its back faces",
          "[archipelago][generic-item][levelworld][assets]") {
    const auto root = realRoot();
    const ScopedGenericItemArtRootForTest art(GDL_TEST_ARCHIPELAGO_ART_DIR);
    GenericLevel g1(root, "G1", 62, "Apple", ArchipelagoClient::kTestOwnSlot);
    CHECK(g1.record(kRunestone) == "APPLE");
    const PlacedItems::Item* pickup = g1.pickup(kRunestone);
    REQUIRE(pickup != nullptr);
    REQUIRE(pickup->model != nullptr);
    REQUIRE(pickup->model->bound());
    g1.device.draws.clear();
    pickup->model->draw(g1.device, Mat4{1.0f}, Mat4{1.0f});
    REQUIRE(!g1.device.draws.empty());
    for (const auto& draw : g1.device.draws) {
        CHECK(draw.state.cullBack);
    }
}
```

Notes for the executor:
- Both tests load a real level (they self-skip without the data via `realRoot()` / `test::assetOrSkip`), so they run exactly like the existing `[generic-item]` fixtures.
- `Mat4{1.0f}` is the identity clip/model matrix (same idiom as `tests/engine/world/TreeModelTests.cpp:504`).
- These two cases are **additions**; the existing cases (including the `Apple` stays `APPLE` one at lines 114-121 and the missing-art one at 131-139) are left untouched.

- [ ] **Step 3: Run the new + existing generic-item tests**

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[generic-item]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed" | Select-Object -Last 4
```

Expected: `All tests passed` (the two new cases plus the existing `[generic-item]` ones), `exit=0`.

- [ ] **Step 4: Run the engine flag test (unchanged) to confirm no engine drift**

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[model]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed" | Select-Object -Last 4
```

Expected: `All tests passed`, `exit=0` (this includes the existing `setDoubleSided` test in `tests/engine/world/TreeModelTests.cpp:504-520`).

- [ ] **Step 5: Format the changed test file** (format script from "Ground rules").

---

### Task 3: Full regression over the affected tags

**Files:** none changed.

- [ ] **Step 1: Rebuild** (build command from "Ground rules") — expected `exit=0`.

- [ ] **Step 2: Run each affected tag in its own command** (one tag per command, §11):

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[archipelago]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed" | Select-Object -Last 4
```

Repeat with `"[generic-item]"`, `"[model]"`, `"[obj-models]"`, `"[levelworld]"`, `"[pickups]"` and `"[items]"`. Expected: `All tests passed`, `exit=0` for each. `[obj-models]` guards the OBJ / `ModelSet` path that builds the generic figure's `models/ARCHIPELAGO.obj` (and every other OBJ figure), so it is the "other models unaffected" check for AC-006 at the model-construction level. Reference counts to sanity-check the run (§11): `[levelworld]` ≈ 16 cases, `[archipelago]` ≈ 226. Any failure not also present in the Task 0 baseline is a regression — stop and report it (first apply the pre-existing-failure guard from "Ground rules").

- [ ] **Step 3: In-game verification (manual, Spec §17 / AC-002, AC-003)**

In a live Archipelago seed, confirm the generic marker shows its texture from the **front, back and sides** and stays visible through its spin — for a **floor pickup** (runestone/gargoyle/legend/barrel) **and** for a **chest's contents** — while an in-game-equivalent item (e.g. an Apple) looks exactly as before. This is the one acceptance surface the unit test cannot reach (the actual pixels from multiple angles); record pass/fail in the PR.

- [ ] **Step 4: Format check** (format script; then `git diff --name-only -- src tests` shows only the two files, both clean).

---

### Task 4: Independent QA review (required before a PR by `AGENTS.md`)

Invoke the `qa-review` skill as a reviewer who did not write the change. Give it:
- Acceptance criteria AC-001 … AC-008 from `Spec.md` in this folder.
- The diff against the default branch (`git diff origin/main...HEAD`).
- The test additions in `tests/game/level/ArchipelagoGenericLevelTests.cpp`.

Resolve every `critical` and `high` finding, or record an explicit written acceptance of the risk, before opening a PR. Put the findings count, resolved count and any accepted risks in the PR description's QA Review section.

Note for the reviewer (§12): static inspection is sufficient for this change — it is a two-line `.cpp` edit mirroring the existing `BlobShadow.cpp:26` `setDoubleSided(true)` call, plus two additive tests, so there is nothing to recompile in review. If the reviewer must build, it goes through `python scripts/devenv.py -- …` (§1); a bare `cmake`/`ninja` fails on a subagent shell that lacks the VS toolchain on PATH.

---

### Task 5: Commit (only when commits are wanted) and stop

**Files:**
- `src/game/level/PlacedItems.cpp`
- `tests/game/level/ArchipelagoGenericLevelTests.cpp`

```powershell
git add src/game/level/PlacedItems.cpp tests/game/level/ArchipelagoGenericLevelTests.cpp
git commit -m "fix: draw the generic Archipelago item figure from both faces"
```

---

## Do-not-touch

- `src/engine/world/TreeModel.h` / `TreeModel.cpp` — `setDoubleSided` and `DrawState::cullBack` already exist and work; no engine change.
- `src/engine/render/opengl/OpenGlRenderDevice.cpp` and `src/engine/render/vulkan/VulkanRenderDevice.cpp` — they already honor `state.cullBack`; the global cull default is unchanged.
- `tests/engine/world/TreeModelTests.cpp` — the existing `setDoubleSided` assertions are the contract; they must pass unchanged.
- `tests/FakeRenderDevice.h` — it already records `DrawState`; no new fake needed.
- Any other placed item type and any non-generic figure — they keep default back-face culling (AC-006).
- `src/game/level/ArchipelagoGenericItem.{h,cpp}`, `LevelFixtures.cpp`, `ArchipelagoClient.*` — the swap/collect/check behavior is untouched (AC-004, AC-005).
- `tests/CMakeLists.txt` — the test file is already in the build (`tests/CMakeLists.txt:148`); no new file is added. (And §17: editing *any* `CMakeLists.txt` makes the next build fail once at CMake regeneration — another reason to leave it alone.)
- Any `.h` under `src/` — this change is `.cpp`-only plus a test; do not promote it to a header change.

## Open items to confirm at implementation time

- If `ArchipelagoGenericLevelTests.cpp` does not already name-qualify `Mat4`, it resolves via `using namespace gdl;` and the `engine/math` types already pulled in through `FakeRenderDevice.h`; add `#include "engine/math/Math.h"` only if the build reports otherwise.
- The generic figure is an **OBJ mesh** (`assets/archipelago/Items/models/ARCHIPELAGO.obj` + `textures/Archipelago_Icon.png`, built via the `ModelSet` OBJ fallback — the `[obj-models]` path), not a bare plane. So `setDoubleSided(true)` is the *necessary* fix, and both Task 2 assertions are expected to **pass** (not be a no-op). The exact idiom already exists in-repo: `BlobShadow.cpp:26` calls `m_model.setDoubleSided(true);` for the same "seen from either side" reason.
