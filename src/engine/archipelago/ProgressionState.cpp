#include "engine/archipelago/ProgressionState.h"

#include "engine/archipelago/ProgressionItems.h"

namespace gdl::archipelago {

namespace {

// Sets `bit` in `mask`; true when it was not set.
template <class Mask> bool setBit(Mask& mask, Mask bit) {
    if ((mask & bit) != 0) {
        return false;
    }
    mask = static_cast<Mask>(mask | bit);
    return true;
}

bool inBlock(int64_t id, int64_t base, int32_t count) {
    return id >= base && id < base + count;
}

} // namespace

bool ProgressionAccess::levelOwned(int32_t realmId, int32_t index) const {
    const auto slot = levelSlot(realmId, index);
    return slot.has_value() && (levelMask & (uint64_t{1} << static_cast<uint32_t>(*slot))) != 0;
}

bool ProgressionAccess::realmOwned(int32_t gate) const {
    return gate >= 1 && gate <= kRealmItemCount &&
           (realmMask & (1U << static_cast<uint32_t>(gate))) != 0;
}

void ProgressionState::setOption(Option option, bool enabled) {
    const std::scoped_lock lock(m_mutex);
    bool* flag = nullptr;
    switch (option) {
    case Option::LevelUnlocks: flag = &m_access.levelUnlocks; break;
    case Option::RealmUnlocks: flag = &m_access.realmUnlocks; break;
    case Option::Shards: flag = &m_access.shards; break;
    }
    if (flag != nullptr && *flag != enabled) {
        *flag = enabled;
        ++m_access.revision;
    }
}

bool ProgressionState::addItem(int64_t itemId) {
    const std::scoped_lock lock(m_mutex);
    bool added = false;
    if (inBlock(itemId, kShardItemBase, kShardItemCount)) {
        added =
            setBit(m_access.shardMask, static_cast<uint16_t>(1U << (itemId - kShardItemBase + 1)));
    } else if (inBlock(itemId, kRealmItemBase, kRealmItemCount)) {
        added =
            setBit(m_access.realmMask, static_cast<uint16_t>(1U << (itemId - kRealmItemBase + 1)));
    } else if (inBlock(itemId, kLevelItemBase, kLevelItemCount)) {
        added = setBit(m_access.levelMask, uint64_t{1} << (itemId - kLevelItemBase));
    }
    if (added) {
        ++m_access.revision;
    }
    return added;
}

bool ProgressionState::grantShard(int32_t order) {
    if (order < 1 || order > kShardItemCount) {
        return false; // shard orders are 1 to 10: the eight provinces, then temple and underworld
    }
    const std::scoped_lock lock(m_mutex);
    const bool added = setBit(m_access.shardMask, static_cast<uint16_t>(1U << order));
    if (added) {
        ++m_access.revision;
    }
    return added;
}

void ProgressionState::clearItems() {
    const std::scoped_lock lock(m_mutex);
    if (m_access.realmMask != 0 || m_access.shardMask != 0 || m_access.levelMask != 0) {
        m_access.realmMask = 0;
        m_access.shardMask = 0;
        m_access.levelMask = 0;
        ++m_access.revision;
    }
}

void ProgressionState::reset() {
    const std::scoped_lock lock(m_mutex);
    const ProgressionAccess before = m_access;
    m_access = ProgressionAccess{};
    m_access.revision = before.revision;
    if (m_access != before) {
        ++m_access.revision;
    }
}

ProgressionAccess ProgressionState::access() const {
    const std::scoped_lock lock(m_mutex);
    return m_access;
}

} // namespace gdl::archipelago
