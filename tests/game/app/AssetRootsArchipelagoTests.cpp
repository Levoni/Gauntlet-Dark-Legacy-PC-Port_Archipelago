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
    const auto roots =
        resolveAssetRoots(root, "developer/assets", "developer/data", "developer/art");
    REQUIRE(roots.archipelagoArt == root / "ArChiPelago" / "items");
}

TEST_CASE("the developer Archipelago art path is used without a packaged tree",
          "[game][asset-roots][archipelago]") {
    const auto root = test::scratchDirectory("asset-roots-art-developer");
    const auto roots =
        resolveAssetRoots(root, "developer/assets", "developer/data", "developer/art");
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
