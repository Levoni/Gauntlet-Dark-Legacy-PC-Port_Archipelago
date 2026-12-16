#include "engine/archipelago/ApDataPackage.h"

#include <algorithm>
#include <fstream>
#include <system_error>
#include <utility>

#include <nlohmann/json.hpp>

namespace gdl::archipelago::ap {
namespace {

using nlohmann::json;

std::string lettersAndDigits(const std::string& text) {
    std::string out;
    std::ranges::copy_if(text, std::back_inserter(out), [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
    });
    return out;
}

std::unordered_map<int64_t, std::string> invert(const json& package, const char* key) {
    std::unordered_map<int64_t, std::string> byId;
    const auto it = package.find(key);
    if (it == package.end() || !it->is_object()) {
        return byId;
    }
    for (const auto& [name, id] : it->items()) {
        if (id.is_number_integer()) {
            byId[id.get<int64_t>()] = name;
        }
    }
    return byId;
}

} // namespace

DataPackage::DataPackage(std::filesystem::path cacheDir) : m_cacheDir(std::move(cacheDir)) {}

std::filesystem::path DataPackage::cachePath(const std::string& game,
                                             const std::string& checksum) const {
    return m_cacheDir / (lettersAndDigits(game) + "-" + lettersAndDigits(checksum) + ".json");
}

bool DataPackage::loadFromCache(const std::string& game, const std::string& checksum) {
    {
        const std::scoped_lock lock(m_mutex);
        const auto it = m_games.find(game);
        if (it != m_games.end() && !checksum.empty() && it->second.checksum == checksum) {
            return true; // already loaded this version in this process
        }
    }
    std::ifstream file(cachePath(game, checksum));
    if (!file.is_open()) {
        return false;
    }
    const json package = json::parse(file, nullptr, false);
    if (package.is_discarded() || !package.is_object()) {
        return false;
    }
    store(game, package);
    return true;
}

void DataPackage::ingest(const std::string& game, const json& package, bool writeCache) {
    store(game, package);
    const std::string checksum = package.value("checksum", std::string{});
    if (!writeCache || checksum.empty()) {
        return;
    }
    std::error_code ec;
    std::filesystem::create_directories(m_cacheDir, ec);
    std::ofstream out(cachePath(game, checksum));
    if (out.is_open()) {
        out << package.dump();
    }
}

std::string DataPackage::itemName(const std::string& game, int64_t id) const {
    const std::scoped_lock lock(m_mutex);
    const auto games = m_games.find(game);
    if (games == m_games.end()) {
        return {};
    }
    const auto name = games->second.items.find(id);
    return name == games->second.items.end() ? std::string{} : name->second;
}

std::string DataPackage::locationName(const std::string& game, int64_t id) const {
    const std::scoped_lock lock(m_mutex);
    const auto games = m_games.find(game);
    if (games == m_games.end()) {
        return {};
    }
    const auto name = games->second.locations.find(id);
    return name == games->second.locations.end() ? std::string{} : name->second;
}

void DataPackage::clear() {
    const std::scoped_lock lock(m_mutex);
    m_games.clear();
}

void DataPackage::store(const std::string& game, const json& package) {
    Names names;
    names.checksum = package.value("checksum", std::string{});
    names.items = invert(package, "item_name_to_id");
    names.locations = invert(package, "location_name_to_id");
    const std::scoped_lock lock(m_mutex);
    m_games[game] = std::move(names);
}

} // namespace gdl::archipelago::ap
