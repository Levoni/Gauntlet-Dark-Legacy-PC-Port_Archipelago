#include "engine/archipelago/CheckedLocations.h"

#include <cstdint>
#include <exception>
#include <unordered_set>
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
    std::unordered_set<int64_t> parsed;
    try {
        const Json root = Json::parse(text);
        if (!root.is_object() || root.value("seed", std::string{}) != m_seed ||
            root.value("slot", -1) != m_slot) {
            return false; // a different session's payload (expected, not an error)
        }
        for (const auto& id : root.value("locations", std::vector<int64_t>{})) {
            parsed.insert(id);
        }
    } catch (const std::exception& e) {
        log::warn("Archipelago: checked-locations payload unparseable: {}", e.what());
        return false; // leave existing state untouched
    }
    m_ids = std::move(parsed); // only replace on the fully-successful path
    return true;
}

} // namespace gdl::archipelago
