#pragma once
#include <mutex>
#include <utility>

#include "engine/archipelago/ApTypes.h"

namespace gdl::archipelago::ap {

/** One SessionSnapshot behind a mutex. The network thread writes; any thread reads copies. */
class SessionData {
public:
    SessionSnapshot snapshot() const {
        const std::scoped_lock lock(m_mutex);
        return m_data;
    }

    /** Runs fn(const SessionSnapshot&) under the lock and returns its result. */
    template <typename Fn> auto read(Fn&& fn) const {
        const std::scoped_lock lock(m_mutex);
        return std::forward<Fn>(fn)(m_data);
    }

    /** Runs fn(SessionSnapshot&) under the lock and returns its result. fn must not call back
     * into this object. */
    template <typename Fn> auto update(Fn&& fn) {
        const std::scoped_lock lock(m_mutex);
        return std::forward<Fn>(fn)(m_data);
    }

    void reset() {
        const std::scoped_lock lock(m_mutex);
        m_data = SessionSnapshot{};
    }

private:
    mutable std::mutex m_mutex;
    SessionSnapshot m_data;
};

} // namespace gdl::archipelago::ap
