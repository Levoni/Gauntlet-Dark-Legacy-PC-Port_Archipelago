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
