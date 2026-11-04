#include "engine/archipelago/CheckedLocations.h"

#include <exception>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "engine/core/Log.h"

namespace gdl::archipelago {

using Json = nlohmann::json;

void CheckedLocations::bindSession(std::string seed, int slot) {
    if (seed != m_seed || slot != m_slot) {
        m_ids.clear();
    }
    m_seed = std::move(seed);
    m_slot = slot;
}

bool CheckedLocations::has(int64_t id) const {
    return m_ids.contains(id);
}

bool CheckedLocations::add(int64_t id) {
    return m_ids.insert(id).second;
}

void CheckedLocations::clear() {
    m_ids.clear();
}

std::string CheckedLocations::toJson() const {
    Json root;
    root["seed"] = m_seed;
    root["slot"] = m_slot;
    root["locations"] = std::vector<int64_t>(m_ids.begin(), m_ids.end());
    return root.dump(2) + "\n";
}

bool CheckedLocations::loadJson(const std::string& text) {
    Json root;
    try {
        root = Json::parse(text);
    } catch (const std::exception& e) {
        log::warn("Archipelago: checked-locations payload unparseable: {}", e.what());
        return false;
    }
    if (!root.is_object() || root.value("seed", std::string{}) != m_seed ||
        root.value("slot", -1) != m_slot) {
        return false; // a different session's payload
    }
    m_ids.clear();
    for (const auto& id : root.value("locations", std::vector<int64_t>{})) {
        m_ids.insert(id);
    }
    return true;
}

} // namespace gdl::archipelago
