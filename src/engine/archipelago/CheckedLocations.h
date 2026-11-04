#pragma once

#include <cstdint>
#include <string>
#include <unordered_set>

namespace gdl::archipelago {

/**
 * The Archipelago locations already reported as checked this session. Game-thread only.
 * Tagged with the session identity (seed + slot) it belongs to so a payload from another
 * seed/slot is never applied. Persisted next to the saves (see ArchipelagoClient).
 */
class CheckedLocations {
public:
    /** Binds the set to a session; clears the ids when the session identity changes. */
    void bindSession(std::string seed, int slot);

    /** True once id has been recorded for the bound session. */
    bool has(int64_t id) const;

    /** Records id. Returns true only if it was newly added (false if already present). */
    bool add(int64_t id);

    /** Drops all recorded ids but keeps the bound session identity. */
    void clear();

    /** Serializes the session identity and ids to JSON text. */
    std::string toJson() const;

    /**
     * Replaces the ids from JSON text, but only when the payload's session identity matches
     * the currently bound one. Returns true when applied, false when rejected or unparseable.
     */
    bool loadJson(const std::string& text);

private:
    std::string m_seed;
    int m_slot = -1;
    std::unordered_set<int64_t> m_ids;
};

} // namespace gdl::archipelago
