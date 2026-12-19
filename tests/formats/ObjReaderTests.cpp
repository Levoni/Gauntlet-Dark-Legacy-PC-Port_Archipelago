#include <array>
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
    CHECK(mesh.vertices[0].uv.y ==
          Approx(1.0f)); // OBJ v = 0 is the bottom, the engine's is the top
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
    const Mesh mesh =
        formats::decodeObj("v 0 0 0\nv 1 0 0\nv 0 1 0\nv 2 0 0\nv 3 0 0\nv 2 1 0\n"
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
    const auto corners = std::to_array<Vec3>({{0.0f, 0.0f, 0.0f},
                                              {0.5f, 0.0f, 0.0f},
                                              {0.5f, 0.25f, 0.0f},
                                              {1.0f, 0.0f, 0.0f},
                                              {1.5f, 0.0f, 0.0f},
                                              {1.5f, 0.25f, 0.0f}});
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
    const auto bad = std::to_array<const char*>({
        "v 0 0 0\nv 1 0 0\nf 1 2 3\n",                         // index past the vertices
        "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1 2\n",                  // a face needs three corners
        "v 0 0 0\nv 1 0 nan\nv 0 1 0\nf 1 2 3\n",              // not a finite number
        "v 0 0 0\nv 1 0 inf\nv 0 1 0\nf 1 2 3\n",              // not a finite number
        "v 0 0 0\nv 1 0 0\nv 0 1 0\n",                         // no faces
        "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 0 1 2\n",                // OBJ indices start at one
        "v a b c\nf 1 1 1\n",                                  // not numbers
        "v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1/9 2 3\n",              // texture index past the coordinates
        "v 0 0 0\nv 1 0 0\nv 0 1 0\nvn 0 0 1\nf 1//7 2 3\n",   // normal index past the normals
        "v 0 0 0\nv 1 0 0\nv 0 1 0\nusemtl texabc\nf 1 2 3\n", // a tex material needs digits
        "v 0 0 0\nv 1 0 0\nv 0 1 0\nusemtl tex\nf 1 2 3\n",    // a tex material needs digits
        "v 0 0 0\nv 1 0 0\nv 0 1 0\nusemtl tex1_lm2\nf 1 2 3\n", // lightmaps are not supported
        "v 0 0 0\nv 1 0 0\nv 0 1 0\nusemtl tex99999999999\nf 1 2 3\n", // not a texture index
        "",                                                            // nothing at all
    });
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
