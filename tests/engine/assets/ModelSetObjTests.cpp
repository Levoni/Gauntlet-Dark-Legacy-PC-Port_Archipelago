#include <array>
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
std::filesystem::path
objSet(std::string_view name,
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
    REQUIRE(withTexture.load(
        objSet("obj-set-default-4",
               R"("name":"TRI","file":"models/TRI.obj","subObjects":[{"texture":4}])")));
    CHECK(withTexture.mesh(0).parts[0].texture == 4);
    ModelSet without;
    REQUIRE(without.load(objSet("obj-set-default-0")));
    CHECK(without.mesh(0).parts[0].texture == 0);
}

TEST_CASE("unsafe or unusable model entries leave the set unloaded", "[model][obj-models]") {
    const std::string absolute =
        (std::filesystem::temp_directory_path() / "x.obj").generic_string();
    const auto fields = std::to_array<std::string>({
        R"("name":"TRI","file":"../outside.obj")",
        R"("name":"TRI","file":"models/../../outside.obj")",
        R"("name":"TRI","file":")" + absolute + R"(")",
        R"("name":"TRI","file":"models/TRI.txt")",
        R"("name":"TRI","file":"models/MISSING.obj")",
        R"("name":"TRI")",            // no file: a stub, as in an inspection export that names none
        R"("file":"models/TRI.obj")", // no name
    });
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
    writeTextFile(dir / "objects.json", R"({"objects":[{"name":"TRI","file":"models/A.obj"},)"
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
