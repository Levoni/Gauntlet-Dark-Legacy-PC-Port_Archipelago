#pragma once
#include <cstdint>
#include <filesystem>
#include <map>
#include <mutex>
#include <string>
#include <unordered_map>

#include <nlohmann/json_fwd.hpp>

namespace gdl::archipelago::ap {

/**
 * Item and location names per game. A game's package is cached on disk as
 * `<letters+digits of game>-<letters+digits of checksum>.json` (the layout the previous library
 * used, so existing cache files stay valid). Thread-safe.
 */
class DataPackage {
public:
    explicit DataPackage(std::filesystem::path cacheDir);

    std::filesystem::path cachePath(const std::string& game, const std::string& checksum) const;

    /** Loads the cached package for this exact checksum. False when missing or unreadable. */
    bool loadFromCache(const std::string& game, const std::string& checksum);

    /** Stores a package received from the server, optionally writing the cache file. */
    void ingest(const std::string& game, const nlohmann::json& package, bool writeCache);

    /** The name, or an empty string when the game or id is unknown. */
    std::string itemName(const std::string& game, int64_t id) const;
    std::string locationName(const std::string& game, int64_t id) const;

    void clear();

private:
    struct Names {
        std::string checksum;
        std::unordered_map<int64_t, std::string> items;
        std::unordered_map<int64_t, std::string> locations;
    };

    void store(const std::string& game, const nlohmann::json& package);

    std::filesystem::path m_cacheDir;
    mutable std::mutex m_mutex;
    std::map<std::string, Names> m_games;
};

} // namespace gdl::archipelago::ap
