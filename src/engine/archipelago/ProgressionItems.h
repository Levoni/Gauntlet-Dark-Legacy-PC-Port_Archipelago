#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace gdl::archipelago {

/** Progression item ids, appended after the chest items (which end at 1083): 10 shards in the
 * tower's order, 8 realm doors by crystal gate, then one unlock per randomizable level. */
inline constexpr int64_t kShardItemBase = 1084;
inline constexpr int32_t kShardItemCount = 10;
inline constexpr int64_t kRealmItemBase = 1094;
inline constexpr int32_t kRealmItemCount = 8;
inline constexpr int64_t kLevelItemBase = 1102;
inline constexpr int32_t kLevelItemCount = 51;

/** One past the last flag item id: the shards, realm unlocks and level unlocks are contiguous. */
inline constexpr int64_t kFlagItemEnd = kLevelItemBase + kLevelItemCount;
/** Whether `id` is a shard, realm-unlock or level-unlock item: a flag with no inventory effect. */
constexpr bool isFlagItem(int64_t id) {
    return id >= kShardItemBase && id < kFlagItemEnd;
}

/** LocationInfo::type values of the kinds that are not world.json instances. The mirror shard
 * locations (tower order 1 to 10, ids 25508 to 25517) follow the crystal-type ones, belong to
 * their realm's boss level, and are table-only: nothing scouts, swaps or detects them yet. */
inline constexpr int32_t kLocationTypeBeatLevel = 5;
inline constexpr int32_t kLocationTypeCrystalType = 6;
inline constexpr int32_t kLocationTypeMirrorShard = 8;

/** The crystal-type locations: gates 2 to 8, 500 above the first id of the last level. */
inline constexpr int64_t kCrystalLocationBase = 25501;
inline constexpr int32_t kFirstCrystalGate = 2;
inline constexpr int32_t kLastCrystalGate = 8;

/** The mirror-shard locations: tower order 1 to 10, contiguous after the crystal block. */
inline constexpr int64_t kShardLocationBase = 25508;
inline constexpr int32_t kShardLocationCount = 10;

/** One randomizable level: where the game keeps it, and its two Archipelago identities. */
struct LevelUnlockRow {
    int32_t realmId;        ///< the original's world id (Town 7, Mountain 2, Castle 1, ...)
    int32_t index;          ///< place in the realm's wdata order, from nought (= LevelRef::index)
    std::string_view level; ///< folder name such as "LEVELG1"
    std::string_view unlockName;
    int64_t beatLocationId;
    int64_t unlockItemId;
};

/** A progression item for the exported list and the item lookup. */
struct ProgressionItem {
    std::string name;
    int64_t id;
    std::string_view category; ///< "Mirror Shard", "Realm Unlock" or "Level Unlock"
};

/** The 51 randomizable levels in id-slot order (the order of their unlock item ids). */
std::span<const LevelUnlockRow> levelRows();
/** The row of a level by realm id and place in the realm, or nullptr (Secret, Tower, Test and
 * out-of-range levels have none). */
const LevelUnlockRow* findLevelRow(int32_t realmId, int32_t index);
/** The row's position in levelRows(), or nullopt. */
std::optional<int32_t> levelSlot(int32_t realmId, int32_t index);
/** The shard item for a tower order (1 to 10), or 0. */
int64_t shardItemId(int32_t order);
/** The realm-unlock item for a crystal gate (1 to 8), or 0. */
int64_t realmItemId(int32_t gate);
/** The crystal-type location for a gate (2 to 8), or 0. */
int64_t crystalLocationId(int32_t gate);
/** The mirror-shard location for a tower order (1 to 10), or 0. */
int64_t shardLocationId(int32_t order);
/** All 69 progression items in id order. */
const std::vector<ProgressionItem>& progressionItems();

} // namespace gdl::archipelago
