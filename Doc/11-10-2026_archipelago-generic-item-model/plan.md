# Generic Archipelago Item Model Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Show one shipped Archipelago model (OBJ + PNG) at every swap-capable location whose item has no in-game equivalent, and make collecting it send the location check while granting nothing.

**Architecture:** A general OBJ reader (`formats`) feeds a manifest-driven fallback in `ModelSet::load`, so any directory with an `objects.json` that names OBJ files loads like a native archive, and each OBJ picks its own textures with `usemtl tex<N>`. Archipelago-specific code owns the `ARCHIPELAGO` record, its art root and its loading. A second, additive "generic" pass in `ArchipelagoClient` selects the locations the existing passes leave vanilla (other players' items) or stand in for with an Apple (own shard, realm unlock and level unlock items), so every existing resolver, mapping and test stays as it is. A new `ItemKind::NoEffect` pickup is taken, consumed and reported as "not granted locally".

**Tech Stack:** C++23, CMake/Ninja (preset `windows-ninja-debug`), Catch2, nlohmann::json, Python 3 (`unittest`) for packaging and generator tests.

Source documents: `intent.md` and `Spec.md` in this folder. Command reference: `Doc/verification-reference.md` (read it before running anything; every command here follows it).

---

## Ground rules (read once)

- Run every command from the repository root `c:\Users\levon\Documents\Repos\Gauntlet-Dark-Legacy-PC-Port`, in PowerShell.
- Branch: `feat/archipelago` (the working branch for this feature work). There is no Jira requirement for this work (`Doc/verification-reference.md`, "Git and repository notes"). Commit messages are conventional commits. **Commit only after the developer has said commits are wanted;** stage files by name, never `git add .`.
- **Existing tests are the API contract (`AGENTS.md`).** Do not modify, delete, skip or weaken any existing test. Only add new test files and new test cases in new files. If a task seems to need an existing test to change, STOP and ask the developer to reply "I UNDERSTAND — this is a breaking change."
- **Build/test command blocks** (used in every task, spelled out each time they appear):
  - Build: `python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests` with output captured (verification-reference §1, §3).
  - Run: `build\windows-ninja-debug\bin\tests.exe "[tag]"` with output captured (verification-reference §2, §7).
  - Judge success by `exit=$LASTEXITCODE` and the Catch2 summary, never the tool wrapper's own "Exit Code" line (§10).
  - Run one tag per command (§11). Use narrow tags (§6). Never run `ctest` for a quick check (§5).
- **Rebuild cost:** touching `ItemPickup.h`, `ArchipelagoClient.h`, `LevelWorld.h`, `ModelSet.h` or `AssetRoots.h` rebuilds many files (verification-reference §3). Each of those headers is edited exactly once in the plan, in the task that needs it. Do not touch `WorldLayout.h`.
- **Formatting:** after each task format only changed lines of `.cpp`/`.h` files (script below). Never run clang-format over a `CMakeLists.txt` (§14). New untracked files are formatted whole.

Format script (used by every task's formatting step):

```powershell
$cf = "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\Llvm\x64\bin\clang-format.exe"
foreach ($f in (git diff --name-only -- src tests | Where-Object { $_ -match '\.(cpp|h)$' })) {
  $r = @()
  foreach ($l in (git diff -U0 -- $f)) {
    if ($l -match '^@@ -\d+(?:,\d+)? \+(\d+)(?:,(\d+))? @@') {
      $s = [int]$Matches[1]; $c = if ($Matches[2]) { [int]$Matches[2] } else { 1 }
      if ($c -gt 0) { $r += "--lines=$s`:$($s + $c - 1)" }
    }
  }
  if ($r.Count) { & $cf -i @r $f }
}
# New untracked files: format whole, e.g. & $cf -i src/formats/ObjReader.cpp
```

## Test derivation from the spec's acceptance criteria

| AC | Test strategy | Type | Task |
|---|---|---|---|
| AC-001 five location types show the model | real-G1/G3 level tests (runestone, gargoyle key, legend), real-G1 barrel, synthetic chest | automated | 8, 9 |
| AC-002 own level/realm/shard items show it | same fixtures with progression item names | automated | 8, 9 |
| AC-003 no Apple / vanilla contents there | assert record name is `ARCHIPELAGO`, not `APPLE` / vanilla | automated | 8 |
| AC-004 equivalent items unchanged | own `Apple` stays `APPLE`; existing suites unchanged | automated | 8, 10 |
| AC-005 sound, removal, no card or message | `takeItem` result fields | automated | 4 |
| AC-006 check sent once, not granted locally | pickup tests + echo-not-swallowed unit test | automated | 5, 9 |
| AC-007 nothing granted, even when full | `takeItem` on full wallet and keys, state snapshots | automated | 4, 9 |
| AC-008 unlocks still come from the server | flag items skip the echo ledger (existing behavior); asserted by leaving `noteObtained` untouched plus Task 5 test | automated | 5 |
| AC-009 rune/legend/statue progress unchanged | gargoyle and rune snapshots after collection | automated | 9 |
| AC-010 unknown own name stays vanilla | level test with an unknown name | automated | 8 |
| AC-011 toggles, valid list, unknown slot | client generic-pass tests | automated | 6 |
| AC-012 missing/malformed art falls back | missing art root level and chest tests; malformed OBJ tests | automated | 3, 8 |
| AC-013 OBJ loader | `ObjReaderTests`, `ModelSetObjTests`, shipped-model test | automated | 2, 3 |
| AC-014 native loading unchanged | existing `[model]`, `[assets-decoded]` suites re-run | automated | 3, 10 |
| AC-015 co-op one check | `PartyPickups` path is shared; the check is deduped by the client (existing tests) | automated (existing) | 9, 10 |
| AC-016 release package has the art | `test_package.py` plan test | automated | 7 |
| AC-017 all existing tests pass | baseline vs final runs | automated | 0, 10 |

---

### Task 0: Baseline

**Files:** none changed.

- [ ] **Step 1: Confirm the branch and a clean starting point**

```powershell
git branch --show-current
git status --short
```

Expected: `feat/archipelago`. Untracked: `Doc/11-10-2026_archipelago-generic-item-model/`, `Doc/archipelago-custom-item-art-guide.md`, `assets/archipelago/Items/`, plus the pre-existing untracked entries listed in the verification reference. Modified `Doc/verification-reference.md` and `docs/feature-discovery/*` are not part of this work; do not stage them.

- [ ] **Step 2: Build the tests target**

```powershell
$o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
$o | Select-String -Pattern "error|FAILED" | Select-Object -First 30
$o | Select-Object -Last 2
"exit=$LASTEXITCODE"
```

Expected: last lines `Linking CXX executable bin\tests.exe`, `exit=0`.

- [ ] **Step 3: Record the baseline for every tag this work can affect (one tag per command)**

Run each of these tags in its own command and write down the summary line:

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[archipelago]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed" | Select-Object -Last 4
```

Repeat with `"[model]"`, `"[assets-decoded]"`, `"[items]"`, `"[pickups]"`, `"[levelworld]"`, `"[asset-roots]"`, `"[obj]"`, `"[assets]"` and `"[unpacked]"` (the last two load real data and are slow, `Doc/verification-reference.md` §6). Expected: `All tests passed`, `exit=0` for each (a tag that matches no test prints `No test cases matched`; note that too). Known unrelated failure: `PlaySceneLocalRewindTests.cpp:109` (verification reference, "Known pre-existing test failure"); it is not in these tags.

- [ ] **Step 4: Baseline the Python tests**

```powershell
python -m unittest discover -s tests/scripts -p "test_package.py" 2>&1 | Select-Object -Last 5
"exit=$LASTEXITCODE"
```

Expected: `OK`, `exit=0`.

---

### Task 1: Build plumbing and the generator output path

The generator writes to the wrong directory, and the art root needs a CMake variable that the game and tests can read.

**Files:**
- Modify: `tools/archipelago/gen_archipelago_items.py` (the `OUTPUT` line)
- Create: `tests/scripts/test_gen_archipelago_items.py`
- Modify: `CMakeLists.txt` (after the `GDL_DATA_DIR` cache variable)
- Modify: `src/game/CMakeLists.txt` (the `gauntlet` compile definitions)
- Modify: `tests/CMakeLists.txt` (the `tests` compile definitions)

- [ ] **Step 1: Write the failing generator test**

Create `tests/scripts/test_gen_archipelago_items.py`:

```python
import pathlib
import sys
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools" / "archipelago"))
import gen_archipelago_items


class GeneratorOutputTests(unittest.TestCase):
    def test_output_is_the_checked_in_table(self):
        self.assertEqual(gen_archipelago_items.OUTPUT,
                         ROOT / "src" / "game" / "level" / "ArchipelagoItemTable.cpp")
        self.assertTrue(gen_archipelago_items.OUTPUT.is_file())


if __name__ == "__main__":
    unittest.main()
```

- [ ] **Step 2: Run it and see it fail**

```powershell
python -m unittest discover -s tests/scripts -p "test_gen_archipelago_items.py" 2>&1 | Select-Object -Last 8
"exit=$LASTEXITCODE"
```

Expected: `FAIL: test_output_is_the_checked_in_table` (the path still says `world`), nonzero exit.

- [ ] **Step 3: Fix the generator path**

In `tools/archipelago/gen_archipelago_items.py` replace

```python
OUTPUT = ROOT / "src" / "game" / "world" / "ArchipelagoItemTable.cpp"
```

with

```python
OUTPUT = ROOT / "src" / "game" / "level" / "ArchipelagoItemTable.cpp"
```

- [ ] **Step 4: Run the test, then prove regeneration is a no-op**

```powershell
python -m unittest discover -s tests/scripts -p "test_gen_archipelago_items.py" 2>&1 | Select-Object -Last 4
python tools/archipelago/gen_archipelago_items.py
git status --short src/game
Test-Path src/game/world
```

Expected: `OK`; the generator prints `wrote 76 records to src\game\level\ArchipelagoItemTable.cpp` (the count may differ by the current table size); `git status --short src/game` prints nothing for `ArchipelagoItemTable.cpp` (identical output); `Test-Path src/game/world` prints `False`. If the table differs, stop and investigate before continuing (do not commit a regenerated table).

- [ ] **Step 5: Add the CMake cache variable**

In `CMakeLists.txt`, replace

```cmake
set(GDL_DATA_DIR "${CMAKE_SOURCE_DIR}/data" CACHE PATH
    "Shipped configuration defaults and text tables")
```

with

```cmake
set(GDL_DATA_DIR "${CMAKE_SOURCE_DIR}/data" CACHE PATH
    "Shipped configuration defaults and text tables")
set(GDL_ARCHIPELAGO_ART_DIR "${CMAKE_SOURCE_DIR}/assets/archipelago/Items" CACHE PATH
    "Shipped Archipelago item art (OBJ model, PNG texture and their manifests)")
```

- [ ] **Step 6: Pass it to the game and the tests**

In `src/game/CMakeLists.txt` replace

```cmake
    GDL_DEFAULT_ASSET_DIR="${GDL_ASSET_DIR}"
    GDL_DEFAULT_DATA_DIR="${GDL_DATA_DIR}")
```

with

```cmake
    GDL_DEFAULT_ASSET_DIR="${GDL_ASSET_DIR}"
    GDL_DEFAULT_DATA_DIR="${GDL_DATA_DIR}"
    GDL_DEFAULT_ARCHIPELAGO_ART_DIR="${GDL_ARCHIPELAGO_ART_DIR}")
```

In `tests/CMakeLists.txt` replace

```cmake
    GDL_TEST_UNPACKED_DIR="${GDL_UNPACKED_DIR}"
    GDL_TEST_DATA_DIR="${GDL_DATA_DIR}")

gdl_apply_compiler_options(tests)
```

with

```cmake
    GDL_TEST_UNPACKED_DIR="${GDL_UNPACKED_DIR}"
    GDL_TEST_DATA_DIR="${GDL_DATA_DIR}"
    GDL_TEST_ARCHIPELAGO_ART_DIR="${GDL_ARCHIPELAGO_ART_DIR}")

gdl_apply_compiler_options(tests)
```

- [ ] **Step 7: Confirm CMake still configures and builds (the new macros are unused so far)**

```powershell
$o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
$o | Select-String -Pattern "error|FAILED" | Select-Object -First 30
$o | Select-Object -Last 2
"exit=$LASTEXITCODE"
```

Expected: `exit=0`. (Do not run clang-format on the CMake files.)

- [ ] **Step 8: Commit (when commits are wanted)**

```powershell
git add tools/archipelago/gen_archipelago_items.py tests/scripts/test_gen_archipelago_items.py CMakeLists.txt src/game/CMakeLists.txt tests/CMakeLists.txt
git commit -m "build: fix item table generator output path and add the Archipelago art directory variable"
```

---

### Task 2: OBJ reader (`formats`)

A production OBJ decoder that mirrors `ObjWriter`'s conventions (texture `v` flipped, `usemtl tex<N>` picks texture N, fan triangulation), supports several textures in one model, and rejects malformed input. The test-only `ReferenceObj` parser stays where it is and is used here as an oracle.

**Files:**
- Create: `src/formats/ObjReader.h`, `src/formats/ObjReader.cpp`
- Modify: `src/formats/CMakeLists.txt` (add after `ObjWriter.cpp`)
- Create: `tests/formats/ObjReaderTests.cpp`
- Modify: `tests/CMakeLists.txt` (add after `formats/ObjWriterTests.cpp`)

- [ ] **Step 1: Write the failing tests**

Create `tests/formats/ObjReaderTests.cpp`:

```cpp
#include <cmath>
#include <filesystem>
#include <string>
#include <vector>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "engine/core/Error.h"
#include "engine/io/File.h"

#include "fixtures/ReferenceObj.h"
#include "formats/ObjReader.h"
#include "formats/ObjWriter.h"

namespace {

using namespace gdl;
using Catch::Approx;

constexpr const char* kQuad = "v 0 0 0\nv 1 0 0\nv 1 1 0\nv 0 1 0\n"
                              "vt 0 0\nvt 1 0\nvt 1 1\nvt 0 1\n"
                              "f 1/1 2/2 3/3 4/4\n";

/** Three triangles, the first and last drawn with texture 1, the middle one with texture 3. */
constexpr const char* kTwoMaterials =
    "v 0 0 0\nv 1 0 0\nv 0 1 0\nv 2 0 0\nv 3 0 0\nv 2 1 0\nv 4 0 0\nv 5 0 0\nv 4 1 0\n"
    "usemtl tex1\nf 1 2 3\n"
    "usemtl tex3\nf 4 5 6\n"
    "usemtl tex1\nf 7 8 9\n";

TEST_CASE("a quad becomes a fan of two triangles with a flipped v and generated normals",
          "[formats][obj][obj-reader]") {
    const Mesh mesh = formats::decodeObj(kQuad, 5);
    REQUIRE(mesh.vertices.size() == 4);
    REQUIRE(mesh.parts.size() == 1);
    CHECK(mesh.parts[0].texture == 5); // no usemtl: the default texture
    CHECK(mesh.parts[0].indices == std::vector<u32>{0, 1, 2, 0, 2, 3});
    CHECK(mesh.triangleCount() == 2);
    CHECK(mesh.vertices[0].uv.y == Approx(1.0f)); // OBJ v = 0 is the bottom, the engine's is the top
    CHECK(mesh.vertices[3].uv.y == Approx(0.0f));
    for (const MeshVertex& vertex : mesh.vertices) {
        CHECK(vertex.normal.x == Approx(0.0f));
        CHECK(vertex.normal.y == Approx(0.0f));
        CHECK(vertex.normal.z == Approx(1.0f)); // counter-clockwise in the XY plane faces +Z
    }
}

TEST_CASE("authored normals are kept and a tex material picks the texture",
          "[formats][obj][obj-reader]") {
    const Mesh mesh = formats::decodeObj("v 0 0 0\nv 1 0 0\nv 0 1 0\nvn 0 0 -1\nusemtl tex99\n"
                                         "f 1//1 2//1 3//1\n",
                                         2);
    REQUIRE(mesh.vertices.size() == 3);
    REQUIRE(mesh.parts.size() == 1);
    CHECK(mesh.parts[0].texture == 99);
    CHECK(mesh.vertices[1].normal.z == Approx(-1.0f));
}

TEST_CASE("each texture gets one part, in order of first use", "[formats][obj][obj-reader]") {
    const Mesh mesh = formats::decodeObj(kTwoMaterials, 0);
    REQUIRE(mesh.parts.size() == 2);
    CHECK(mesh.parts[0].texture == 1);
    CHECK(mesh.parts[0].indices == std::vector<u32>{0, 1, 2, 6, 7, 8}); // tex1 used twice, merged
    CHECK(mesh.parts[1].texture == 3);
    CHECK(mesh.parts[1].indices == std::vector<u32>{3, 4, 5});
    CHECK(mesh.triangleCount() == 3);
}

TEST_CASE("faces before a material and under a non-tex material use the default texture",
          "[formats][obj][obj-reader]") {
    const Mesh mesh = formats::decodeObj("v 0 0 0\nv 1 0 0\nv 0 1 0\nv 2 0 0\nv 3 0 0\nv 2 1 0\n"
                                         "v 4 0 0\nv 5 0 0\nv 4 1 0\n"
                                         "f 1 2 3\nusemtl tex6\nf 4 5 6\nusemtl Material.001\nf 7 8 9\n",
                                         4);
    REQUIRE(mesh.parts.size() == 2);
    CHECK(mesh.parts[0].texture == 4);
    CHECK(mesh.parts[0].indices == std::vector<u32>{0, 1, 2, 6, 7, 8});
    CHECK(mesh.parts[1].texture == 6);
}

TEST_CASE("negative indices count from the end", "[formats][obj][obj-reader]") {
    const Mesh mesh = formats::decodeObj("v 0 0 0\nv 1 0 0\nv 0 1 0\nf -3 -2 -1\n", 0);
    CHECK(mesh.parts[0].indices == std::vector<u32>{0, 1, 2});
}

TEST_CASE("a mesh with two textures survives the writer and the reader",
          "[formats][obj][obj-reader]") {
    Mesh source;
    source.vertices.resize(6);
    const Vec3 corners[6] = {{0.0f, 0.0f, 0.0f}, {0.5f, 0.0f, 0.0f}, {0.5f, 0.25f, 0.0f},
                             {1.0f, 0.0f, 0.0f}, {1.5f, 0.0f, 0.0f}, {1.5f, 0.25f, 0.0f}};
    for (usize i = 0; i < 6; ++i) {
        source.vertices[i].position = corners[i];
        source.vertices[i].uv = Vec2{corners[i].x * 0.5f, corners[i].y};
        source.vertices[i].normal = Vec3{0.0f, 0.0f, 1.0f};
    }
    MeshPart first;
    first.texture = 7;
    first.indices = {0, 1, 2};
    MeshPart second;
    second.texture = 2;
    second.indices = {3, 4, 5};
    source.parts = {first, second};

    const Mesh read = formats::decodeObj(formats::encodeObj(source, "round-trip"), 0);
    CHECK(read.vertices == source.vertices);
    REQUIRE(read.parts.size() == 2);
    CHECK(read.parts[0].texture == 7);
    CHECK(read.parts[0].indices == first.indices);
    CHECK(read.parts[1].texture == 2);
    CHECK(read.parts[1].indices == second.indices);
}

TEST_CASE("malformed OBJ text is rejected", "[formats][obj][obj-reader]") {
    const char* bad[] = {
        "v 0 0 0\nv 1 0 0\nf 1 2 3\n",                       // index past the vertices
        "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2\n",                // a face needs three corners
        "v 0 0 0\nv 1 0 nan\nv 0 1 0\nf 1 2 3\n",            // not a finite number
        "v 0 0 0\nv 1 0 inf\nv 0 1 0\nf 1 2 3\n",            // not a finite number
        "v 0 0 0\nv 1 0 0\nv 0 1 0\n",                       // no faces
        "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 0 1 2\n",              // OBJ indices start at one
        "v a b c\nf 1 1 1\n",                                // not numbers
        "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1/9 2 3\n",            // texture index past the coordinates
        "v 0 0 0\nv 1 0 0\nv 0 1 0\nvn 0 0 1\nf 1//7 2 3\n", // normal index past the normals
        "v 0 0 0\nv 1 0 0\nv 0 1 0\nusemtl texabc\nf 1 2 3\n", // a tex material needs digits
        "v 0 0 0\nv 1 0 0\nv 0 1 0\nusemtl tex\nf 1 2 3\n",    // a tex material needs digits
        "v 0 0 0\nv 1 0 0\nv 0 1 0\nusemtl tex1_lm2\nf 1 2 3\n", // lightmaps are not supported
        "v 0 0 0\nv 1 0 0\nv 0 1 0\nusemtl tex99999999999\nf 1 2 3\n", // not a texture index
        "",                                                  // nothing at all
    };
    for (const char* text : bad) {
        CAPTURE(text);
        CHECK_THROWS_AS(formats::decodeObj(text, 0), FormatError);
    }
}

TEST_CASE("an oversized file is rejected before it is parsed", "[formats][obj][obj-reader]") {
    const std::string huge(formats::kMaxObjBytes + 1, '#');
    CHECK_THROWS_AS(formats::decodeObj(huge, 0), FormatError);
}

TEST_CASE("the shipped Archipelago model reads like the reference parser",
          "[formats][obj][obj-reader][archipelago]") {
    const std::filesystem::path file =
        std::filesystem::path(GDL_TEST_ARCHIPELAGO_ART_DIR) / "models" / "ARCHIPELAGO.obj";
    const std::vector<u8> bytes = readFile(file);
    // The default texture is not 0 here, so the model's own `usemtl tex0` is what picks texture 0.
    const Mesh read = formats::decodeObj(std::string(bytes.begin(), bytes.end()), 99);
    const Mesh reference = test::loadObj(file);

    CHECK(read.vertices.size() == 92);
    CHECK(read.triangleCount() == 160);
    REQUIRE(read.vertices.size() == reference.vertices.size());
    REQUIRE(read.parts.size() == 1);
    REQUIRE(reference.parts.size() == 1);
    CHECK(read.parts[0].texture == 0);
    CHECK(read.parts[0].texture == reference.parts[0].texture);
    CHECK(read.parts[0].indices == reference.parts[0].indices);
    for (usize i = 0; i < read.vertices.size(); ++i) {
        CAPTURE(i);
        CHECK(read.vertices[i].position == reference.vertices[i].position);
        CHECK(read.vertices[i].uv == reference.vertices[i].uv);
        CHECK(std::isfinite(read.vertices[i].normal.z));
        CHECK(read.vertices[i].uv.x >= 0.0f);
        CHECK(read.vertices[i].uv.x <= 1.0f);
        CHECK(read.vertices[i].uv.y >= 0.0f);
        CHECK(read.vertices[i].uv.y <= 1.0f);
    }
}

} // namespace
```

Register it: in `tests/CMakeLists.txt` replace the line `    formats/ObjWriterTests.cpp` with

```cmake
    formats/ObjWriterTests.cpp
    formats/ObjReaderTests.cpp
```

- [ ] **Step 2: Build and see it fail**

```powershell
$o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
$o | Select-String -Pattern "error|FAILED" | Select-Object -First 30
"exit=$LASTEXITCODE"
```

Expected: an error naming the missing header `formats/ObjReader.h`, nonzero `exit=` (a red build).

- [ ] **Step 3: Write the header**

Create `src/formats/ObjReader.h`:

```cpp
#pragma once

#include <string_view>

#include "engine/core/Types.h"
#include "engine/render/Mesh.h"

namespace gdl::formats {

/** The largest OBJ text decodeObj accepts. */
inline constexpr usize kMaxObjBytes = 8U * 1024U * 1024U;
/** The most vertices (positions, and distinct corners) decodeObj accepts. */
inline constexpr usize kMaxObjVertices = 200000;

/**
 * Decodes Wavefront OBJ text into a mesh with one part per texture.
 *
 * Reads `v`, `vt`, `vn`, `f` and `usemtl` lines; every other line (`o`, `g`, `s`, `mtllib`, ...)
 * is ignored. `usemtl tex<N>` draws the faces after it with texture index N of the model's
 * texture set (the convention encodeObj writes); a material used again joins its earlier part,
 * and parts are ordered by first use. Faces before any `usemtl`, and under a material whose name
 * does not start with `tex`, are drawn with @p defaultTexture. Texture coordinates are converted
 * to the engine's top-left origin (the inverse of encodeObj). Faces with more than three corners
 * become fans, and negative indices count from the end. Corners are shared when their position,
 * texture coordinate and normal indices all match. A vertex whose corner has no normal gets the
 * area-weighted average of the face normals around it.
 *
 * Throws FormatError for text over kMaxObjBytes or kMaxObjVertices, a non-finite or malformed
 * number, an index that is zero or out of range, a face of fewer than three corners, a `tex`
 * material whose name is not `tex` followed by digits (lightmap materials, `tex<N>_lm<M>`, are
 * not supported), or a file with no faces.
 */
Mesh decodeObj(std::string_view text, u32 defaultTexture);

} // namespace gdl::formats
```

- [ ] **Step 4: Write the implementation**

Create `src/formats/ObjReader.cpp`:

```cpp
#include "formats/ObjReader.h"

#include <charconv>
#include <cmath>
#include <format>
#include <map>
#include <string>
#include <vector>

#include "engine/core/Error.h"

namespace gdl::formats {

namespace {

bool blank(char c) {
    return c == ' ' || c == '\t' || c == '\r';
}

std::vector<std::string_view> splitWords(std::string_view line) {
    std::vector<std::string_view> words;
    usize at = 0;
    while (at < line.size()) {
        while (at < line.size() && blank(line[at])) {
            ++at;
        }
        const usize start = at;
        while (at < line.size() && !blank(line[at])) {
            ++at;
        }
        if (at > start) {
            words.push_back(line.substr(start, at - start));
        }
    }
    return words;
}

f32 parseFloat(std::string_view text, usize lineNumber) {
    f32 value = 0.0f;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (error != std::errc{} || end != text.data() + text.size() || !std::isfinite(value)) {
        throw FormatError(std::format("OBJ line {}: '{}' is not a finite number", lineNumber, text));
    }
    return value;
}

/** A 1-based OBJ index (negative counts from the end) as a 0-based one; -1 for an empty field. */
s64 parseIndex(std::string_view text, usize count, usize lineNumber) {
    if (text.empty()) {
        return -1;
    }
    s64 value = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (error != std::errc{} || end != text.data() + text.size() || value == 0) {
        throw FormatError(std::format("OBJ line {}: bad index '{}'", lineNumber, text));
    }
    const s64 zeroBased = value > 0 ? value - 1 : static_cast<s64>(count) + value;
    if (zeroBased < 0 || zeroBased >= static_cast<s64>(count)) {
        throw FormatError(std::format("OBJ line {}: index {} is out of range", lineNumber, value));
    }
    return zeroBased;
}

/** The texture a material name picks: `tex<N>` is N, any name not starting with `tex` is
 * @p fallback, and anything else starting with `tex` is an error. */
u32 materialTexture(std::string_view name, u32 fallback, usize lineNumber) {
    if (!name.starts_with("tex")) {
        return fallback;
    }
    const std::string_view digits = name.substr(3);
    u32 value = 0;
    const auto [end, error] = std::from_chars(digits.data(), digits.data() + digits.size(), value);
    if (digits.empty() || error != std::errc{} || end != digits.data() + digits.size()) {
        throw FormatError(std::format("OBJ line {}: material '{}' is not tex<N> (lightmap "
                                      "materials are not supported)",
                                      lineNumber, name));
    }
    return value;
}

struct Corner {
    s64 position = -1;
    s64 texcoord = -1;
    s64 normal = -1;
    auto operator<=>(const Corner&) const = default;
};

class ObjDecoder {
public:
    explicit ObjDecoder(u32 defaultTexture)
        : m_defaultTexture(defaultTexture), m_texture(defaultTexture) {}

    void line(std::string_view text, usize number) {
        const std::vector<std::string_view> words = splitWords(text);
        if (words.empty() || words[0][0] == '#') {
            return;
        }
        const std::string_view key = words[0];
        if (key == "v" && words.size() >= 4) {
            checkRoom(m_positions.size(), number);
            m_positions.emplace_back(parseFloat(words[1], number), parseFloat(words[2], number),
                                     parseFloat(words[3], number));
        } else if (key == "vt" && words.size() >= 3) {
            m_texcoords.emplace_back(parseFloat(words[1], number),
                                     1.0f - parseFloat(words[2], number));
        } else if (key == "vn" && words.size() >= 4) {
            m_normals.emplace_back(parseFloat(words[1], number), parseFloat(words[2], number),
                                   parseFloat(words[3], number));
        } else if (key == "usemtl" && words.size() >= 2) {
            m_texture = materialTexture(words[1], m_defaultTexture, number);
        } else if (key == "f") {
            addFace(words, number);
        }
    }

    Mesh finish() {
        if (m_parts.empty()) {
            throw FormatError("OBJ has no faces");
        }
        generateNormals();
        m_mesh.parts = std::move(m_parts);
        return std::move(m_mesh);
    }

private:
    static void checkRoom(usize count, usize number) {
        if (count >= kMaxObjVertices) {
            throw FormatError(std::format("OBJ line {}: more than {} vertices", number,
                                          kMaxObjVertices));
        }
    }

    Corner parseCorner(std::string_view text, usize number) const {
        const usize firstSlash = text.find('/');
        const usize secondSlash =
            firstSlash == std::string_view::npos ? std::string_view::npos
                                                  : text.find('/', firstSlash + 1);
        Corner corner;
        corner.position = parseIndex(text.substr(0, firstSlash), m_positions.size(), number);
        if (firstSlash != std::string_view::npos) {
            const usize end = secondSlash == std::string_view::npos ? text.size() : secondSlash;
            corner.texcoord =
                parseIndex(text.substr(firstSlash + 1, end - firstSlash - 1), m_texcoords.size(),
                           number);
        }
        if (secondSlash != std::string_view::npos) {
            corner.normal = parseIndex(text.substr(secondSlash + 1), m_normals.size(), number);
        }
        return corner;
    }

    u32 vertexFor(const Corner& corner, usize number) {
        const auto found = m_corners.find(corner);
        if (found != m_corners.end()) {
            return found->second;
        }
        checkRoom(m_mesh.vertices.size(), number);
        MeshVertex vertex;
        vertex.position = m_positions[static_cast<usize>(corner.position)];
        if (corner.texcoord >= 0) {
            vertex.uv = m_texcoords[static_cast<usize>(corner.texcoord)];
        }
        if (corner.normal >= 0) {
            vertex.normal = m_normals[static_cast<usize>(corner.normal)];
        }
        const auto index = static_cast<u32>(m_mesh.vertices.size());
        m_mesh.vertices.push_back(vertex);
        m_authoredNormal.push_back(corner.normal >= 0);
        m_corners.emplace(corner, index);
        return index;
    }

    /** The part drawn with @p texture, made on first use. */
    MeshPart& partFor(u32 texture) {
        const auto [found, added] = m_partOf.try_emplace(texture, m_parts.size());
        if (added) {
            MeshPart part;
            part.texture = texture;
            m_parts.push_back(std::move(part));
        }
        return m_parts[found->second];
    }

    void addFace(const std::vector<std::string_view>& words, usize number) {
        if (words.size() < 4) {
            throw FormatError(std::format("OBJ line {}: a face needs three corners", number));
        }
        std::vector<u32> polygon;
        for (usize w = 1; w < words.size(); ++w) {
            polygon.push_back(vertexFor(parseCorner(words[w], number), number));
        }
        MeshPart& part = partFor(m_texture);
        for (usize k = 1; k + 1 < polygon.size(); ++k) {
            part.indices.insert(part.indices.end(), {polygon[0], polygon[k], polygon[k + 1]});
        }
    }

    /** Gives every vertex without an authored normal the average of its faces' normals. */
    void generateNormals() {
        std::vector<Vec3> sums(m_mesh.vertices.size(), Vec3{0.0f, 0.0f, 0.0f});
        for (const MeshPart& part : m_parts) {
            addFaceNormals(part.indices, sums);
        }
        for (usize v = 0; v < sums.size(); ++v) {
            const Vec3& sum = sums[v];
            const f32 length = std::sqrt(sum.x * sum.x + sum.y * sum.y + sum.z * sum.z);
            if (!m_authoredNormal[v] && length > 1e-12f) {
                m_mesh.vertices[v].normal = Vec3{sum.x / length, sum.y / length, sum.z / length};
            }
        }
    }

    void addFaceNormals(const std::vector<u32>& indices, std::vector<Vec3>& sums) const {
        for (usize i = 0; i + 2 < indices.size(); i += 3) {
            const Vec3& a = m_mesh.vertices[indices[i]].position;
            const Vec3& b = m_mesh.vertices[indices[i + 1]].position;
            const Vec3& c = m_mesh.vertices[indices[i + 2]].position;
            const f32 ux = b.x - a.x;
            const f32 uy = b.y - a.y;
            const f32 uz = b.z - a.z;
            const f32 vx = c.x - a.x;
            const f32 vy = c.y - a.y;
            const f32 vz = c.z - a.z;
            const Vec3 face{uy * vz - uz * vy, uz * vx - ux * vz, ux * vy - uy * vx};
            for (usize corner = 0; corner < 3; ++corner) {
                if (!m_authoredNormal[indices[i + corner]]) {
                    sums[indices[i + corner]] += face;
                }
            }
        }
    }

    u32 m_defaultTexture;
    u32 m_texture; // the texture of the material in force
    std::vector<Vec3> m_positions;
    std::vector<Vec2> m_texcoords;
    std::vector<Vec3> m_normals;
    std::vector<bool> m_authoredNormal; // per mesh vertex
    std::map<Corner, u32> m_corners;
    std::map<u32, usize> m_partOf; // texture -> index into m_parts
    std::vector<MeshPart> m_parts;
    Mesh m_mesh;
};

} // namespace

Mesh decodeObj(std::string_view text, u32 defaultTexture) {
    if (text.size() > kMaxObjBytes) {
        throw FormatError(std::format("OBJ text is larger than {} bytes", kMaxObjBytes));
    }
    ObjDecoder decoder(defaultTexture);
    usize number = 0;
    usize at = 0;
    while (at <= text.size()) {
        const usize end = text.find('\n', at);
        const std::string_view line =
            text.substr(at, (end == std::string_view::npos ? text.size() : end) - at);
        at = end == std::string_view::npos ? text.size() + 1 : end + 1;
        decoder.line(line, ++number);
    }
    return decoder.finish();
}

} // namespace gdl::formats
```

Register the sources: in `src/formats/CMakeLists.txt` replace the line `    ObjWriter.cpp` with

```cmake
    ObjWriter.cpp
    ObjReader.h
    ObjReader.cpp
```

- [ ] **Step 5: Build and run the new tests**

```powershell
$o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
$o | Select-String -Pattern "error|FAILED" | Select-Object -First 30
$o | Select-Object -Last 2
"exit=$LASTEXITCODE"
```

Expected: `exit=0`. Then:

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[obj-reader]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed" | Select-Object -Last 6
```

Expected: `All tests passed (...)`, `exit=0`. If the shipped-model test fails on `parts[0].texture`, check that `assets/archipelago/Items/models/ARCHIPELAGO.obj` has `usemtl tex0` (it was changed from `tex162`). If it fails on `normal.z`, the plane has a zero-area face: print the failing index with `CAPTURE` and fix the test, not the model.

- [ ] **Step 6: Make sure the existing OBJ tests still pass**

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[obj]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed" | Select-Object -Last 6
```

Expected: `All tests passed`, `exit=0`.

- [ ] **Step 7: Format and commit (when commits are wanted)**

```powershell
$cf = "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\Llvm\x64\bin\clang-format.exe"
& $cf -i src/formats/ObjReader.h src/formats/ObjReader.cpp tests/formats/ObjReaderTests.cpp
git add src/formats/ObjReader.h src/formats/ObjReader.cpp src/formats/CMakeLists.txt tests/formats/ObjReaderTests.cpp tests/CMakeLists.txt assets/archipelago/Items/models/ARCHIPELAGO.obj
git commit -m "feat: add a validating, multi-texture OBJ reader"
```

(The OBJ is staged here because its material line changed from `tex162` to `tex0`, which the reader's `tex<N>` rule requires. The rest of `assets/archipelago/Items` is staged with the final documentation commit in Task 10, or earlier if the developer prefers.)

---

### Task 3: OBJ fallback in `ModelSet::load`

When a directory has no `objects.ngc`, its `objects.json` loads the OBJ files its entries name. Each OBJ picks its own textures with `usemtl tex<N>`, so a model may use several. There is no opt-in marker: a manifest entry that names no OBJ file, or an OBJ that cannot be decoded, leaves the whole set unloaded, so a stub such as `{"objects":[{"name":"STALE"}]}` still does not load and the existing test "missing native models fail even when inspection exports exist" keeps passing as written.

**Files:**
- Modify: `src/engine/assets/ModelSet.h`, `src/engine/assets/ModelSet.cpp`
- Create: `tests/engine/assets/ModelSetObjTests.cpp`
- Modify: `tests/CMakeLists.txt` (add after `engine/assets/ModelSetTests.cpp`)

- [ ] **Step 1: Check who else could be affected**

`ModelSet::load` will now succeed on a directory with a usable `objects.json` and no `objects.ngc`, where it used to fail. Find any test or code that relies on the old failure:

```powershell
Select-String -Path tests -Pattern "objects.json" -Recurse -Include *.cpp,*.h | Select-Object -First 40
Select-String -Path src -Pattern "models.load\(|ModelSet.*load\(" -Recurse -Include *.cpp | Select-Object -First 40
```

For each hit, decide whether it expects `load` to return false for a directory that holds a usable `objects.json` (entries with `file` pointing at existing OBJ files) but no `objects.ngc`. The known case, "missing native models fail even when inspection exports exist" in `tests/engine/assets/ModelSetTests.cpp`, uses a stub entry with no `file`, so it still fails to load and still passes. If you find another that expects failure, tell the developer before changing anything; changing an existing test needs their "I UNDERSTAND — this is a breaking change."

- [ ] **Step 2: Write the failing tests**

Create `tests/engine/assets/ModelSetObjTests.cpp`:

```cpp
#include <filesystem>
#include <string>

#include <catch2/catch_test_macros.hpp>

#include "engine/assets/AnimationSet.h"
#include "engine/assets/ItemArchive.h"
#include "engine/assets/ModelSet.h"
#include "engine/io/File.h"

#include "TestSupport.h"

namespace {

using namespace gdl;

constexpr const char* kTriangle = "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2 3\n";

/** A directory holding one OBJ model described by a one-entry manifest. */
std::filesystem::path objSet(std::string_view name,
                             const std::string& objectFields = R"("name":"TRI","file":"models/TRI.obj")",
                             const char* obj = kTriangle) {
    const auto dir = test::scratchDirectory(name);
    std::filesystem::create_directories(dir / "models");
    writeTextFile(dir / "models/TRI.obj", obj);
    writeTextFile(dir / "objects.json", R"({"objects":[{)" + objectFields + "}]}");
    return dir;
}

TEST_CASE("a manifest with no native archive loads its OBJ models", "[model][obj-models]") {
    ModelSet set;
    REQUIRE(set.load(objSet("obj-set", R"("name":"TRI","file":"models/TRI.obj","flags":1)",
                            "v 0 0 0\nv 1 0 0\nv 0 1 0\nusemtl tex7\nf 1 2 3\n")));
    REQUIRE(set.size() == 1);
    REQUIRE(set.find("tri") == 0U);
    CHECK(set.entry(0).triangles == 1);
    CHECK(set.entry(0).flags == 1);
    const Mesh& mesh = set.mesh(0);
    CHECK(mesh.triangleCount() == 1);
    REQUIRE(mesh.parts.size() == 1);
    CHECK(mesh.parts[0].texture == 7);
    CHECK(mesh.alphaTextured());
    CHECK(&set.mesh(0) == &mesh);
}

TEST_CASE("a model with several textures keeps one part per texture", "[model][obj-models]") {
    ModelSet set;
    REQUIRE(set.load(objSet("obj-set-multi", R"("name":"TRI","file":"models/TRI.obj")",
                            "v 0 0 0\nv 1 0 0\nv 0 1 0\nv 2 0 0\nv 3 0 0\nv 2 1 0\n"
                            "usemtl tex1\nf 1 2 3\nusemtl tex3\nf 4 5 6\n")));
    const Mesh& mesh = set.mesh(0);
    REQUIRE(mesh.parts.size() == 2);
    CHECK(mesh.parts[0].texture == 1);
    CHECK(mesh.parts[1].texture == 3);
    CHECK(set.entry(0).triangles == 2);
}

TEST_CASE("faces without a tex material use the manifest's first sub-object texture",
          "[model][obj-models]") {
    ModelSet withTexture;
    REQUIRE(withTexture.load(objSet("obj-set-default-4",
                                    R"("name":"TRI","file":"models/TRI.obj","subObjects":[{"texture":4}])")));
    CHECK(withTexture.mesh(0).parts[0].texture == 4);
    ModelSet without;
    REQUIRE(without.load(objSet("obj-set-default-0")));
    CHECK(without.mesh(0).parts[0].texture == 0);
}

TEST_CASE("unsafe or unusable model entries leave the set unloaded", "[model][obj-models]") {
    const std::string absolute = (std::filesystem::temp_directory_path() / "x.obj").generic_string();
    const std::string fields[] = {
        R"("name":"TRI","file":"../outside.obj")",
        R"("name":"TRI","file":"models/../../outside.obj")",
        R"("name":"TRI","file":")" + absolute + R"(")",
        R"("name":"TRI","file":"models/TRI.txt")",
        R"("name":"TRI","file":"models/MISSING.obj")",
        R"("name":"TRI")",  // no file: a stub, as in an inspection export that names none
        R"("file":"models/TRI.obj")", // no name
    };
    usize n = 0;
    for (const std::string& field : fields) {
        CAPTURE(field);
        ModelSet set;
        CHECK_FALSE(set.load(objSet("obj-set-bad-entry-" + std::to_string(n++), field)));
        CHECK_FALSE(set.loaded());
    }
}

TEST_CASE("a malformed OBJ leaves the whole set unloaded", "[model][obj-models]") {
    ModelSet set;
    CHECK_FALSE(set.load(objSet("obj-set-malformed", R"("name":"TRI","file":"models/TRI.obj")",
                                "v 0 0 0\nf 1 2 3\n")));
    CHECK_FALSE(set.loaded());
    CHECK_FALSE(set.load(objSet("obj-set-lightmap", R"("name":"TRI","file":"models/TRI.obj")",
                                "v 0 0 0\nv 1 0 0\nv 0 1 0\nusemtl tex1_lm2\nf 1 2 3\n")));
}

TEST_CASE("duplicate model names leave the set unloaded", "[model][obj-models]") {
    const auto dir = test::scratchDirectory("obj-set-duplicates");
    std::filesystem::create_directories(dir / "models");
    writeTextFile(dir / "models/A.obj", kTriangle);
    writeTextFile(dir / "objects.json",
                  R"({"objects":[{"name":"TRI","file":"models/A.obj"},)"
                  R"({"name":"tri","file":"models/A.obj"}]})");
    ModelSet set;
    CHECK_FALSE(set.load(dir));
    CHECK_FALSE(set.loaded());
}

TEST_CASE("an empty manifest does not load", "[model][obj-models]") {
    const auto dir = test::scratchDirectory("obj-set-empty-manifest");
    writeTextFile(dir / "objects.json", R"({"objects":[]})");
    ModelSet set;
    CHECK_FALSE(set.load(dir));
}

TEST_CASE("the shipped Archipelago art loads as an item archive",
          "[model][obj-models][archipelago]") {
    const std::filesystem::path dir = GDL_TEST_ARCHIPELAGO_ART_DIR;
    ItemArchive archive;
    REQUIRE(archive.load(dir));
    REQUIRE(archive.loaded());

    const auto model = archive.models.find("ARCHIPELAGO");
    REQUIRE(model.has_value());
    const Mesh& mesh = archive.models.mesh(*model);
    CHECK(mesh.vertices.size() == 92);
    CHECK(mesh.triangleCount() == 160);
    REQUIRE(mesh.parts.size() == 1);
    CHECK(mesh.parts[0].texture == 0); // the model's `usemtl tex0`

    const auto texture = archive.textures.find("ARCHIPELAGO_ICON");
    REQUIRE(texture.has_value());
    CHECK(*texture == mesh.parts[0].texture);
    CHECK(archive.textures.entry(*texture).width == 512);
    CHECK(archive.textures.entry(*texture).height == 512);

    const auto tree = archive.trees.find("ARCHIPELAGO");
    REQUIRE(tree.has_value());
    const TreeInfo& info = archive.trees.tree(*tree);
    REQUIRE(info.nodes.size() == 2);
    CHECK(archive.models.find(info.nodes[1].object).has_value());
    CHECK(info.findSequence("ACTIVE").has_value());
}

} // namespace
```

Register it: in `tests/CMakeLists.txt` replace the line `    engine/assets/ModelSetTests.cpp` with

```cmake
    engine/assets/ModelSetTests.cpp
    engine/assets/ModelSetObjTests.cpp
```

- [ ] **Step 3: Build and see the tests fail**

```powershell
$o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
$o | Select-String -Pattern "error|FAILED" | Select-Object -First 30
"exit=$LASTEXITCODE"
```

Expected: the build succeeds (only existing API is used). Then:

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[obj-models]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed" | Select-Object -Last 8
```

Expected: failures (the OBJ sets and the shipped archive do not load yet), nonzero `exit=`.

- [ ] **Step 4: Declare the fallback**

In `src/engine/assets/ModelSet.h` replace

```cpp
    /** Loads objects.ngc from the supplied directory. */
    bool load(const std::filesystem::path& directory);
```

with

```cpp
    /** Loads objects.ngc from the supplied directory. Without one, loads the OBJ files that the
     * `objects` entries of its objects.json name (`name`, `file`, optional `flags`, and the
     * texture of the first `subObjects` entry as the default for faces that pick none). Each OBJ
     * picks its textures with `usemtl tex<N>`, so a model may have several parts. A directory
     * with neither, an entry without a usable OBJ, or an OBJ that cannot be decoded, is not
     * loaded. */
    bool load(const std::filesystem::path& directory);
```

and replace

```cpp
private:
    bool loadNative(const std::filesystem::path& file);
```

with

```cpp
private:
    bool loadNative(const std::filesystem::path& file);
    /** The OBJ fallback; false, with the set empty, when there is no manifest or it cannot be
     * loaded. */
    bool loadObjManifest(const std::filesystem::path& directory);
```

- [ ] **Step 5: Implement the fallback**

In `src/engine/assets/ModelSet.cpp` add these includes with the others (keep the file's include order: standard, third-party, then project):

```cpp
#include <string>

#include <nlohmann/json.hpp>
```

(after `#include <exception>`), and

```cpp
#include "formats/ObjReader.h"
```

(after `#include "formats/GeometryStream.h"`).

Add this anonymous namespace after `namespace gdl {` and before `ModelSet ModelSet::fromDecoded`:

```cpp
namespace {

constexpr usize kMaxObjModels = 4096;

/** `relative` inside `directory`; throws FormatError for anything else or for a non-OBJ file. */
std::filesystem::path objPath(const std::filesystem::path& directory, const std::string& relative) {
    const std::filesystem::path name(relative);
    if (name.empty() || name.is_absolute() || name.has_root_name() || name.has_root_directory() ||
        toLowerAscii(paths::utf8(name.extension())) != ".obj") {
        throw FormatError("model path is not a relative .obj file: " + relative);
    }
    for (const auto& part : name) {
        if (part == "..") {
            throw FormatError("model path leaves its directory: " + relative);
        }
    }
    return directory / name;
}

/** The texture of the object's first sub-object, or 0 when it lists none. */
u32 defaultTexture(const nlohmann::json& object) {
    const auto found = object.find("subObjects");
    if (found == object.end() || !found->is_array() || found->empty()) {
        return 0;
    }
    return (*found)[0].value("texture", 0U);
}

} // namespace
```

Replace `ModelSet::load` with:

```cpp
bool ModelSet::load(const std::filesystem::path& directory) {
    m_entries.clear();
    m_byName.clear();
    m_meshes.clear();
    m_loaded.clear();
    m_native.reset();
    if (const auto file = AssetLocator(directory).find("objects.ngc")) {
        return loadNative(*file);
    }
    if (loadObjManifest(directory)) {
        return true;
    }
    log::warn("Model set {}: objects.ngc is missing", paths::utf8(directory));
    return false;
}
```

Add after `ModelSet::loadNative`:

```cpp
bool ModelSet::loadObjManifest(const std::filesystem::path& directory) {
    const auto manifest = AssetLocator(directory).find("objects.json");
    if (!manifest) {
        return false;
    }
    try {
        const std::vector<u8> bytes = readFile(*manifest);
        const nlohmann::json root = nlohmann::json::parse(bytes.begin(), bytes.end());
        const nlohmann::json& objects = root.at("objects");
        if (objects.size() > kMaxObjModels) {
            throw FormatError("too many models in the manifest");
        }
        std::vector<ModelSetEntry> entries;
        std::vector<Mesh> meshes;
        for (const nlohmann::json& object : objects) {
            const std::vector<u8> text =
                readFile(objPath(directory, object.at("file").get<std::string>()));
            Mesh mesh = formats::decodeObj(
                std::string_view(reinterpret_cast<const char*>(text.data()), text.size()),
                defaultTexture(object));
            mesh.flags = object.value("flags", 0U);
            ModelSetEntry entry;
            entry.name = object.at("name").get<std::string>();
            entry.flags = mesh.flags;
            entries.push_back(std::move(entry));
            meshes.push_back(std::move(mesh));
        }
        *this = fromDecoded(std::move(entries), std::move(meshes));
        return loaded();
    } catch (const std::exception& e) {
        log::warn("OBJ model set {}: {}", paths::utf8(*manifest), e.what());
        *this = ModelSet{};
        return false;
    }
}
```

- [ ] **Step 6: Build and run the new tests**

```powershell
$o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
$o | Select-String -Pattern "error|FAILED" | Select-Object -First 30
$o | Select-Object -Last 2
"exit=$LASTEXITCODE"
```

Expected: `exit=0` (several hundred files rebuild because `ModelSet.h` changed). Then:

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[obj-models]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed" | Select-Object -Last 6
```

Expected: `All tests passed`, `exit=0`. If the `ItemArchive` test fails on the texture or tree, the cause is in `textures.json` or `animations.json`; read the `OBJ model set`/`Texture set`/`Animation set` warning in the output.

- [ ] **Step 7: Re-run the existing model suites (the contract)**

One tag per command:

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[model]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed" | Select-Object -Last 4
```

Repeat with `"[assets-decoded]"`, `"[assets]"` and `"[unpacked]"` (the last two load real data and can take a couple of minutes; `Doc/verification-reference.md` §6). Expected: `All tests passed`, `exit=0`, matching the Task 0 baseline. In particular "missing native models fail even when inspection exports exist" must still pass unchanged. If a test fails because a directory of inspection exports now loads, show the developer the failing assertion; it is their call (they have approved changing old tests where needed, with the "I UNDERSTAND — this is a breaking change." reply).

- [ ] **Step 8: Format and commit (when commits are wanted)**

```powershell
$cf = "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\Llvm\x64\bin\clang-format.exe"
& $cf -i tests/engine/assets/ModelSetObjTests.cpp
# then run the format script from "Ground rules" for ModelSet.h and ModelSet.cpp
git add src/engine/assets/ModelSet.h src/engine/assets/ModelSet.cpp tests/engine/assets/ModelSetObjTests.cpp tests/CMakeLists.txt
git commit -m "feat: load OBJ models through objects.json when there is no native archive"
```

---

### Task 4: `NoEffect` pickup kind

A pickup that is taken and consumed, plays the short existing pickup sound, shows no card or message, and changes nothing in the character's save.

**Files:**
- Modify: `src/game/players/ItemPickup.h`, `src/game/players/ItemPickup.cpp`
- Modify: `src/game/console/ConsoleCommands.cpp` (the `pickupKindName` switch)
- Create: `tests/game/players/ItemPickupNoEffectTests.cpp`
- Modify: `tests/CMakeLists.txt` (add after `game/players/ItemPickupTests.cpp`)

- [ ] **Step 1: Write the failing tests**

Create `tests/game/players/ItemPickupNoEffectTests.cpp`:

```cpp
#include <algorithm>

#include <catch2/catch_test_macros.hpp>

#include "engine/core/Types.h"

#include "game/characters/Progression.h"
#include "game/players/ItemPickup.h"

namespace {

using namespace gdl;
using namespace gdl::game;
using Outcome = ItemTaking::Outcome;

/** An offer whose amount, flags and strength would matter to any other kind. */
ItemOffer noEffect() {
    return ItemOffer{static_cast<s32>(ItemKind::NoEffect), 7, 3U, 2.0f};
}

TEST_CASE("a no-effect pickup is taken, silent but for one sound, and shows nothing",
          "[game][players][items][no-effect]") {
    CharacterSave save;
    const ItemTaking taking = takeItem(save, noEffect());
    CHECK(taking.outcome == Outcome::Taken);
    CHECK(taking.took());
    CHECK(taking.left == 0);
    CHECK(taking.count == 0);
    CHECK(taking.card.empty());
    CHECK(taking.sound == "S_PICKUPMAGIC");
    CHECK(taking.message == -1);
    CHECK_FALSE(taking.ate);
    CHECK_FALSE(taking.hurt);
}

TEST_CASE("a no-effect pickup grants nothing", "[game][players][items][no-effect]") {
    CharacterSave save;
    save.gold = 100;
    save.progress().inventory.keys = 2;
    const s32 health = save.health();
    const s32 goldFound = save.progress().lifetime.goldFound;
    const auto runes = save.progress().relics.runes;
    const auto pieces = save.progress().relics.gargoylePieces;

    takeItem(save, noEffect());

    CHECK(save.gold == 100);
    CHECK(save.progress().lifetime.goldFound == goldFound);
    CHECK(save.progress().inventory.keys == 2);
    CHECK(save.progress().inventory.potions.empty());
    CHECK(std::ranges::none_of(save.progress().inventory.powerups,
                               [](const PowerupSlot& slot) { return slot.held(); }));
    CHECK(save.health() == health);
    CHECK(save.progress().relics.runes == runes);
    CHECK(save.progress().relics.gargoylePieces == pieces);
}

TEST_CASE("a no-effect pickup is taken even when everything is full",
          "[game][players][items][no-effect]") {
    CharacterSave save;
    save.gold = 99999;
    save.progress().inventory.keys = Inventory::kMostKeys;
    const ItemTaking taking = takeItem(save, noEffect());
    CHECK(taking.outcome == Outcome::Taken);
    CHECK(save.gold == 99999);
    CHECK(save.progress().inventory.keys == Inventory::kMostKeys);
}

TEST_CASE("kinds past the no-effect pickup are still not carried",
          "[game][players][items][no-effect]") {
    CharacterSave save;
    CHECK(takeItem(save, ItemOffer{static_cast<s32>(ItemKind::NoEffect) + 1, 1, 0, 0.0f}).outcome ==
          Outcome::NotCarried);
}

} // namespace
```

Register it: in `tests/CMakeLists.txt` replace the line `    game/players/ItemPickupTests.cpp` with

```cmake
    game/players/ItemPickupTests.cpp
    game/players/ItemPickupNoEffectTests.cpp
```

- [ ] **Step 2: Build and see it fail**

```powershell
$o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
$o | Select-String -Pattern "error|FAILED" | Select-Object -First 30
"exit=$LASTEXITCODE"
```

Expected: an error that `NoEffect` is not a member of `ItemKind`, nonzero `exit=`.

- [ ] **Step 3: Add the kind**

In `src/game/players/ItemPickup.h` replace

```cpp
    GargoyleKey = 16 ///< a piece for the tower's gargoyles: the serpent's, eagle's or lion's
};
```

with

```cpp
    GargoyleKey = 16, ///< a piece for the tower's gargoyles: the serpent's, eagle's or lion's
    NoEffect = 17 ///< taken and gone, granting nothing: the Archipelago model for an item with no
                  ///< equivalent here (no retail type-1 record uses this subtype)
};
```

In `src/game/players/ItemPickup.cpp` replace

```cpp
    if (offer.kind < 0 || offer.kind > static_cast<s32>(ItemKind::GargoyleKey)) {
```

with

```cpp
    if (offer.kind < 0 || offer.kind > static_cast<s32>(ItemKind::NoEffect)) {
```

and add, directly before `default: return {};` at the end of the `switch`:

```cpp
    case ItemKind::NoEffect: return taken(0, {}, kMagicSound);
```

In `src/game/console/ConsoleCommands.cpp` add, after the `case ItemKind::GargoyleKey: return "gargoyle piece";` line:

```cpp
    case ItemKind::NoEffect: return "archipelago item";
```

- [ ] **Step 4: Build and run the tests**

```powershell
$o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
$o | Select-String -Pattern "error|FAILED" | Select-Object -First 30
$o | Select-Object -Last 2
"exit=$LASTEXITCODE"
```

Expected: `exit=0`. If a `-Wswitch` error names another `switch` over `ItemKind`, add a `NoEffect` case there that mirrors its `default`. Then:

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[no-effect]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed" | Select-Object -Last 6
```

Expected: `All tests passed`, `exit=0`. Then the existing suite, one tag:

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[items]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed" | Select-Object -Last 4
```

Expected: matches the Task 0 baseline.

- [ ] **Step 5: Format and commit (when commits are wanted)**

```powershell
$cf = "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\Llvm\x64\bin\clang-format.exe"
& $cf -i tests/game/players/ItemPickupNoEffectTests.cpp
# then run the format script from "Ground rules" for the three modified source files
git add src/game/players/ItemPickup.h src/game/players/ItemPickup.cpp src/game/console/ConsoleCommands.cpp tests/game/players/ItemPickupNoEffectTests.cpp tests/CMakeLists.txt
git commit -m "feat: add a pickup kind that is taken and grants nothing"
```

---

### Task 5: Report a taken pickup as "not granted locally"

`checkTakenPickupLocation` always tells the client the player was handed the location's item, which records an expected echo so the server's copy is not applied twice. A `NoEffect` pickup hands over nothing, so it must report with `obtained = false`.

**Files:**
- Modify: `src/game/level/ArchipelagoLocationChecks.h`, `src/game/level/ArchipelagoLocationChecks.cpp`
- Modify: `src/game/party/PartyPickups.cpp` (`reportTakenLocation`)
- Create: `tests/game/level/ArchipelagoUngrantedPickupTests.cpp`
- Modify: `tests/CMakeLists.txt` (add after `game/level/ArchipelagoItemTableTests.cpp`)

- [ ] **Step 1: Write the failing tests**

Create `tests/game/level/ArchipelagoUngrantedPickupTests.cpp`:

```cpp
#include <cstdint>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "engine/archipelago/ArchipelagoClient.h"

#include "game/level/ArchipelagoLocationChecks.h"
#include "game/level/Breakables.h"
#include "game/level/Chests.h"

// A floor location needs no game data here: the report is driven directly, with an Apple the
// seed put at "Town - Fields - Runestone" (location 62, layout instance 466 of LEVELG1).
namespace {

using namespace gdl;
using namespace gdl::game;
using gdl::archipelago::ArchipelagoClient;

constexpr int64_t kRunestoneLocation = 62;
constexpr int64_t kRunestoneInstance = 466;
constexpr int64_t kAppleItem = 1010;

struct Session {
    ArchipelagoClient client;
    std::vector<int64_t> sent;
    Chests chests;
    Breakables barrels;

    Session() {
        ArchipelagoClient::resetSessionForTest();
        client.markActive();
        client.setArchipelagoModeSelected(true);
        client.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready);
        client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
        ArchipelagoClient::ingestItemClearForTest();
        client.bindCheckedSession("seed", 1);
        client.loadReceivedLedger("");
        ArchipelagoClient::ingestValidLocationsForTest("[62]");
        client.cacheAssignmentForTest(kRunestoneLocation, "Apple");
        client.setSendObserverForTest([this](int64_t id) { sent.push_back(id); });
    }
    ~Session() { ArchipelagoClient::resetSessionForTest(); }
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;

    std::vector<int64_t> pending() {
        client.pumpReceipts();
        std::vector<int64_t> ids;
        for (const auto& item : client.takePendingItems()) {
            ids.push_back(item.itemId);
        }
        return ids;
    }
};

TEST_CASE("a floor pickup that handed over its item swallows the server's echo",
          "[archipelago][taken-pickup][no-effect][receipts]") {
    Session s;
    checkTakenPickupLocation("LEVELG1", s.chests, s.barrels, 0, kRunestoneInstance);
    CHECK(s.sent == std::vector<int64_t>{kRunestoneLocation});
    ArchipelagoClient::ingestItemReceivedForTest(kAppleItem);
    CHECK(s.pending().empty());
}

TEST_CASE("a floor pickup that granted nothing reports and leaves the echo to arrive",
          "[archipelago][taken-pickup][no-effect][receipts]") {
    Session s;
    checkTakenPickupLocation("LEVELG1", s.chests, s.barrels, 0, kRunestoneInstance,
                             /*granted=*/false);
    CHECK(s.sent == std::vector<int64_t>{kRunestoneLocation});
    ArchipelagoClient::ingestItemReceivedForTest(kAppleItem);
    CHECK(s.pending() == std::vector<int64_t>{kAppleItem});
}

TEST_CASE("an ungranted pickup is still reported only once", "[archipelago][taken-pickup][no-effect]") {
    Session s;
    checkTakenPickupLocation("LEVELG1", s.chests, s.barrels, 0, kRunestoneInstance, false);
    checkTakenPickupLocation("LEVELG1", s.chests, s.barrels, 0, kRunestoneInstance, false);
    CHECK(s.sent == std::vector<int64_t>{kRunestoneLocation});
}

} // namespace
```

Register it: in `tests/CMakeLists.txt` replace the line `    game/level/ArchipelagoItemTableTests.cpp` with

```cmake
    game/level/ArchipelagoItemTableTests.cpp
    game/level/ArchipelagoUngrantedPickupTests.cpp
```

- [ ] **Step 2: Build and see it fail**

```powershell
$o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
$o | Select-String -Pattern "error|FAILED" | Select-Object -First 30
"exit=$LASTEXITCODE"
```

Expected: an error that `checkTakenPickupLocation` takes five arguments (too many arguments), nonzero `exit=`.

- [ ] **Step 3: Add the parameter**

In `src/game/level/ArchipelagoLocationChecks.h` replace the declaration and its comment tail

```cpp
 * is no location sends nothing. Game thread only. */
void checkTakenPickupLocation(std::string_view levelName, const Chests& chests,
                              const Breakables& barrels, usize item, int64_t placedInstance);
```

with

```cpp
 * is no location sends nothing. @p granted is false for a pickup that handed the player nothing
 * (the generic Archipelago model): the check is then reported without recording an expected
 * echo, so the server's item still arrives. Game thread only. */
void checkTakenPickupLocation(std::string_view levelName, const Chests& chests,
                              const Breakables& barrels, usize item, int64_t placedInstance,
                              bool granted = true);
```

In `src/game/level/ArchipelagoLocationChecks.cpp` replace the whole `checkTakenPickupLocation` definition with:

```cpp
void checkTakenPickupLocation(std::string_view levelName, const Chests& chests,
                              const Breakables& barrels, usize item, int64_t placedInstance,
                              bool granted) {
    if (const auto chest = chests.instanceHolding(item)) {
        checkLevelLocation(levelName, *chest, granted); // a chest's item reports the chest's location
        return;
    }
    if (const auto barrel = barrels.instanceReleasing(item)) {
        checkLevelLocation(levelName, *barrel, granted && barrels.swapped(*barrel));
        return;
    }
    checkLevelLocation(levelName, placedInstance, granted);
}
```

In `src/game/party/PartyPickups.cpp` replace

```cpp
void reportTakenLocation(const LevelWorld& world, const Chests& chests, const Breakables& barrels,
                         const Pickup& pickup) {
    checkTakenPickupLocation(world.ref().directoryName(), chests, barrels, pickup.item,
                             static_cast<int64_t>(world.placedItems().item(pickup.item).instance));
}
```

with

```cpp
void reportTakenLocation(const LevelWorld& world, const Chests& chests, const Breakables& barrels,
                         const Pickup& pickup) {
    // The generic Archipelago model hands the player nothing, so the seed's item (when it is
    // ours) must still arrive by the server's echo.
    const bool granted = pickup.subtype != static_cast<s32>(ItemKind::NoEffect);
    checkTakenPickupLocation(world.ref().directoryName(), chests, barrels, pickup.item,
                             static_cast<int64_t>(world.placedItems().item(pickup.item).instance),
                             granted);
}
```

- [ ] **Step 4: Build and run**

```powershell
$o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
$o | Select-String -Pattern "error|FAILED" | Select-Object -First 30
$o | Select-Object -Last 2
"exit=$LASTEXITCODE"
```

Expected: `exit=0`. Then:

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[no-effect]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed" | Select-Object -Last 6
```

Expected: `All tests passed`, `exit=0`. Then the existing taken-pickup and location-check suites (one tag per command):

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[taken-pickup]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed" | Select-Object -Last 4
```

Repeat with `"[location-check]"`. Expected: `All tests passed`, `exit=0` (the default `granted = true` keeps every existing caller's behavior).

- [ ] **Step 5: Format and commit (when commits are wanted)**

```powershell
$cf = "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\Llvm\x64\bin\clang-format.exe"
& $cf -i tests/game/level/ArchipelagoUngrantedPickupTests.cpp
# then run the format script from "Ground rules" for the three modified source files
git add src/game/level/ArchipelagoLocationChecks.h src/game/level/ArchipelagoLocationChecks.cpp src/game/party/PartyPickups.cpp tests/game/level/ArchipelagoUngrantedPickupTests.cpp tests/CMakeLists.txt
git commit -m "feat: report a pickup that granted nothing without swallowing the server echo"
```


---

### Task 6: The generic item record and the client's additive "generic" pass

`ArchipelagoClient` gains a second pass that visits exactly the locations whose item has no in-game equivalent. The existing passes, mappings and tests are not touched. The `ARCHIPELAGO` record lives in its own small module, not in the generated item table (the generated table's size and art rules are asserted by existing tests).

**Files:**
- Create: `src/game/level/ArchipelagoGenericItem.h`, `src/game/level/ArchipelagoGenericItem.cpp`
- Modify: `src/game/CMakeLists.txt` (add after `level/ArchipelagoItemArt.cpp`)
- Modify: `src/engine/archipelago/ArchipelagoClient.h`, `src/engine/archipelago/ArchipelagoClient.cpp`
- Create: `tests/game/level/ArchipelagoGenericItemTests.cpp`, `tests/engine/archipelago/ArchipelagoGenericOverrideTests.cpp`
- Modify: `tests/CMakeLists.txt`

- [ ] **Step 1: Write the failing module tests**

Create `tests/game/level/ArchipelagoGenericItemTests.cpp`:

```cpp
#include <catch2/catch_test_macros.hpp>

#include "game/level/ArchipelagoGenericItem.h"
#include "game/level/ArchipelagoItemArt.h"
#include "game/level/ArchipelagoItemTable.h"
#include "game/players/ItemPickup.h"

namespace {

using namespace gdl;
using namespace gdl::game;

TEST_CASE("the generic record is a pickup of the no-effect kind",
          "[archipelago][generic-item]") {
    const ItemInfo& info = genericItemInfo();
    CHECK(info.type == ItemInfo::kPowerup);
    CHECK(info.subtype == static_cast<s32>(ItemKind::NoEffect));
    CHECK(info.name == kGenericItemRecord);
    CHECK(info.choices.empty());
    CHECK(info.radius > 0.0f);
    CHECK(info.collisionType == 1);
}

TEST_CASE("the generic record stays out of the generated item table and the retail art table",
          "[archipelago][generic-item]") {
    CHECK(findArchipelagoItem(kGenericItemRecord) == -1);
    CHECK(archipelagoArtArchive(kGenericItemRecord).empty());
    for (const ItemInfo& info : archipelagoItemInfos()) {
        CAPTURE(info.name);
        CHECK_FALSE(info.type == ItemInfo::kPowerup && info.subtype == kGenericItemSubtype);
    }
}

TEST_CASE("the art root is set globally and restored by the scoped helper",
          "[archipelago][generic-item]") {
    setGenericItemArtRoot("first");
    {
        const ScopedGenericItemArtRootForTest scoped("second");
        CHECK(genericItemArtRoot() == "second");
    }
    CHECK(genericItemArtRoot() == "first");
    setGenericItemArtRoot({});
    CHECK(genericItemArtRoot().empty());
}

} // namespace
```

- [ ] **Step 2: Write the failing client tests**

Create `tests/engine/archipelago/ArchipelagoGenericOverrideTests.cpp`:

```cpp
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "engine/archipelago/ArchipelagoClient.h"
#include "engine/archipelago/ProgressionItems.h"

namespace {

using namespace gdl::archipelago;

constexpr int kOther = ArchipelagoClient::kTestOwnSlot + 1;
constexpr const char* kLevelUnlock = "Battlefield - Citadel Unlock"; // item id 1152

struct Call {
    int64_t instanceId;
    ItemMapping item;
};
using Collect = std::function<bool(int64_t, const ItemMapping&)>;

struct Seed {
    ArchipelagoClient client;
    Seed() {
        ArchipelagoClient::resetSessionForTest();
        client.markActive();
        client.setArchipelagoModeSelected(true);
        client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
    }
    ~Seed() { ArchipelagoClient::resetSessionForTest(); }
    Seed(const Seed&) = delete;
    Seed& operator=(const Seed&) = delete;

    void listed(std::string_view ids) { ArchipelagoClient::ingestValidLocationsForTest(std::string{ids}); }
    void toggle(std::string_view key) {
        ArchipelagoClient::ingestSlotOptionForTest(key, "true");
    }

    std::vector<Call> generic(int32_t type, std::string_view level = "LEVELG1") {
        std::vector<Call> calls;
        const Collect collect = [&](int64_t id, const ItemMapping& item) {
            calls.push_back({id, item});
            return true;
        };
        client.applyGenericOverrides(level, type, collect);
        return calls;
    }
    std::vector<Call> runestones(std::string_view level = "LEVELG1") {
        std::vector<Call> calls;
        client.applyRunestoneOverrides(level, [&](int64_t id, const ItemMapping& item) {
            calls.push_back({id, item});
            return true;
        });
        return calls;
    }
};

TEST_CASE("another player's item is visited by the generic pass only",
          "[archipelago][generic-item]") {
    Seed s;
    s.listed("[62]");
    s.client.cacheAssignmentForTest(62, "Key", kOther);
    CHECK(s.runestones().empty()); // unchanged: another player's item keeps the vanilla contents
    const auto calls = s.generic(kLocationTypeRunestone);
    REQUIRE(calls.size() == 1);
    CHECK(calls[0].instanceId == 466);
    CHECK(calls[0].item.recordName == "ARCHIPELAGO");
    CHECK(calls[0].item.name == "Archipelago Item");
    CHECK(calls[0].item.gameItemType == 1);
    CHECK(calls[0].item.gameItemSubId == 17);
}

TEST_CASE("an own item with an in-game equivalent is not visited by the generic pass",
          "[archipelago][generic-item]") {
    Seed s;
    s.listed("[62]");
    s.client.cacheAssignmentForTest(62, "Apple");
    CHECK(s.runestones().size() == 1);
    CHECK(s.generic(kLocationTypeRunestone).empty());
}

TEST_CASE("an own level unlock keeps its mapping in the old pass and is visited by the generic pass",
          "[archipelago][generic-item]") {
    Seed s;
    s.listed("[62]");
    s.client.cacheAssignmentForTest(62, kLevelUnlock);
    const auto old = s.runestones();
    REQUIRE(old.size() == 1);
    CHECK(old[0].item.recordName == "APPLE"); // the mapping is unchanged; the level skips it
    CHECK(isFlagItem(old[0].item.archipelagoId));
    CHECK(s.generic(kLocationTypeRunestone).size() == 1);
}

TEST_CASE("every shard, realm unlock and level unlock item is visited by the generic pass",
          "[archipelago][generic-item]") {
    Seed s;
    s.listed("[62]");
    for (const ProgressionItem& item : progressionItems()) {
        CAPTURE(item.name);
        s.client.cacheAssignmentForTest(62, item.name);
        CHECK(s.generic(kLocationTypeRunestone).size() == 1);
    }
}

TEST_CASE("an own item the game does not know stays out of both passes",
          "[archipelago][generic-item]") {
    Seed s;
    s.listed("[62]");
    s.client.cacheAssignmentForTest(62, "Not An Item");
    CHECK(s.runestones().empty());
    CHECK(s.generic(kLocationTypeRunestone).empty());
}

TEST_CASE("another player's item with any name is visited", "[archipelago][generic-item]") {
    Seed s;
    s.listed("[62]");
    s.client.cacheAssignmentForTest(62, "Not An Item", kOther);
    CHECK(s.generic(kLocationTypeRunestone).size() == 1);
}

TEST_CASE("the generic pass follows the same gates as the old passes",
          "[archipelago][generic-item]") {
    struct Row {
        int32_t type;
        int64_t location;
        int64_t instance;
        const char* level;
        std::string_view toggle; // empty: the type has no toggle
    };
    const Row rows[] = {
        {kLocationTypeChest, 1, 30, "LEVELG1", ArchipelagoClient::kChestRandomizationKey},
        {kLocationTypeBarrel, 29, 14, "LEVELG1", ArchipelagoClient::kBarrelRandomizationKey},
        {kLocationTypeRunestone, 62, 466, "LEVELG1", {}},
        {kLocationTypeGargoyleKey, 64, 465, "LEVELG1", ArchipelagoClient::kGargoyleKeyRandomizationKey},
        {kLocationTypeLegend, 1077, 441, "LEVELG3", ArchipelagoClient::kLegendRandomizationKey},
    };
    for (const Row& row : rows) {
        CAPTURE(row.type, row.location);
        const std::string ids = "[" + std::to_string(row.location) + "]";
        {
            Seed s; // toggled on and listed: visited
            if (!row.toggle.empty()) {
                s.toggle(row.toggle);
            }
            s.listed(ids);
            s.client.cacheAssignmentForTest(row.location, "Key", kOther);
            const auto calls = s.generic(row.type, row.level);
            REQUIRE(calls.size() == 1);
            CHECK(calls[0].instanceId == row.instance);
        }
        if (!row.toggle.empty()) {
            Seed s; // toggled off: not visited
            s.listed(ids);
            s.client.cacheAssignmentForTest(row.location, "Key", kOther);
            CHECK(s.generic(row.type, row.level).empty());
        }
        {
            Seed s; // not in the seed: not visited
            if (!row.toggle.empty()) {
                s.toggle(row.toggle);
            }
            s.listed("[99999]");
            s.client.cacheAssignmentForTest(row.location, "Key", kOther);
            CHECK(s.generic(row.type, row.level).empty());
        }
        {
            Seed s; // another level: not visited
            if (!row.toggle.empty()) {
                s.toggle(row.toggle);
            }
            s.listed(ids);
            s.client.cacheAssignmentForTest(row.location, "Key", kOther);
            CHECK(s.generic(row.type, "LEVELD3").empty());
        }
    }
}

TEST_CASE("without a known slot or the mode the generic pass visits nothing",
          "[archipelago][generic-item]") {
    {
        Seed s;
        s.listed("[62]");
        s.client.cacheAssignmentForTest(62, "Key", kOther);
        s.client.setOwnSlotForTest(-1);
        CHECK(s.generic(kLocationTypeRunestone).empty());
    }
    {
        Seed s;
        s.listed("[62]");
        s.client.cacheAssignmentForTest(62, "Key", kOther);
        s.client.setArchipelagoModeSelected(false);
        CHECK(s.generic(kLocationTypeRunestone).empty());
    }
}

TEST_CASE("a callback that declines is tolerated", "[archipelago][generic-item]") {
    Seed s;
    s.listed("[62]");
    s.client.cacheAssignmentForTest(62, "Key", kOther);
    const Collect decline = [](int64_t, const ItemMapping&) { return false; };
    CHECK_NOTHROW(s.client.applyGenericOverrides("LEVELG1", kLocationTypeRunestone, decline));
    CHECK_NOTHROW(s.client.applyGenericOverrides("LEVELG1", kLocationTypeRunestone, {}));
}

TEST_CASE("hasGenericItems tells which levels need the model", "[archipelago][generic-item]") {
    Seed s;
    s.listed("[62]");
    CHECK_FALSE(s.client.hasGenericItems("LEVELG1")); // nothing assigned yet
    s.client.cacheAssignmentForTest(62, "Key", kOther);
    CHECK(s.client.hasGenericItems("LEVELG1"));
    CHECK(s.client.hasGenericItems("levelg1")); // the level match ignores case
    CHECK_FALSE(s.client.hasGenericItems("LEVELD3"));
    CHECK_FALSE(s.client.hasGenericItems(""));
    s.client.cacheAssignmentForTest(62, "Apple");
    CHECK_FALSE(s.client.hasGenericItems("LEVELG1"));
}

TEST_CASE("the generic stand-in is in no mapping table", "[archipelago][generic-item]") {
    const ItemMapping& mapping = ArchipelagoClient::genericItemMapping();
    CHECK(mapping.archipelagoId == 0);
    CHECK(ArchipelagoClient::findItemMappingById(0) == nullptr);
    CHECK(ArchipelagoClient::getItemMapping("Archipelago Item") == nullptr);
    CHECK(&mapping == &ArchipelagoClient::genericItemMapping());
}

} // namespace
```

Register both: in `tests/CMakeLists.txt` replace the line `    game/level/ArchipelagoItemTableTests.cpp` with

```cmake
    game/level/ArchipelagoItemTableTests.cpp
    game/level/ArchipelagoGenericItemTests.cpp
```

(keep the `ArchipelagoUngrantedPickupTests.cpp` line added in Task 5 where it is) and replace the line `    engine/archipelago/ArchipelagoLocationCheckTests.cpp` with

```cmake
    engine/archipelago/ArchipelagoLocationCheckTests.cpp
    engine/archipelago/ArchipelagoGenericOverrideTests.cpp
```

If either anchor line is not present exactly once, search with `grep_search` for the file name and add the new entry on the line after it.

- [ ] **Step 3: Build and see it fail**

```powershell
$o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
$o | Select-String -Pattern "error|FAILED" | Select-Object -First 30
"exit=$LASTEXITCODE"
```

Expected: errors naming the missing `ArchipelagoGenericItem.h`, `applyGenericOverrides`, `hasGenericItems` and `genericItemMapping`; nonzero `exit=`.

- [ ] **Step 4: Write the generic item module**

Create `src/game/level/ArchipelagoGenericItem.h`:

```cpp
#pragma once

#include <filesystem>
#include <string_view>
#include <utility>

#include "engine/assets/WorldLayout.h"
#include "engine/core/Types.h"

namespace gdl::game {

/** The record, animation tree and model name of the generic Archipelago item: the one look of
 * every item that has no in-game equivalent. */
inline constexpr std::string_view kGenericItemRecord = "ARCHIPELAGO";
/** The name its art archive goes by in logs and native-state keys. */
inline constexpr std::string_view kGenericItemArchive = "ARCHIPELAGO/ITEMS";
/** Its item subtype: ItemKind::NoEffect (checked in ArchipelagoGenericItem.cpp). */
inline constexpr s32 kGenericItemSubtype = 17;

/** The item record Archipelago mode appends after the generated table: a floor pickup of the
 * no-effect kind. It is kept out of the generated table (baked from LEVELT2) on purpose. */
const ItemInfo& genericItemInfo();

/** The directory holding the generic art (objects.json, textures.json, animations.json and the
 * files they name). Set once at start-up; empty when the art is not installed. Not locked: set
 * it before any level loads. */
void setGenericItemArtRoot(std::filesystem::path root);
const std::filesystem::path& genericItemArtRoot();

/** Test only (not thread-safe): sets the art root for its own lifetime, then restores the
 * previous one, so a failing REQUIRE cannot leak it into later tests. */
class ScopedGenericItemArtRootForTest {
public:
    explicit ScopedGenericItemArtRootForTest(std::filesystem::path root)
        : m_previous(genericItemArtRoot()) {
        setGenericItemArtRoot(std::move(root));
    }
    ~ScopedGenericItemArtRootForTest() { setGenericItemArtRoot(std::move(m_previous)); }
    ScopedGenericItemArtRootForTest(const ScopedGenericItemArtRootForTest&) = delete;
    ScopedGenericItemArtRootForTest& operator=(const ScopedGenericItemArtRootForTest&) = delete;

private:
    std::filesystem::path m_previous;
};

} // namespace gdl::game
```

Create `src/game/level/ArchipelagoGenericItem.cpp`:

```cpp
#include "game/level/ArchipelagoGenericItem.h"

#include <string>

#include "game/players/ItemPickup.h"

namespace gdl::game {

namespace {

static_assert(kGenericItemSubtype == static_cast<s32>(ItemKind::NoEffect),
              "the generic record must be the no-effect pickup kind");

std::filesystem::path& artRoot() {
    static std::filesystem::path root;
    return root;
}

} // namespace

const ItemInfo& genericItemInfo() {
    static const ItemInfo info = [] {
        ItemInfo record;
        record.type = ItemInfo::kPowerup;
        record.subtype = kGenericItemSubtype;
        record.name = std::string(kGenericItemRecord);
        record.radius = 0.5f; // like the ordinary floor pickups of the generated table
        record.height = 2.0f;
        record.collisionType = 1;
        record.armor = -1;
        record.activeType = 16;
        return record;
    }();
    return info;
}

void setGenericItemArtRoot(std::filesystem::path root) {
    artRoot() = std::move(root);
}

const std::filesystem::path& genericItemArtRoot() {
    return artRoot();
}

} // namespace gdl::game
```

In `src/game/CMakeLists.txt` replace the line `    level/ArchipelagoItemArt.cpp` with

```cmake
    level/ArchipelagoItemArt.cpp
    level/ArchipelagoGenericItem.h
    level/ArchipelagoGenericItem.cpp
```

(If `ItemInfo` does not default-initialize a field the lambda leaves out, set it explicitly to the value of the `KEY` row of `src/game/level/ArchipelagoItemTable.cpp`: `{1, 2, "KEY", 0.5f, 2.0f, 0.0f, 0.0f, 1, 0U, {0,0,0}, 0U, 0U, 1, -1, 0, 16, 0, 0, {}}`, keeping `subtype`, `name` and `value` as above.)

- [ ] **Step 5: Declare the client additions**

In `src/engine/archipelago/ArchipelagoClient.h` replace

```cpp
    void applyBarrelOverrides(std::string_view levelName, const ChestOverrideFn& applyOne);
```

with

```cpp
    void applyBarrelOverrides(std::string_view levelName, const ChestOverrideFn& applyOne);

    /**
     * The stand-in applyGenericOverrides hands its callback: the generic Archipelago model, a
     * pickup of record "ARCHIPELAGO" that is taken and grants nothing. It has Archipelago item
     * id 0 and is in no mapping table (getItemMapping and findItemMappingById never return it).
     */
    static const ItemMapping& genericItemMapping();

    /**
     * Visits the locations of levelName and the given type (kLocationTypeChest, Barrel,
     * Runestone, GargoyleKey or Legend) that the apply*Overrides passes leave vanilla because
     * their item has no in-game equivalent: another player's item, and the player's own shard,
     * realm unlock and level unlock items (flag items, which the other passes only stand in as
     * Apples). The same gates apply as for those passes: the mode, a known own slot, the type's
     * randomization setting and the seed's valid locations. Calls applyOne with the
     * location's ItemInstance id and genericItemMapping(); a false return keeps the location
     * vanilla. Does nothing for an empty levelName or applyOne. Game thread only.
     */
    void applyGenericOverrides(std::string_view levelName, int32_t type,
                               const ChestOverrideFn& applyOne);

    /** Whether any chest, barrel, runestone, legend or gargoyle key location of levelName
     * would be visited by applyGenericOverrides now, so the level knows to load the model.
     * Has no side effects. */
    bool hasGenericItems(std::string_view levelName) const;
```

and replace

```cpp
    void applyOverrides(std::string_view levelName, int32_t type, std::string_view label,
                        const ChestOverrideFn& applyOne);
```

with

```cpp
    void applyOverrides(std::string_view levelName, int32_t type, std::string_view label,
                        const ChestOverrideFn& applyOne);

    // Why a location of the given type cannot be swapped (its randomization setting is off, or
    // the seed does not list it), or an empty view when it can. forEachLevelLocation and the
    // generic pass both use it, so the gates exist once.
    std::string_view swapBlockedReason(int32_t type, const LocationInfo& location) const;
    // Whether the location's assigned item has no in-game equivalent (see applyGenericOverrides).
    bool wantsGenericArt(const LocationInfo& location, int slot) const;
    void forEachGenericLocation(
        std::string_view levelName, int32_t type, int slot,
        const std::function<void(const std::string&, const LocationInfo&)>& visit) const;
```

- [ ] **Step 6: Implement the client additions**

In `src/engine/archipelago/ArchipelagoClient.cpp` replace

```cpp
constexpr int32_t kSubTimeBomb = 44;
```

with

```cpp
constexpr int32_t kSubTimeBomb = 44;
constexpr int32_t kSubNoEffect = 17; // the generic Archipelago model: taken, grants nothing
```

and add this after the end of `ArchipelagoClient::assignedRecordNames` (that is, after the lines `    std::ranges::sort(names);` / `    names.erase(std::ranges::unique(names).begin(), names.end());` / `    return names;` / `}`):

```cpp

const ItemMapping& ArchipelagoClient::genericItemMapping() {
    static const ItemMapping mapping{"Archipelago Item", 0,           kTypePowerup,
                                     kSubNoEffect,       "ARCHIPELAGO", kFiller};
    return mapping;
}

std::string_view ArchipelagoClient::swapBlockedReason(int32_t type,
                                                      const LocationInfo& location) const {
    const bool listed = isValidLocation(location.archipelagoId);
    switch (type) {
    case kLocationTypeChest: return m_chestRandomization.load() && listed ? "" : "chest not randomized";
    case kLocationTypeRunestone: return listed ? "" : "not in this seed";
    case kLocationTypeGargoyleKey:
        return m_gargoyleKeyRandomization.load() && listed ? "" : "gargoyle key not randomized";
    case kLocationTypeLegend:
        return m_legendRandomization.load() && listed ? "" : "legend not randomized";
    case kLocationTypeBarrel:
        return m_barrelRandomization.load() && listed ? "" : "barrel not randomized";
    default: return "not a swappable location";
    }
}

bool ArchipelagoClient::wantsGenericArt(const LocationInfo& location, int slot) const {
    const auto found = assignment(location.archipelagoId);
    if (!found) {
        return false; // no assignment yet: the location stays vanilla for this visit
    }
    if (found->player != slot) {
        return true; // another player's item, of any game
    }
    const ItemMapping* const mapping = getItemMapping(found->itemName);
    return mapping != nullptr && isFlagItem(mapping->archipelagoId);
}

void ArchipelagoClient::forEachGenericLocation(
    std::string_view levelName, int32_t type, int slot,
    const std::function<void(const std::string&, const LocationInfo&)>& visit) const {
    for (const auto& [name, location] : LOCATION_NAME_TO_ID) {
        if (location.type == type && equalsIgnoreCase(location.level, levelName) &&
            swapBlockedReason(type, location).empty() && wantsGenericArt(location, slot)) {
            visit(name, location);
        }
    }
}

void ArchipelagoClient::applyGenericOverrides(std::string_view levelName, int32_t type,
                                              const ChestOverrideFn& applyOne) {
    const int slot = ownSlot();
    if (!m_archipelagoModeSelected || !applyOne || levelName.empty() || slot < 0) {
        return;
    }
    int applied = 0;
    forEachGenericLocation(
        levelName, type, slot, [&](const std::string& name, const LocationInfo& location) {
            if (applyOne(location.localGameInstanceId, genericItemMapping())) {
                ++applied;
            } else {
                log::trace("Archipelago: {} kept vanilla (generic model not placed)", name);
            }
        });
    log::info("Archipelago: generic model overrides (location type {}) applied={}", type, applied);
}

bool ArchipelagoClient::hasGenericItems(std::string_view levelName) const {
    const int slot = ownSlot();
    if (!m_archipelagoModeSelected || levelName.empty() || slot < 0) {
        return false;
    }
    bool found = false;
    for (const int32_t type : {kLocationTypeChest, kLocationTypeRunestone, kLocationTypeGargoyleKey,
                               kLocationTypeLegend, kLocationTypeBarrel}) {
        forEachGenericLocation(levelName, type, slot,
                               [&](const std::string&, const LocationInfo&) { found = true; });
    }
    return found;
}
```

(`isFlagItem` comes from `engine/archipelago/ProgressionItems.h`; if `ArchipelagoClient.cpp` does not already include it, add `#include "engine/archipelago/ProgressionItems.h"` with the other project includes.)

Now remove the duplicated gate logic: make `forEachLevelLocation` use `swapBlockedReason`. In `ArchipelagoClient::forEachLevelLocation` replace the five consecutive blocks that begin `if (type == kLocationTypeChest &&`, `if (type == kLocationTypeRunestone && !isValidLocation(...))`, `if (type == kLocationTypeGargoyleKey &&`, `if (type == kLocationTypeLegend &&` and `if (type == kLocationTypeBarrel &&` (everything between the level check `continue; // belongs to another level; not counted as vanilla }` and the final `visit(name, location, slot < 0 ? nullptr : resolveOverride(location, slot, logSkips));`) with:

```cpp
        if (const std::string_view reason = swapBlockedReason(type, location); !reason.empty()) {
            if (logSkips) {
                log::trace("Archipelago: {} kept vanilla ({})", name, reason);
            }
            visit(name, location, nullptr);
            continue;
        }
```

This is behavior-preserving: the reasons are the same strings the old blocks logged, and only chest, runestone, gargoyle key, legend and barrel types reach it (the loop already filters on `location.type != type`, and the callers pass only those five). The old tests assert the visits and the applied calls, not the trace text, so **no existing test needs to change**. If one does fail, the developer has approved changing old Archipelago tests rather than duplicating code, but only after you show them the failing assertion and they reply "I UNDERSTAND — this is a breaking change."; list the tests touched in the PR description.

- [ ] **Step 7: Build and run**

```powershell
$o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
$o | Select-String -Pattern "error|FAILED" | Select-Object -First 30
$o | Select-Object -Last 2
"exit=$LASTEXITCODE"
```

Expected: `exit=0` (many files rebuild; `ArchipelagoClient.h` changed). Then:

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[generic-item]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed" | Select-Object -Last 8
```

Expected: `All tests passed`, `exit=0`. If the parity test fails for one row, compare that row's gate with the matching `if (type == ...)` block in `forEachLevelLocation` and fix `swapBlockedReason`, never the old function. If a location's instance id differs from the table above, read the real one from `src/engine/archipelago/ArchipelagoLocations.inc` and fix the row.

- [ ] **Step 8: Re-run the existing Archipelago suite (the contract)**

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[archipelago]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed" | Select-Object -Last 4
```

Expected: `All tests passed`, `exit=0`, with the case count equal to the Task 0 baseline plus the new cases of Tasks 2 to 6 tagged `[archipelago]`.

- [ ] **Step 9: Format and commit (when commits are wanted)**

```powershell
$cf = "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\Llvm\x64\bin\clang-format.exe"
& $cf -i src/game/level/ArchipelagoGenericItem.h src/game/level/ArchipelagoGenericItem.cpp tests/game/level/ArchipelagoGenericItemTests.cpp tests/engine/archipelago/ArchipelagoGenericOverrideTests.cpp
# then run the format script from "Ground rules" for ArchipelagoClient.h and ArchipelagoClient.cpp
git add src/game/level/ArchipelagoGenericItem.h src/game/level/ArchipelagoGenericItem.cpp src/game/CMakeLists.txt src/engine/archipelago/ArchipelagoClient.h src/engine/archipelago/ArchipelagoClient.cpp tests/game/level/ArchipelagoGenericItemTests.cpp tests/engine/archipelago/ArchipelagoGenericOverrideTests.cpp tests/CMakeLists.txt
git commit -m "feat: add the generic Archipelago record and a client pass for items with no in-game equivalent"
```

---

### Task 7: Run-time art root, start-up wiring and packaging

The game must find `assets/archipelago/Items` in a developer build and in a release package, independent of the retail asset directory.

**Files:**
- Modify: `src/game/app/AssetRoots.h`, `src/game/app/AssetRoots.cpp`
- Create: `tests/game/app/AssetRootsArchipelagoTests.cpp`
- Modify: `tests/CMakeLists.txt` (add after `game/app/AssetRootsTests.cpp`)
- Modify: `src/game/main.cpp`
- Modify: `scripts/release/package.py`
- Modify: `tests/scripts/test_package.py` (add two test methods; no existing method changes)

- [ ] **Step 1: Write the failing root tests**

Create `tests/game/app/AssetRootsArchipelagoTests.cpp`:

```cpp
#include <filesystem>

#include <catch2/catch_test_macros.hpp>

#include "TestSupport.h"
#include "game/app/AssetRoots.h"

namespace {

using namespace gdl;
using namespace gdl::game;

TEST_CASE("packaged Archipelago art overrides the developer path regardless of casing",
          "[game][asset-roots][archipelago]") {
    const auto root = test::scratchDirectory("asset-roots-art-packaged");
    std::filesystem::create_directories(root / "ArChiPelago" / "items");
    const auto roots = resolveAssetRoots(root, "developer/assets", "developer/data", "developer/art");
    REQUIRE(roots.archipelagoArt == root / "ArChiPelago" / "items");
}

TEST_CASE("the developer Archipelago art path is used without a packaged tree",
          "[game][asset-roots][archipelago]") {
    const auto root = test::scratchDirectory("asset-roots-art-developer");
    const auto roots = resolveAssetRoots(root, "developer/assets", "developer/data", "developer/art");
    REQUIRE(roots.archipelagoArt == "developer/art");
}

TEST_CASE("with neither, the Archipelago art is looked for beside the executable",
          "[game][asset-roots][archipelago]") {
    const auto root = test::scratchDirectory("asset-roots-art-missing");
    REQUIRE(resolveAssetRoots(root, {}, {}, {}).archipelagoArt == root / "archipelago" / "Items");
    // The three-argument form still works and resolves the other roots as before.
    const auto roots = resolveAssetRoots(root, "developer/assets", "developer/data");
    REQUIRE(roots.assets == "developer/assets");
    REQUIRE(roots.data == "developer/data");
    REQUIRE(roots.archipelagoArt == root / "archipelago" / "Items");
}

} // namespace
```

Register it: replace the line `    game/app/AssetRootsTests.cpp` in `tests/CMakeLists.txt` with

```cmake
    game/app/AssetRootsTests.cpp
    game/app/AssetRootsArchipelagoTests.cpp
```

- [ ] **Step 2: Build and see it fail**

```powershell
$o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
$o | Select-String -Pattern "error|FAILED" | Select-Object -First 30
"exit=$LASTEXITCODE"
```

Expected: an error that `AssetRoots` has no `archipelagoArt` and `resolveAssetRoots` takes three arguments; nonzero `exit=`.

- [ ] **Step 3: Extend the roots**

Replace `src/game/app/AssetRoots.h` with:

```cpp
#pragma once

#include <filesystem>

namespace gdl::game {

/** Retail, shipped-data and shipped Archipelago art roots, resolved independently of the working
 * directory. */
struct AssetRoots {
    std::filesystem::path assets;
    std::filesystem::path data;
    std::filesystem::path archipelagoArt; ///< the generic Archipelago item art (archipelago/Items)
};

/** Prefer executable-adjacent trees, with configured paths for developer builds. */
AssetRoots resolveAssetRoots(const std::filesystem::path& executableDirectory,
                             const std::filesystem::path& developerAssets,
                             const std::filesystem::path& developerData,
                             const std::filesystem::path& developerArchipelagoArt = {});

} // namespace gdl::game
```

In `src/game/app/AssetRoots.cpp` replace the whole `resolveAssetRoots` definition with:

```cpp
AssetRoots resolveAssetRoots(const std::filesystem::path& executableDirectory,
                             const std::filesystem::path& developerAssets,
                             const std::filesystem::path& developerData,
                             const std::filesystem::path& developerArchipelagoArt) {
    return {adjacentOrFallback(executableDirectory, "Gauntlet", developerAssets),
            adjacentOrFallback(executableDirectory, "data", developerData),
            adjacentOrFallback(executableDirectory, "archipelago/Items", developerArchipelagoArt)};
}
```

- [ ] **Step 4: Wire the start-up**

Open `src/game/main.cpp` lines 36 to 48 and 80 to 90 first. Then:

1. Directly after the `#ifndef GDL_DEFAULT_DATA_DIR ... #endif` block add:

```cpp
#ifndef GDL_DEFAULT_ARCHIPELAGO_ART_DIR
#define GDL_DEFAULT_ARCHIPELAGO_ART_DIR ""
#endif
```

2. Add `#include "game/level/ArchipelagoGenericItem.h"` among the other `game/...` includes, in alphabetical position.

3. Replace

```cpp
    const auto roots = gdl::game::resolveAssetRoots(gdl::paths::executableDirectory(),
                                                    GDL_DEFAULT_ASSET_DIR, GDL_DEFAULT_DATA_DIR);
```

with

```cpp
    const auto roots = gdl::game::resolveAssetRoots(gdl::paths::executableDirectory(),
                                                    GDL_DEFAULT_ASSET_DIR, GDL_DEFAULT_DATA_DIR,
                                                    GDL_DEFAULT_ARCHIPELAGO_ART_DIR);
    gdl::game::setGenericItemArtRoot(roots.archipelagoArt);
```

- [ ] **Step 5: Build the tests and the game, run the root tests**

```powershell
$o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests gauntlet 2>&1
$o | Select-String -Pattern "error|FAILED" | Select-Object -First 30
$o | Select-Object -Last 2
"exit=$LASTEXITCODE"
```

Expected: `exit=0`. Then (one tag per command):

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[asset-roots]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed" | Select-Object -Last 4
```

Expected: `All tests passed`, `exit=0` (the three existing root tests plus the three new ones).

- [ ] **Step 6: Write the failing packaging tests**

In `tests/scripts/test_package.py` insert these two methods immediately before the existing line `    def test_planning_does_not_create_output(self):`:

```python
    def archipelago_art(self):
        art = self.root / "archipelago-art"
        for name, content in {
            "objects.json": b"{}",
            "textures.json": b"{}",
            "animations.json": b"{}",
            "models/ARCHIPELAGO.obj": b"v 0 0 0",
            "textures/Archipelago_Icon.png": b"png",
        }.items():
            path = art / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(content)
        return art

    def test_archipelago_art_is_staged_beside_the_game(self):
        plan = package.make_plan(self.executable, self.assets, self.data, self.output,
                                 archipelago_art=self.archipelago_art())
        destinations = {destination.as_posix() for _, destination in plan.files}
        self.assertIn("archipelago/Items/objects.json", destinations)
        self.assertIn("archipelago/Items/models/ARCHIPELAGO.obj", destinations)
        self.assertIn("archipelago/Items/textures/Archipelago_Icon.png", destinations)
        self.assertFalse(self.output.exists())

    def test_incomplete_archipelago_art_is_rejected_before_writing(self):
        art = self.archipelago_art()
        (art / "animations.json").unlink()
        with self.assertRaisesRegex(ValueError, "missing"):
            package.make_plan(self.executable, self.assets, self.data, self.output,
                              archipelago_art=art)
        self.assertFalse(self.output.exists())

```

Run them and see them fail:

```powershell
python -m unittest discover -s tests/scripts -p "test_package.py" 2>&1 | Select-Object -Last 12
"exit=$LASTEXITCODE"
```

Expected: the two new tests error with `unexpected keyword argument 'archipelago_art'`, nonzero exit.

- [ ] **Step 7: Stage the art in the package**

In `scripts/release/package.py`:

1. Replace the signature

```python
def make_plan(executable: pathlib.Path, assets: Optional[pathlib.Path], data: pathlib.Path,
              output: pathlib.Path, runtime_dirs: tuple[pathlib.Path, ...] = (), *,
              static_crt: bool = False) -> PackagePlan:
```

with

```python
def make_plan(executable: pathlib.Path, assets: Optional[pathlib.Path], data: pathlib.Path,
              output: pathlib.Path, runtime_dirs: tuple[pathlib.Path, ...] = (), *,
              static_crt: bool = False,
              archipelago_art: Optional[pathlib.Path] = None) -> PackagePlan:
```

2. Directly after the lines `    require_file(data / "config.json")` and `    require_file(data / "text/en.json")` add:

```python
    if archipelago_art:
        archipelago_art = archipelago_art.resolve()
        for manifest in ("objects.json", "textures.json", "animations.json"):
            require_file(archipelago_art / manifest)
```

3. Replace

```python
    inputs = [executable.parent, data, *runtime_dirs]
    if assets:
        inputs.append(assets.parent)
```

with

```python
    inputs = [executable.parent, data, *runtime_dirs]
    if assets:
        inputs.append(assets.parent)
    if archipelago_art:
        inputs.append(archipelago_art)
```

4. Replace

```python
    add_tree(data, pathlib.Path("data"))
```

with

```python
    add_tree(data, pathlib.Path("data"))
    if archipelago_art:
        add_tree(archipelago_art, pathlib.Path("archipelago/Items"))
```

5. In `main`, after the `parser.add_argument("--data", ...)` line add

```python
    parser.add_argument("--archipelago-art", type=pathlib.Path,
                        help="generic Archipelago item art (default: the configured GDL_ARCHIPELAGO_ART_DIR)")
```

after the line `data = args.data or build.cache_path(binary, "GDL_DATA_DIR", devenv.ROOT / "data")` add

```python
        archipelago_art = args.archipelago_art or build.cache_path(
            binary, "GDL_ARCHIPELAGO_ART_DIR", devenv.ROOT / "assets/archipelago/Items")
```

and change the call

```python
        plan = make_plan(executable, assets, data, args.output, tuple(runtime_dirs), static_crt=static_crt)
```

to

```python
        plan = make_plan(executable, assets, data, args.output, tuple(runtime_dirs), static_crt=static_crt,
                         archipelago_art=archipelago_art)
```

Also update the module docstring's sentence `alongside the executable, compiled shaders, shipped data and runtime libraries.` to `alongside the executable, compiled shaders, shipped data, the Archipelago item art and runtime libraries.`

- [ ] **Step 8: Run all packaging tests**

```powershell
python -m unittest discover -s tests/scripts -p "test_package.py" 2>&1 | Select-Object -Last 8
"exit=$LASTEXITCODE"
```

Expected: `OK`, `exit=0`, with the two new tests included. If an existing `main`-driven test now fails because it picks up the repository's real art directory, do NOT edit it: report which test and why to the developer (it would need their "I UNDERSTAND — this is a breaking change.").

- [ ] **Step 9: Format and commit (when commits are wanted)**

```powershell
$cf = "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\Llvm\x64\bin\clang-format.exe"
& $cf -i tests/game/app/AssetRootsArchipelagoTests.cpp
# then run the format script from "Ground rules" for AssetRoots.h, AssetRoots.cpp and main.cpp
git add src/game/app/AssetRoots.h src/game/app/AssetRoots.cpp src/game/main.cpp scripts/release/package.py tests/game/app/AssetRootsArchipelagoTests.cpp tests/scripts/test_package.py tests/CMakeLists.txt
git commit -m "feat: find and package the Archipelago item art"
```

---

### Task 8: Show the model in the level (floor spots, chests and barrels)

`LevelWorld` appends the generic record, loads its art when the level needs it, and runs the generic pass for runestones, legends and gargoyle keys. `LevelFixtures` does the same for chests and barrels. In the old passes, shard/realm/level unlock items are skipped so they are no longer shown as Apples.

**Files:**
- Modify: `src/game/level/LevelWorld.h`, `src/game/level/LevelWorld.cpp`
- Modify: `src/game/level/LevelFixtures.cpp`
- Create: `tests/game/level/ArchipelagoGenericLevelTests.cpp`, `tests/game/scenes/ArchipelagoGenericFixturesTests.cpp`
- Modify: `tests/CMakeLists.txt` (add after `game/level/ArchipelagoLevelWorldTests.cpp` and after `game/scenes/ArchipelagoLevelFixturesTests.cpp`)

- [ ] **Step 1: Write the failing level tests (real game data; skipped without it)**

Create `tests/game/level/ArchipelagoGenericLevelTests.cpp`:

```cpp
#include <algorithm>
#include <filesystem>
#include <string>
#include <string_view>

#include <catch2/catch_test_macros.hpp>

#include "engine/archipelago/ArchipelagoClient.h"
#include "engine/archipelago/ProgressionItems.h"

#include "../../TestSupport.h"
#include "FakeRenderDevice.h"
#include "game/level/ArchipelagoGenericItem.h"
#include "game/level/LevelCatalog.h"
#include "game/level/LevelWorld.h"

namespace {

using namespace gdl;
using namespace gdl::game;
using gdl::archipelago::ArchipelagoClient;

constexpr int kOther = ArchipelagoClient::kTestOwnSlot + 1;
constexpr usize kRunestone = 466;    // "Town - Fields - Runestone", location 62, vanilla RUNEC2
constexpr usize kGargoyleKey = 465;  // location 64
constexpr usize kCemetaryLegend = 441; // location 1077, in LEVELG3

std::filesystem::path realRoot() {
    return test::assetOrSkip("LEVELS/LEVELG1/WORLDS.PS2").parent_path().parent_path().parent_path();
}

std::string firstOf(std::string_view category) {
    for (const auto& item : archipelago::progressionItems()) {
        if (item.category == category) {
            return item.name;
        }
    }
    FAIL("no progression item in category " << category);
    return {};
}

/** The real G1 or G3 loaded in Archipelago mode with one location assigned @p item. */
struct GenericLevel {
    ArchipelagoClient client;
    test::FakeRenderDevice device;
    LevelWorld world;

    GenericLevel(const std::filesystem::path& root, std::string_view level, int64_t location,
                 std::string_view item, int player, std::string_view toggleKey = {}) {
        ArchipelagoClient::resetSessionForTest();
        client.markActive();
        client.setArchipelagoModeSelected(true);
        client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
        if (!toggleKey.empty()) {
            ArchipelagoClient::ingestSlotOptionForTest(toggleKey, "true");
        }
        ArchipelagoClient::ingestValidLocationsForTest("[" + std::to_string(location) + "]");
        client.cacheAssignmentForTest(location, std::string(item), player);
        LevelCatalog catalog;
        REQUIRE(catalog.load(root));
        REQUIRE(world.load(device, root, *catalog.byName(level)));
    }
    ~GenericLevel() { ArchipelagoClient::resetSessionForTest(); }
    GenericLevel(const GenericLevel&) = delete;
    GenericLevel& operator=(const GenericLevel&) = delete;

    std::string record(usize instance) const {
        const auto& layout = world.layout();
        return layout.itemInfos()[static_cast<usize>(layout.itemInstances()[instance].info)].name;
    }
    const PlacedItems::Item* pickup(usize instance) const {
        const PlacedItems& placed = world.placedItems();
        for (usize i = 0; i < placed.size(); ++i) {
            if (placed.item(i).instance == static_cast<s32>(instance)) {
                return &placed.item(i);
            }
        }
        return nullptr;
    }
    bool loadedGenericArt() const {
        const auto art = world.archipelagoArt();
        return std::ranges::any_of(art, [](const auto& a) { return a.name == kGenericItemArchive; });
    }
};

TEST_CASE("another player's item at a runestone spot shows the generic model",
          "[archipelago][generic-item][levelworld][assets]") {
    const auto root = realRoot();
    const ScopedGenericItemArtRootForTest art(GDL_TEST_ARCHIPELAGO_ART_DIR);
    GenericLevel g1(root, "G1", 62, "Key", kOther);
    CHECK(g1.record(kRunestone) == "ARCHIPELAGO");
    CHECK(g1.world.archipelagoArtReachable("ARCHIPELAGO"));
    CHECK(g1.loadedGenericArt());
    const PlacedItems::Item* pickup = g1.pickup(kRunestone);
    REQUIRE(pickup != nullptr);
    CHECK(pickup->name == "ARCHIPELAGO");
    CHECK(pickup->subtype == kGenericItemSubtype);
}

TEST_CASE("an own shard, realm unlock or level unlock shows the generic model, not an Apple",
          "[archipelago][generic-item][levelworld][assets]") {
    const auto root = realRoot();
    const ScopedGenericItemArtRootForTest art(GDL_TEST_ARCHIPELAGO_ART_DIR);
    const std::string category = GENERATE("Mirror Shard", "Realm Unlock", "Level Unlock");
    const std::string item = firstOf(category);
    CAPTURE(category, item);
    GenericLevel g1(root, "G1", 62, item, ArchipelagoClient::kTestOwnSlot);
    CHECK(g1.record(kRunestone) == "ARCHIPELAGO");
    CHECK(g1.pickup(kRunestone) != nullptr);
}

TEST_CASE("an own item with an in-game equivalent is unchanged and loads no generic art",
          "[archipelago][generic-item][levelworld][assets]") {
    const auto root = realRoot();
    const ScopedGenericItemArtRootForTest art(GDL_TEST_ARCHIPELAGO_ART_DIR);
    GenericLevel g1(root, "G1", 62, "Apple", ArchipelagoClient::kTestOwnSlot);
    CHECK(g1.record(kRunestone) == "APPLE");
    CHECK_FALSE(g1.loadedGenericArt());
}

TEST_CASE("an own item the game does not know keeps the vanilla runestone",
          "[archipelago][generic-item][levelworld][assets]") {
    const auto root = realRoot();
    const ScopedGenericItemArtRootForTest art(GDL_TEST_ARCHIPELAGO_ART_DIR);
    GenericLevel g1(root, "G1", 62, "Not An Item", ArchipelagoClient::kTestOwnSlot);
    CHECK(g1.record(kRunestone) == "RUNEC2");
}

TEST_CASE("missing generic art leaves the location vanilla",
          "[archipelago][generic-item][levelworld][assets]") {
    const auto root = realRoot();
    const ScopedGenericItemArtRootForTest art(test::scratchDirectory("generic-art-missing"));
    GenericLevel g1(root, "G1", 62, "Key", kOther);
    CHECK_FALSE(g1.world.archipelagoArtReachable("ARCHIPELAGO"));
    CHECK(g1.record(kRunestone) == "RUNEC2");
    CHECK_FALSE(g1.loadedGenericArt());
}

TEST_CASE("an unset art root leaves the location vanilla",
          "[archipelago][generic-item][levelworld][assets]") {
    const auto root = realRoot();
    const ScopedGenericItemArtRootForTest art(std::filesystem::path{});
    GenericLevel g1(root, "G1", 62, "Key", kOther);
    CHECK(g1.record(kRunestone) == "RUNEC2");
}

TEST_CASE("another player's item at a gargoyle key spot shows the generic model",
          "[archipelago][generic-item][levelworld][assets]") {
    const auto root = realRoot();
    const ScopedGenericItemArtRootForTest art(GDL_TEST_ARCHIPELAGO_ART_DIR);
    GenericLevel g1(root, "G1", 64, "Key", kOther,
                    ArchipelagoClient::kGargoyleKeyRandomizationKey);
    CHECK(g1.record(kGargoyleKey) == "ARCHIPELAGO");
}

TEST_CASE("another player's item at a legend item spot shows the generic model",
          "[archipelago][generic-item][levelworld][assets]") {
    const auto root = realRoot();
    const ScopedGenericItemArtRootForTest art(GDL_TEST_ARCHIPELAGO_ART_DIR);
    GenericLevel g3(root, "G3", 1077, "Key", kOther, ArchipelagoClient::kLegendRandomizationKey);
    CHECK(g3.record(kCemetaryLegend) == "ARCHIPELAGO");
}

} // namespace
```

Add `#include <catch2/generators/catch_generators.hpp>` after the `catch_test_macros.hpp` include (needed for `GENERATE`).

Register it: replace the line `    game/level/ArchipelagoLevelWorldTests.cpp` in `tests/CMakeLists.txt` with

```cmake
    game/level/ArchipelagoLevelWorldTests.cpp
    game/level/ArchipelagoGenericLevelTests.cpp
```

- [ ] **Step 2: Write the failing chest tests (synthetic level; no game data needed)**

Create `tests/game/scenes/ArchipelagoGenericFixturesTests.cpp`:

```cpp
#include <filesystem>
#include <string>
#include <string_view>

#include <catch2/catch_test_macros.hpp>

#include "engine/archipelago/ArchipelagoClient.h"
#include "engine/archipelago/ProgressionItems.h"

#include "../../engine/world/SampleLevel.h"
#include "FakeRenderDevice.h"
#include "game/level/ArchipelagoGenericItem.h"
#include "game/level/LevelFixtures.h"
#include "game/level/LevelWorld.h"

namespace {
using namespace gdl;
using namespace gdl::game;
using gdl::archipelago::ArchipelagoClient;

constexpr s32 kChestInstance = 30; // "Town - Fields - Chest 1" (location 1)
constexpr s32 kChestSubtype = 46;

/** A level of thirty keys and then a chest, so the chest has instance id 30. */
std::filesystem::path chestLevel(std::string_view name) {
    const auto directory = test::sampleLevel(name);
    std::string instances;
    for (s32 i = 0; i < kChestInstance; ++i) {
        instances += R"({"info":1,"position":[500,0,0],"params":[0,0,0,0,0,0,0,0,0,0,0,0]},)";
    }
    instances += R"({"info":0,"position":[0,0,0],"params":[1,0,0,0,0,0,0,0,0,0,0,0]})";
    writeTextFile(directory / "world.json",
                  R"({"objects":[{"name":"WALL","position":[0,0,0]}],
          "itemInfos":[
            {"type":2,"subtype":46,"name":"CHEST","radius":1,"height":2,"activeType":22},
            {"type":1,"subtype":2,"name":"KEY","radius":1,"value":1}],
          "itemInstances":[)" +
                      instances + "]}");
    return directory;
}

std::string firstOf(std::string_view category) {
    for (const auto& item : archipelago::progressionItems()) {
        if (item.category == category) {
            return item.name;
        }
    }
    FAIL("no progression item in category " << category);
    return {};
}

/** A bound LevelFixtures over the chest level; location 1 holds @p item owned by @p player. */
struct Fixture {
    ArchipelagoClient client;
    test::FakeRenderDevice device;
    LevelWorld world;
    ItemArchive weapons;
    EffectTrees effects;
    LevelSoundscape audio;
    LevelFixtures fixtures;

    Fixture(std::string_view name, std::string_view levelDirectory, std::string_view item,
            int player) {
        client.markActive();
        client.setArchipelagoModeSelected(true);
        client.setOwnSlotForTest(1);
        client.ingestSlotOptionForTest("chest_randomization", "1");
        ArchipelagoClient::ingestValidLocationsForTest("[1]");
        client.cacheAssignmentForTest(1, std::string(item), player);
        const LevelRef ref{"TEST", 0, "G1", "", std::string{levelDirectory}, "", "", 0};
        const auto directory = chestLevel(std::string{name} + "/" + std::string{levelDirectory});
        REQUIRE(world.load(device, directory.parent_path().parent_path(), ref));
        fixtures.bind({device, world, weapons, effects, audio, 1});
        REQUIRE(fixtures.chests().size() == 1);
    }
    const Chests::Chest& chest() const { return fixtures.chests().chest(0); }
};

TEST_CASE("another player's item turns the chest into the generic model",
          "[archipelago][fixtures][generic-item]") {
    const ScopedGenericItemArtRootForTest art(GDL_TEST_ARCHIPELAGO_ART_DIR);
    Fixture f("ap-generic-foreign", "LEVELS/LEVELG1", "Key", 2);
    REQUIRE(f.world.archipelagoRecord("ARCHIPELAGO") >= 0);
    CHECK(f.chest().instance == kChestInstance);
    CHECK(f.chest().contents == f.world.archipelagoRecord("ARCHIPELAGO"));
    CHECK(f.chest().info == f.world.archipelagoRecord("CHEST"));
    CHECK(f.chest().subtype == kChestSubtype);
}

TEST_CASE("an own shard, realm unlock or level unlock turns the chest into the generic model",
          "[archipelago][fixtures][generic-item]") {
    const ScopedGenericItemArtRootForTest art(GDL_TEST_ARCHIPELAGO_ART_DIR);
    for (const char* category : {"Mirror Shard", "Realm Unlock", "Level Unlock"}) {
        CAPTURE(category);
        Fixture f("ap-generic-own", "LEVELS/LEVELG1", firstOf(category), 1);
        CHECK(f.chest().contents == f.world.archipelagoRecord("ARCHIPELAGO"));
        CHECK(f.chest().contents != f.world.archipelagoRecord("APPLE"));
    }
}

TEST_CASE("an own item with an in-game equivalent still converts as before",
          "[archipelago][fixtures][generic-item]") {
    const ScopedGenericItemArtRootForTest art(GDL_TEST_ARCHIPELAGO_ART_DIR);
    Fixture f("ap-generic-apple", "LEVELS/LEVELG1", "Apple", 1);
    CHECK(f.chest().contents == f.world.archipelagoRecord("APPLE"));
}

TEST_CASE("missing generic art leaves the chest vanilla", "[archipelago][fixtures][generic-item]") {
    const ScopedGenericItemArtRootForTest art(test::scratchDirectory("ap-generic-no-art"));
    Fixture f("ap-generic-missing", "LEVELS/LEVELG1", "Key", 2);
    CHECK_FALSE(f.world.archipelagoArtReachable("ARCHIPELAGO"));
    CHECK(f.chest().info == 0);
    CHECK(f.chest().contents == 1);
}

TEST_CASE("another level's chest is left alone", "[archipelago][fixtures][generic-item]") {
    const ScopedGenericItemArtRootForTest art(GDL_TEST_ARCHIPELAGO_ART_DIR);
    Fixture f("ap-generic-other", "LEVELS/LEVELG2", "Key", 2);
    CHECK(f.chest().info == 0);
    CHECK(f.chest().contents == 1);
}

} // namespace
```

Register it: replace the line `    game/scenes/ArchipelagoLevelFixturesTests.cpp` in `tests/CMakeLists.txt` with

```cmake
    game/scenes/ArchipelagoLevelFixturesTests.cpp
    game/scenes/ArchipelagoGenericFixturesTests.cpp
```

- [ ] **Step 3: Build and see the tests fail**

```powershell
$o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
$o | Select-String -Pattern "error|FAILED" | Select-Object -First 30
"exit=$LASTEXITCODE"
```

Expected: the build succeeds (only existing and Task 6 API is used). Then:

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[generic-item][fixtures]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed" | Select-Object -Last 8
```

Expected: failures (the chest still holds the key, and an own unlock is still an Apple), nonzero `exit=`. Run `"[generic-item][levelworld]"` the same way: the cases fail (or skip without game data; note which).

- [ ] **Step 4: Declare the level members**

In `src/game/level/LevelWorld.h` replace

```cpp
    s32 m_archipelagoBase = -1; ///< index of the first appended Archipelago record, or -1
    void appendArchipelagoItems();
```

with

```cpp
    s32 m_archipelagoBase = -1; ///< index of the first appended Archipelago record, or -1
    s32 m_genericBase = -1;     ///< index of the appended ARCHIPELAGO record, or -1
    void appendArchipelagoItems();
    /** Points the level's listed, assigned runestones, gargoyle keys and legend items whose item
     * has no in-game equivalent at the generic Archipelago model. Runs after the art loads and
     * before pickups bind. */
    void applyArchipelagoGeneric();
    /** Loads the generic model's archive from genericItemArtRoot() into @p archives and marks
     * the ARCHIPELAGO record reachable when its tree is there; otherwise logs and leaves the
     * locations vanilla. */
    void loadGenericArt(std::vector<ItemArchive*>& archives);
```

- [ ] **Step 5: Implement the level changes**

In `src/game/level/LevelWorld.cpp`:

1. Add `#include "game/level/ArchipelagoGenericItem.h"` directly after the existing `#include "game/level/ArchipelagoItemArt.h"`, and `#include "engine/archipelago/ProgressionItems.h"` next to the existing `engine/archipelago/ArchipelagoClient.h` include. If `engine/platform/Paths.h` is not already included, add it too (`paths::utf8` is used below).

2. Replace `appendArchipelagoItems`:

```cpp
void LevelWorld::appendArchipelagoItems() {
    m_archipelagoBase = -1;
    m_genericBase = -1;
    const auto* client = archipelago::ArchipelagoClient::current();
    if (client != nullptr && client->archipelagoModeSelected()) {
        m_archipelagoBase = m_layout.appendItemInfos(archipelagoItemInfos());
        m_genericBase = m_layout.appendItemInfos(std::span<const ItemInfo>{&genericItemInfo(), 1});
    }
}
```

(add `#include <span>` if it is not already included).

3. In `LevelWorld::clear()` replace

```cpp
void LevelWorld::clear() {
    m_archipelagoBase = -1;
```

with

```cpp
void LevelWorld::clear() {
    m_archipelagoBase = -1;
    m_genericBase = -1;
```

4. Skip the stand-in Apples in the three old passes. Replace each of these three lines (each occurs once):

```cpp
            return replaceRunestone(instance, item.name, recordName);
```

```cpp
            return replaceLegend(instance, item.name, recordName);
```

```cpp
            return replaceGargoyleKey(instance, item.name, recordName);
```

with, respectively:

```cpp
            // Shard, realm and level unlock items have no pickup of their own: the generic pass
            // (applyArchipelagoGeneric) shows them as the Archipelago model, not an Apple.
            return !archipelago::isFlagItem(item.archipelagoId) &&
                   replaceRunestone(instance, item.name, recordName);
```

```cpp
            // Shard, realm and level unlock items have no pickup of their own: the generic pass
            // (applyArchipelagoGeneric) shows them as the Archipelago model, not an Apple.
            return !archipelago::isFlagItem(item.archipelagoId) &&
                   replaceLegend(instance, item.name, recordName);
```

```cpp
            // Shard, realm and level unlock items have no pickup of their own: the generic pass
            // (applyArchipelagoGeneric) shows them as the Archipelago model, not an Apple.
            return !archipelago::isFlagItem(item.archipelagoId) &&
                   replaceGargoyleKey(instance, item.name, recordName);
```

5. Run the generic pass after the old ones. Replace

```cpp
    applyArchipelagoRunestones();
    applyArchipelagoGargoyleKeys();
    applyArchipelagoLegends();
```

with

```cpp
    applyArchipelagoRunestones();
    applyArchipelagoGargoyleKeys();
    applyArchipelagoLegends();
    applyArchipelagoGeneric();
```

6. Add these two functions directly before `s32 LevelWorld::archipelagoRecord(`:

```cpp
void LevelWorld::applyArchipelagoGeneric() {
    auto* const client = archipelago::ArchipelagoClient::current();
    if (m_genericBase < 0 || client == nullptr) {
        return;
    }
    const auto level = m_ref.directoryName();
    client->applyGenericOverrides(
        level, archipelago::kLocationTypeRunestone,
        [&](int64_t instance, const archipelago::ItemMapping& item) {
            return replaceRunestone(instance, item.name, item.recordName);
        });
    client->applyGenericOverrides(
        level, archipelago::kLocationTypeGargoyleKey,
        [&](int64_t instance, const archipelago::ItemMapping& item) {
            return replaceGargoyleKey(instance, item.name, item.recordName);
        });
    client->applyGenericOverrides(
        level, archipelago::kLocationTypeLegend,
        [&](int64_t instance, const archipelago::ItemMapping& item) {
            return replaceLegend(instance, item.name, item.recordName);
        });
}

void LevelWorld::loadGenericArt(std::vector<ItemArchive*>& archives) {
    const std::filesystem::path& root = genericItemArtRoot();
    auto art = std::make_unique<ItemArchive>();
    if (root.empty() || !art->load(root)) {
        log::warn("Level: the generic Archipelago art under '{}' is unavailable; those locations "
                  "stay vanilla",
                  paths::utf8(root));
        return;
    }
    archives.push_back(art.get());
    m_archipelagoArt.push_back({std::string{kGenericItemArchive}, std::move(art)});
    if (AssetScope(archives).findTree(kGenericItemRecord).has_value()) {
        m_reachableArt.insert(std::string{kGenericItemRecord});
    } else {
        log::warn("Level: the generic Archipelago art has no {} tree", kGenericItemRecord);
    }
}
```

7. Teach the record and reachability lookups about the generic record. Replace

```cpp
s32 LevelWorld::archipelagoRecord(std::string_view recordName) const {
    const s32 index = m_archipelagoBase < 0 ? -1 : findArchipelagoItem(recordName);
```

with

```cpp
s32 LevelWorld::archipelagoRecord(std::string_view recordName) const {
    if (recordName == kGenericItemRecord) {
        return m_genericBase; // -1 outside Archipelago mode
    }
    const s32 index = m_archipelagoBase < 0 ? -1 : findArchipelagoItem(recordName);
```

and replace

```cpp
bool LevelWorld::archipelagoArtReachable(std::string_view recordName) const {
    return archipelagoArtArchive(recordName).empty() || m_reachableArt.contains(recordName);
```

with

```cpp
bool LevelWorld::archipelagoArtReachable(std::string_view recordName) const {
    if (recordName == kGenericItemRecord) {
        return m_reachableArt.contains(recordName); // only once its archive has loaded
    }
    return archipelagoArtArchive(recordName).empty() || m_reachableArt.contains(recordName);
```

8. Load the model when the level needs it. In `loadArchipelagoArt`, replace the tail

```cpp
        } else {
            log::warn("Level: Archipelago art {} is unavailable; {} will not show", archive,
                      record);
        }
    }
}
```

with

```cpp
        } else {
            log::warn("Level: Archipelago art {} is unavailable; {} will not show", archive,
                      record);
        }
    }
    if (m_genericBase >= 0 && client->hasGenericItems(m_ref.directoryName())) {
        loadGenericArt(archives);
    }
}
```

- [ ] **Step 6: Convert chests and barrels**

In `src/game/level/LevelFixtures.cpp` add `#include "engine/archipelago/ProgressionItems.h"` next to the existing `engine/archipelago/ArchipelagoClient.h` include. Then replace

```cpp
    client->applyChestOverrides(world.ref().directoryName(), convert);
```

with

```cpp
    // Shard, realm and level unlock items have no pickup of their own: the generic pass shows
    // them (and another player's items) as the Archipelago model, not an Apple.
    client->applyChestOverrides(world.ref().directoryName(),
                                [&](int64_t instance, const archipelago::ItemMapping& item) {
                                    return !archipelago::isFlagItem(item.archipelagoId) &&
                                           convert(instance, item);
                                });
    client->applyGenericOverrides(world.ref().directoryName(), archipelago::kLocationTypeChest,
                                  convert);
```

and replace

```cpp
    client->applyBarrelOverrides(world.ref().directoryName(), convert);
```

with

```cpp
    client->applyBarrelOverrides(world.ref().directoryName(),
                                 [&](int64_t instance, const archipelago::ItemMapping& item) {
                                     return !archipelago::isFlagItem(item.archipelagoId) &&
                                            convert(instance, item);
                                 });
    client->applyGenericOverrides(world.ref().directoryName(), archipelago::kLocationTypeBarrel,
                                  convert);
```

- [ ] **Step 7: Build and run**

```powershell
$o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
$o | Select-String -Pattern "error|FAILED" | Select-Object -First 30
$o | Select-Object -Last 2
"exit=$LASTEXITCODE"
```

Expected: `exit=0` (`LevelWorld.h` changed: many files rebuild). Then, one tag per command:

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[generic-item][fixtures]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed" | Select-Object -Last 8
```

Expected: `All tests passed`, `exit=0`. Then:

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[generic-item][levelworld]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed|skipped" | Select-Object -Last 8
```

Expected: `All tests passed`, `exit=0`, and a `Level: placed ... objects` line in the output (verification-reference §8). If Catch2 reports `skipped`, the game data was not found and the level cases did not run: stop and tell the developer.

If a real-level case fails because `pickup->subtype != 17` or the pickup is missing, the placed-item builder dropped an unknown subtype: read `PlacedItems::bind` (around line 250-290 of `src/game/level/PlacedItems.cpp`) for a subtype filter and extend it for `NoEffect`; add a test for what you found.

- [ ] **Step 8: Re-run the existing level and Archipelago suites (the contract)**

One tag per command:

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[archipelago]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed" | Select-Object -Last 4
```

Repeat with `"[levelworld]"`, `"[fixtures]"` and `"[pickups]"`. Expected: `All tests passed`, `exit=0` for each. A failure here means an old pass changed: do not edit the test; fix the code.

- [ ] **Step 9: Format and commit (when commits are wanted)**

```powershell
$cf = "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\Llvm\x64\bin\clang-format.exe"
& $cf -i tests/game/level/ArchipelagoGenericLevelTests.cpp tests/game/scenes/ArchipelagoGenericFixturesTests.cpp
# then run the format script from "Ground rules" for LevelWorld.h, LevelWorld.cpp and LevelFixtures.cpp
git add src/game/level/LevelWorld.h src/game/level/LevelWorld.cpp src/game/level/LevelFixtures.cpp tests/game/level/ArchipelagoGenericLevelTests.cpp tests/game/scenes/ArchipelagoGenericFixturesTests.cpp tests/CMakeLists.txt
git commit -m "feat: show the generic Archipelago model at locations holding items with no in-game equivalent"
```

---

### Task 9: Collecting the model, end to end

Real-level pickup tests: the model is collected, the check is sent once, and the character's save is unchanged. These use the real G1/G3 data and are skipped without it.

**Files:**
- Create: `tests/game/scenes/PartyPickupsGenericItemTests.cpp`
- Modify: `tests/CMakeLists.txt` (add after `game/scenes/PartyPickupsArchipelagoTests.cpp`)

- [ ] **Step 1: Write the tests**

Create `tests/game/scenes/PartyPickupsGenericItemTests.cpp`:

```cpp
#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "engine/archipelago/ArchipelagoClient.h"
#include "engine/archipelago/ProgressionItems.h"
#include "engine/core/Types.h"

#include "FakeRenderDevice.h"
#include "TestSupport.h"
#include "game/characters/Progression.h"
#include "game/level/ArchipelagoGenericItem.h"
#include "game/level/LevelCatalog.h"
#include "game/level/LevelFixtures.h"
#include "game/level/LevelWorld.h"
#include "game/party/PartyPickups.h"
#include "game/scenes/PlayScene.h"

namespace {
using namespace gdl;
using namespace gdl::game;
using gdl::archipelago::ArchipelagoClient;

constexpr int kOther = ArchipelagoClient::kTestOwnSlot + 1;
constexpr s32 kFieldsRunestone = 466;
constexpr s32 kFieldsGargoyleKey = 465;
constexpr s32 kCemetaryLegend = 441;
// "Town - Fields - Barrel 1" is production location 29 at ItemInstance index 14 of LEVELG1.
constexpr s32 kBarrelInstance = 14;
constexpr s32 kBarrelLocation = 29;

/** Everything a no-effect pickup must leave alone. */
struct Snapshot {
    s32 gold = 0;
    s32 keys = 0;
    s32 health = 0;
    decltype(Relics::runes) runes{};
    decltype(Relics::gargoylePieces) pieces{};
    bool operator==(const Snapshot&) const = default;
};

Snapshot snapshot(CharacterSave& save) {
    auto& progress = save.progress();
    return {save.gold, progress.inventory.keys, save.health(), progress.relics.runes,
            progress.relics.gargoylePieces};
}

std::filesystem::path realRoot() {
    return test::assetOrSkip("LEVELS/LEVELG1/WORLDS.PS2").parent_path().parent_path().parent_path();
}

std::string firstOf(std::string_view category) {
    for (const auto& item : archipelago::progressionItems()) {
        if (item.category == category) {
            return item.name;
        }
    }
    FAIL("no progression item in category " << category);
    return {};
}

/** One party of one standing on a pickup; collects it and records the save before and after. */
bool collect(test::FakeRenderDevice& device, LevelWorld& world, LevelFixtures& fixtures,
             usize item, Snapshot& before, Snapshot& after) {
    world.setPlayerCount(1);
    std::array<PlayerRuntime, 1> players;
    players[0].actor.spawn(0, {}, nullptr, world.placedItems().item(item).position, 0);
    before = snapshot(players[0].actor.save());
    PartyHud hud;
    LevelSoundscape audio;
    const ClassDataSet classes;
    const PartyPickups::Services services{.world = world,
                                          .fixtures = fixtures,
                                          .hud = hud,
                                          .audio = audio,
                                          .classes = classes,
                                          .sounds = nullptr,
                                          .help = {},
                                          .openMessage = {},
                                          .challengeCoin = {}};
    PartyPickups pickups;
    pickups.collect(device, players, services);
    after = snapshot(players[0].actor.save());
    return world.placedItems().item(item).taken;
}

/** The real G1 or G3 loaded in Archipelago mode with one floor location assigned @p item, and
 * every location check the game sends recorded. */
struct FloorLocation {
    ArchipelagoClient client;
    test::FakeRenderDevice device;
    LevelWorld world;
    LevelFixtures fixtures;
    std::vector<int64_t> sent;
    Snapshot before;
    Snapshot after;

    FloorLocation(std::string_view level, int64_t location, std::string_view item, int player,
                  std::string_view toggleKey = {}) {
        const auto root = realRoot();
        ArchipelagoClient::resetSessionForTest();
        client.markActive();
        client.setArchipelagoModeSelected(true);
        client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
        client.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready);
        if (!toggleKey.empty()) {
            ArchipelagoClient::ingestSlotOptionForTest(toggleKey, "true");
        }
        ArchipelagoClient::ingestValidLocationsForTest("[" + std::to_string(location) + "]");
        client.cacheAssignmentForTest(location, std::string(item), player);
        client.setSendObserverForTest([this](int64_t id) { sent.push_back(id); });
        LevelCatalog catalog;
        REQUIRE(catalog.load(root));
        REQUIRE(world.load(device, root, *catalog.byName(level)));
    }
    ~FloorLocation() { ArchipelagoClient::resetSessionForTest(); }
    FloorLocation(const FloorLocation&) = delete;
    FloorLocation& operator=(const FloorLocation&) = delete;

    usize pickupOf(s32 instance) const {
        const PlacedItems& placed = world.placedItems();
        for (usize i = 0; i < placed.size(); ++i) {
            if (placed.item(i).instance == instance) {
                return i;
            }
        }
        FAIL_CHECK("no placed pickup for layout instance " << instance);
        return placed.size();
    }
    bool collectAt(usize item) { return collect(device, world, fixtures, item, before, after); }
};

TEST_CASE("another player's item at a runestone spot is collected for its check alone",
          "[pickups][archipelago][generic-item][location-check][assets]") {
    const ScopedGenericItemArtRootForTest art(GDL_TEST_ARCHIPELAGO_ART_DIR);
    FloorLocation g1("G1", 62, "Key", kOther);
    const usize item = g1.pickupOf(kFieldsRunestone);
    REQUIRE(g1.world.placedItems().item(item).name == "ARCHIPELAGO");
    CHECK(g1.sent.empty()); // lying on the floor reports nothing
    CHECK(g1.collectAt(item));
    CHECK(g1.sent == std::vector<int64_t>{62});
    CHECK(g1.after == g1.before); // nothing granted
}

TEST_CASE("an own unlock at a runestone spot is collected for its check alone",
          "[pickups][archipelago][generic-item][location-check][assets]") {
    const ScopedGenericItemArtRootForTest art(GDL_TEST_ARCHIPELAGO_ART_DIR);
    for (const char* category : {"Mirror Shard", "Realm Unlock", "Level Unlock"}) {
        CAPTURE(category);
        FloorLocation g1("G1", 62, firstOf(category), ArchipelagoClient::kTestOwnSlot);
        const usize item = g1.pickupOf(kFieldsRunestone);
        REQUIRE(g1.world.placedItems().item(item).name == "ARCHIPELAGO");
        CHECK(g1.collectAt(item));
        CHECK(g1.sent == std::vector<int64_t>{62});
        CHECK(g1.after == g1.before); // the unlock arrives from the server, not from the pickup
        CHECK(g1.collectAt(item));    // already taken: nothing more is sent
        CHECK(g1.sent == std::vector<int64_t>{62});
    }
}

TEST_CASE("another player's item at a gargoyle key spot leaves the statue progress alone",
          "[pickups][archipelago][generic-item][location-check][gargoyle][assets]") {
    const ScopedGenericItemArtRootForTest art(GDL_TEST_ARCHIPELAGO_ART_DIR);
    FloorLocation g1("G1", 64, "Key", kOther, ArchipelagoClient::kGargoyleKeyRandomizationKey);
    const usize item = g1.pickupOf(kFieldsGargoyleKey);
    REQUIRE(g1.world.placedItems().item(item).name == "ARCHIPELAGO");
    CHECK(g1.collectAt(item));
    CHECK(g1.sent == std::vector<int64_t>{64});
    CHECK(g1.after == g1.before);
}

TEST_CASE("another player's item at a legend item spot leaves the legend progress alone",
          "[pickups][archipelago][generic-item][location-check][legend][assets]") {
    const ScopedGenericItemArtRootForTest art(GDL_TEST_ARCHIPELAGO_ART_DIR);
    FloorLocation g3("G3", 1077, "Key", kOther, ArchipelagoClient::kLegendRandomizationKey);
    const usize item = g3.pickupOf(kCemetaryLegend);
    REQUIRE(g3.world.placedItems().item(item).name == "ARCHIPELAGO");
    CHECK(g3.collectAt(item));
    CHECK(g3.sent == std::vector<int64_t>{1077});
    CHECK(g3.after == g3.before);
}

/** A bound G1 whose barrel 14 holds another player's item. */
struct BarrelDrop {
    ArchipelagoClient client;
    test::FakeRenderDevice device;
    LevelWorld world;
    ItemArchive weapons;
    EffectTrees effects;
    LevelSoundscape audio;
    LevelFixtures fixtures;
    std::vector<int64_t> sent;

    BarrelDrop() {
        const auto root = realRoot();
        ArchipelagoClient::resetSessionForTest();
        client.markActive();
        client.setArchipelagoModeSelected(true);
        client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
        client.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready);
        ArchipelagoClient::ingestSlotOptionForTest(ArchipelagoClient::kBarrelRandomizationKey,
                                                   "true");
        ArchipelagoClient::ingestValidLocationsForTest("[29]");
        client.cacheAssignmentForTest(kBarrelLocation, "Key", kOther);
        client.setSendObserverForTest([this](int64_t id) { sent.push_back(id); });
        LevelCatalog catalog;
        REQUIRE(catalog.load(root));
        REQUIRE(world.load(device, root, *catalog.byName("G1")));
        fixtures.bind({.device = device,
                       .world = world,
                       .weapons = weapons,
                       .effects = effects,
                       .audio = audio,
                       .difficultyGain = 1});
        world.setPlayerCount(1);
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
};

TEST_CASE("another player's item in a barrel drops the generic model and is collected for its check",
          "[pickups][archipelago][generic-item][location-check][barrel][assets]") {
    const ScopedGenericItemArtRootForTest art(GDL_TEST_ARCHIPELAGO_ART_DIR);
    BarrelDrop f;
    REQUIRE(f.fixtures.barrels().swapped(kBarrelInstance));
    const usize item = f.breakBarrel();
    REQUIRE(f.world.placedItems().item(item).name == "ARCHIPELAGO");
    CHECK(f.sent.empty()); // lying on the floor reports nothing
    Snapshot before;
    Snapshot after;
    CHECK(collect(f.device, f.world, f.fixtures, item, before, after));
    CHECK(f.sent == std::vector<int64_t>{kBarrelLocation});
    CHECK(after == before);
}

} // namespace
```

Register it: replace the line `    game/scenes/PartyPickupsArchipelagoTests.cpp` in `tests/CMakeLists.txt` with

```cmake
    game/scenes/PartyPickupsArchipelagoTests.cpp
    game/scenes/PartyPickupsGenericItemTests.cpp
```

- [ ] **Step 2: Build and run**

```powershell
$o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
$o | Select-String -Pattern "error|FAILED" | Select-Object -First 30
$o | Select-Object -Last 2
"exit=$LASTEXITCODE"
```

Expected: `exit=0`. Then:

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[generic-item][location-check]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed|skipped" | Select-Object -Last 8
```

Expected: `All tests passed`, `exit=0`, and no `skipped`. Likely failure modes and where to look:

- `collectAt` returns false (the pickup is not taken): `PartyPickups::take` or `PlacedItems` rejects subtype 17. Read the `Pickup`/`takeable` flow in `src/game/level/PlacedItems.cpp` (near `pickup.subtype = item.subtype;`) and `PartyPickups::collect`, find the filter, extend it for `ItemKind::NoEffect`, and add a regression test beside the failing one.
- `sent` is empty: `checkLevelLocation` found no location (wrong instance or toggle). Compare with `PartyPickupsArchipelagoTests.cpp`'s `FloorLocation` setup.
- `after != before`: `CAPTURE` the fields; something granted by mistake. That is a bug in the pickup path, not in the test.

- [ ] **Step 3: Re-run the existing pickup suites (the contract)**

One tag per command:

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[pickups]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed" | Select-Object -Last 4
```

Repeat with `"[location-check]"`. Expected: `All tests passed`, `exit=0`.

- [ ] **Step 4: Format and commit (when commits are wanted)**

```powershell
$cf = "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\Llvm\x64\bin\clang-format.exe"
& $cf -i tests/game/scenes/PartyPickupsGenericItemTests.cpp
git add tests/game/scenes/PartyPickupsGenericItemTests.cpp tests/CMakeLists.txt
git commit -m "test: collect the generic Archipelago model end to end"
```

---

### Task 10: Documentation, whole-change verification, QA review

**Files:**
- Modify: `assets/README.md`
- Modify: `Doc/archipelago-custom-item-art-guide.md`
- Modify: `Doc/verification-reference.md`

- [ ] **Step 1: Document the shipped art**

In `assets/README.md` append this paragraph at the end:

```markdown

`assets/archipelago/Items/` is also checked in. It holds the generic Archipelago item art
(`models/ARCHIPELAGO.obj`, `textures/Archipelago_Icon.png` and the `objects.json`, `textures.json`
and `animations.json` manifests) that the game shows for items with no in-game equivalent. The
build points the game at it with `GDL_ARCHIPELAGO_ART_DIR`, and release packages carry it as
`archipelago/Items` beside the executable. Each OBJ picks the textures it uses with `usemtl tex<N>`,
where N is an index into that folder's `textures.json`.
```

At the top of `Doc/archipelago-custom-item-art-guide.md`, directly under the title, insert:

```markdown
> **Superseded in part.** The shipped generic model follows `Doc/11-10-2026_archipelago-generic-item-model/Spec.md`:
> the record lives in `src/game/level/ArchipelagoGenericItem.*` (not in the generated item table), its art
> is loaded from `assets/archipelago/Items` through the OBJ fallback in `ModelSet`, and `ArchipelagoClient::applyGenericOverrides`
> selects the locations. Use this guide only as background for adding further art.
```

In `Doc/verification-reference.md` append a new section at the end:

```markdown

### 16. Tags and files added for the generic Archipelago item model
- Tags: `[obj-reader]` (OBJ decoder), `[obj-models]` (`ModelSet` OBJ fallback), `[no-effect]` (pickup kind and ungranted report), `[generic-item]` (record, client pass, level, chest and pickup tests), `[asset-roots]` (includes the Archipelago art root). Run each in its own command (§11).
- The `[generic-item][levelworld]`, `[generic-item][location-check]` and `[generic-item][fixtures]` combinations load the real G1/G3 or a synthetic level; check the summary says `All tests passed` and not `skipped` (§8).
- The generic art is read from `GDL_TEST_ARCHIPELAGO_ART_DIR` (compile definition, default `assets/archipelago/Items`).
- `python -m unittest discover -s tests/scripts -p "test_package.py"` and `-p "test_gen_archipelago_items.py"` run the Python checks.
- `tools/archipelago/gen_archipelago_items.py` writes `src/game/level/ArchipelagoItemTable.cpp`; regenerating must leave `git status` clean for that file.
```

- [ ] **Step 2: Check the netplay asset digest (Spec section 17)**

```powershell
Select-String -Path src/game/netplay/AssetDigest.cpp -Pattern "archipelago|ITEMS|POWERUPS|unpacked|root" | Select-Object -First 20
```

Read what the digest hashes. If it hashes only the retail asset root's files, no change is needed: the generic art is identical in every build of the same version, and a mismatch would already be a version mismatch. If it enumerates every archive a level loads (including `m_archipelagoArt`), add the generic art directory to it with a test in `tests/game/netplay/AssetDigestTests.cpp`'s style (a new test file; do not edit that one) and tell the developer. Record the finding (which case) in the PR description.

- [ ] **Step 3: Run the whole contract**

Build, then run every tag from the Task 0 baseline, one command each, and compare with the baseline:

```powershell
$o = python scripts/devenv.py -- cmake --build --preset windows-ninja-debug --target tests 2>&1
$o | Select-String -Pattern "error|FAILED" | Select-Object -First 30
$o | Select-Object -Last 2
"exit=$LASTEXITCODE"
```

```powershell
$o = & build\windows-ninja-debug\bin\tests.exe "[archipelago]" 2>&1; "exit=$LASTEXITCODE"; $o | Select-String "FAILED|passed|failed" | Select-Object -Last 4
```

Repeat with `"[model]"`, `"[assets-decoded]"`, `"[assets]"`, `"[unpacked]"`, `"[items]"`, `"[pickups]"`, `"[levelworld]"`, `"[fixtures]"`, `"[asset-roots]"`, `"[obj]"`, `"[obj-reader]"`, `"[obj-models]"`, `"[no-effect]"`, `"[generic-item]"` and `"[location-check]"`. Expected: `All tests passed`, `exit=0` each; the old tags' case counts equal the baseline plus only the new cases.

Then the Python suites:

```powershell
python -m unittest discover -s tests/scripts -p "test_package.py" 2>&1 | Select-Object -Last 4
python -m unittest discover -s tests/scripts -p "test_gen_archipelago_items.py" 2>&1 | Select-Object -Last 4
```

Expected: `OK` for both.

Confirm no existing test file changed:

```powershell
git diff --name-status origin/main...HEAD -- tests | Select-String "^M"
```

The only `M` entries allowed are `tests/CMakeLists.txt` and `tests/scripts/test_package.py` (new methods only, verified with `git diff` showing only `+` lines for `test_package.py`). Any other modified test file is a contract breach: stop and ask the developer.

(If the branch's remote default is not `origin/main`, use `git remote show origin` to find it, as the PR base.)

- [ ] **Step 4: Lint and formatting**

```powershell
$env:CLANG_TIDY = "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Tools\Llvm\x64\bin\clang-tidy.exe"
python scripts/lint.py --changed origin/main --quick --profile fast
"exit=$LASTEXITCODE"
```

Expected: no findings in changed files, `exit=0`. Fix any finding in the new code (the functions are kept short for the complexity limit); do not add suppressions without a stated reason. Then run the format script from "Ground rules" once more and confirm `git diff --stat` shows no unrelated files.

- [ ] **Step 5: Manual smoke test (cannot be automated here)**

With a seed that places another player's item in a chest, a barrel, a runestone spot, a legend spot and a gargoyle key spot of the Fields (G1/G3), and one of the player's own level unlocks in a chest: run the game (`gauntlet.exe` from the build output), enter the level, and confirm each spot shows the spinning Archipelago icon; open the chest and break the barrel and collect each; confirm a short pickup sound, the model disappears, no card or message appears, health/gold/keys/runes are unchanged, and the server logs the check once. Confirm the own level unlock then arrives from the server. Record the result in the PR description. Chests are covered here only by this step (the automated chest tests stop at the converted contents).

- [ ] **Step 6: Independent QA review (required before a PR by `AGENTS.md`)**

Invoke the `qa-review` skill as a reviewer who did not write the change. Give it: `Doc/11-10-2026_archipelago-generic-item-model/Spec.md` (acceptance criteria AC-001 to AC-017), the diff (`git diff origin/main...HEAD`), and the new test files (`ObjReaderTests.cpp`, `ModelSetObjTests.cpp`, `ItemPickupNoEffectTests.cpp`, `ArchipelagoUngrantedPickupTests.cpp`, `ArchipelagoGenericItemTests.cpp`, `ArchipelagoGenericOverrideTests.cpp`, `AssetRootsArchipelagoTests.cpp`, `ArchipelagoGenericLevelTests.cpp`, `ArchipelagoGenericFixturesTests.cpp`, `PartyPickupsGenericItemTests.cpp`, `test_gen_archipelago_items.py`, and the added methods of `test_package.py`). Resolve every `critical` and `high` finding, or record an explicit written acceptance of the risk, before opening a PR. Put the findings count, resolved count and any accepted risks in the PR description's QA Review section.

- [ ] **Step 7: Commit the documentation (when commits are wanted) and stop**

```powershell
git add assets/README.md Doc/archipelago-custom-item-art-guide.md Doc/verification-reference.md Doc/11-10-2026_archipelago-generic-item-model/intent.md Doc/11-10-2026_archipelago-generic-item-model/Spec.md Doc/11-10-2026_archipelago-generic-item-model/plan.md assets/archipelago/Items
git commit -m "docs: document the shipped Archipelago item art and its checks"
```

Do not push or open a PR unless the developer asks; when they do, use a new branch from `feat/archipelago`, rebase on the latest default branch, and `gh pr create --fill` with the QA Review section filled in (`AGENTS.md`). `npm`-based checks in `AGENTS.md` do not apply to this C++ repository; the equivalents are the build, test, format and lint steps above.

---

## Self-review

**Spec coverage**

| Requirement | Task |
|---|---|
| FR-001 which items qualify | 6 (`wantsGenericArt`), 8 |
| FR-002 five location types show the model | 8 (floor, chest, barrel), 9 |
| FR-003 eligibility unchanged | 6 (`swapBlockedReason` plus parity test) |
| FR-004 equivalent items unchanged | 6, 8 (Apple stays), 10 (contract run) |
| FR-005 short sound, removal, no card or message | 4 |
| FR-006 check sent, "not granted locally" | 5, 9 |
| FR-007 nothing granted | 4, 9 |
| FR-008 unlocks still come from the server | 5 (flag items skip echo counting by existing design; the check is reported ungranted), 9 |
| FR-009 unknown own name stays vanilla | 6, 8 |
| FR-010 art failure falls back with one warning | 3, 8 |
| FR-011 OBJ in the general loader, manifest fallback | 3 |
| FR-012 mesh data the renderer consumes, generated normals | 2, 3 |
| FR-013 malformed input rejected | 2, 3 |
| FR-014 native loading unchanged | 3 (re-run of `[model]` and `[assets-decoded]`), 10 |
| FR-015 Archipelago code owns loading and tables | 6 (module and client pass), 8 |
| FR-016 ships with releases, found without the repository | 1, 7 |
| FR-017 one shared look | 6 (single record) |
| Section 17: generator path | 1 |
| Section 17: netplay digest and rollback | 10 Step 2 (digest); rollback is covered by the `m_archipelagoArt` native-state registration the level already does for every extra archive |
| AC-017 all existing tests pass | 0, 10 |

**Decision resolved:** the gate logic is shared (`swapBlockedReason`), not duplicated (Task 6, Step 6).

**Decision resolved:** the OBJ fallback has no opt-in marker. A model's textures come from its own `usemtl tex<N>` lines (several are supported; lightmap materials `tex<N>_lm<M>` are rejected), with the manifest's first `subObjects` texture as the default for faces that name none. The Spec's section 10 and 17 are updated to match.

**Placeholder scan:** no step says TBD or "similar to"; every code step shows the code. Conditional instructions (a missing include, an anchor line that may differ, a pickup-subtype filter that may exist in `PlacedItems`) each name the file, the symptom and the fix.

**Type and name consistency:** `decodeObj(text, texture)` (Task 2) is used by `ModelSet::loadObjManifest` (Task 3). `ItemKind::NoEffect` (Task 4) equals `kGenericItemSubtype` (Task 6, `static_assert`) and `kSubNoEffect` in `ArchipelagoClient.cpp` (all 17). `checkTakenPickupLocation(..., bool granted = true)` (Task 5) is called by `reportTakenLocation`. `genericItemInfo`, `kGenericItemRecord`, `kGenericItemArchive`, `genericItemArtRoot`, `setGenericItemArtRoot`, `ScopedGenericItemArtRootForTest` (Task 6) are used in Tasks 7, 8 and 9. `ArchipelagoClient::genericItemMapping`, `applyGenericOverrides(levelName, type, applyOne)` and `hasGenericItems(levelName)` (Task 6) are used in Task 8. `AssetRoots::archipelagoArt` and the fourth parameter of `resolveAssetRoots` (Task 7) are used in `main.cpp`. `LevelWorld::m_genericBase`, `applyArchipelagoGeneric`, `loadGenericArt` are declared and defined in Task 8.
