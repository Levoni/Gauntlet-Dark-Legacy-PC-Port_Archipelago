#include <cstdint>
#include <limits>
#include <set>
#include <string>
#include <thread>

#include <catch2/catch_test_macros.hpp>

#include "engine/archipelago/ProgressionItems.h"
#include "engine/archipelago/ProgressionState.h"

using namespace gdl::archipelago;

TEST_CASE("progression item ids sit in three consecutive blocks after 1083",
          "[archipelago][progression]") {
    CHECK(shardItemId(1) == 1084);
    CHECK(shardItemId(10) == 1093);
    CHECK(shardItemId(0) == 0);
    CHECK(shardItemId(11) == 0);
    CHECK(realmItemId(1) == 1094);
    CHECK(realmItemId(8) == 1101);
    CHECK(realmItemId(0) == 0);
    CHECK(realmItemId(9) == 0);
    CHECK(kLevelItemBase == 1102);
    CHECK(kLevelItemBase + kLevelItemCount - 1 == 1152);
    CHECK(progressionItems().size() == 69);
}

TEST_CASE("progression items are named and numbered in order", "[archipelago][progression]") {
    const auto& items = progressionItems();
    REQUIRE(items.size() == 69);
    for (std::size_t i = 0; i < items.size(); ++i) {
        CHECK(items[i].id == 1084 + static_cast<int64_t>(i));
    }
    CHECK(items[0].name == "Mirror Shard - Town");
    CHECK(items[9].name == "Mirror Shard - Underworld");
    CHECK(items[10].name == "Town Realm Unlock");
    CHECK(items[17].name == "Dream Realm Unlock");
    CHECK(items[18].name == "Town - Fields Unlock");
    CHECK(items.back().name == "Battlefield - Citadel Unlock");
    std::set<std::string> names;
    for (const auto& item : items) {
        CHECK(names.insert(item.name).second);
    }
}

TEST_CASE("the level table has 51 rows in id-slot order", "[archipelago][progression]") {
    const auto rows = levelRows();
    REQUIRE(rows.size() == 51);
    std::set<int64_t> beats;
    for (std::size_t i = 0; i < rows.size(); ++i) {
        CHECK(rows[i].unlockItemId == kLevelItemBase + static_cast<int64_t>(i));
        CHECK(beats.insert(rows[i].beatLocationId).second);
    }
    const LevelUnlockRow* fields = findLevelRow(7, 0);
    REQUIRE(fields != nullptr);
    CHECK(fields->level == "LEVELG1");
    CHECK(fields->beatLocationId == 63);
    CHECK(fields->unlockItemId == 1102);
    CHECK(fields->unlockName == "Town - Fields Unlock");
    // Castle's wdata order is A1, A6, A2...: the second level is A6 ("Dungeon"), exit tag a2.
    const LevelUnlockRow* dungeon = findLevelRow(1, 1);
    REQUIRE(dungeon != nullptr);
    CHECK(dungeon->level == "LEVELA6");
    CHECK(dungeon->beatLocationId == 6047);
    CHECK(dungeon->unlockItemId == 1114);
    CHECK(levelSlot(1, 1) == 12);
    const LevelUnlockRow* citadel = findLevelRow(8, 3);
    REQUIRE(citadel != nullptr);
    CHECK(citadel->beatLocationId == 25001);
    CHECK(citadel->unlockItemId == 1152);
}

TEST_CASE("levels outside the 51 have no row", "[archipelago][progression]") {
    CHECK(findLevelRow(12, 0) == nullptr); // secret
    CHECK(findLevelRow(13, 0) == nullptr); // tower
    CHECK(findLevelRow(0, 0) == nullptr);  // test
    CHECK(findLevelRow(7, 5) == nullptr);  // the town has five levels
    CHECK(findLevelRow(-1, 0) == nullptr);
    CHECK(findLevelRow(7, -1) == nullptr);
    CHECK_FALSE(levelSlot(12, 0).has_value());
}

TEST_CASE("crystal type locations start 500 above the last level's first id",
          "[archipelago][progression]") {
    CHECK(crystalLocationId(2) == 25501);
    CHECK(crystalLocationId(8) == 25507);
    CHECK(crystalLocationId(1) == 0);
    CHECK(crystalLocationId(9) == 0);
}

TEST_CASE("a fresh state is off and empty", "[archipelago][progression]") {
    const ProgressionState state;
    CHECK(state.access() == ProgressionAccess{});
}

TEST_CASE("options change the snapshot and bump the revision only when they change",
          "[archipelago][progression]") {
    ProgressionState state;
    const auto start = state.access().revision;
    state.setOption(ProgressionState::Option::LevelUnlocks, true);
    CHECK(state.access().levelUnlocks);
    CHECK(state.access().revision == start + 1);
    state.setOption(ProgressionState::Option::LevelUnlocks, true);
    CHECK(state.access().revision == start + 1);
    state.setOption(ProgressionState::Option::RealmUnlocks, true);
    state.setOption(ProgressionState::Option::Shards, true);
    CHECK(state.access().realmUnlocks);
    CHECK(state.access().shards);
    state.setOption(ProgressionState::Option::Shards, false);
    CHECK_FALSE(state.access().shards);
}

TEST_CASE("owned items land in the right masks", "[archipelago][progression]") {
    ProgressionState state;
    CHECK(state.addItem(1084));       // Mirror Shard - Town: order 1
    CHECK_FALSE(state.addItem(1084)); // already owned
    CHECK(state.addItem(1093));       // Mirror Shard - Underworld: order 10
    CHECK(state.addItem(1094));       // Town Realm Unlock: gate 1
    CHECK(state.addItem(1102));       // Town - Fields Unlock
    CHECK(state.addItem(1152));       // Battlefield - Citadel Unlock
    const ProgressionAccess access = state.access();
    CHECK(access.shardMask == ((1U << 1) | (1U << 10)));
    CHECK(access.realmOwned(1));
    CHECK_FALSE(access.realmOwned(2));
    CHECK_FALSE(access.realmOwned(0));
    CHECK_FALSE(access.realmOwned(9));
    CHECK(access.levelOwned(7, 0));
    CHECK_FALSE(access.levelOwned(7, 1));
    CHECK(access.levelOwned(8, 3));
    CHECK_FALSE(access.levelOwned(12, 0));
}

TEST_CASE("ids outside the progression blocks are ignored", "[archipelago][progression]") {
    ProgressionState state;
    const auto start = state.access().revision;
    CHECK_FALSE(state.addItem(0));
    CHECK_FALSE(state.addItem(1000));
    CHECK_FALSE(state.addItem(1083));
    CHECK_FALSE(state.addItem(1153));
    CHECK(state.access() == ProgressionAccess{});
    CHECK(state.access().revision == start);
}

TEST_CASE("clearItems keeps the options and reset clears both", "[archipelago][progression]") {
    ProgressionState state;
    state.setOption(ProgressionState::Option::RealmUnlocks, true);
    state.addItem(1094);
    state.clearItems();
    CHECK(state.access().realmUnlocks);
    CHECK_FALSE(state.access().realmOwned(1));
    state.addItem(1094);
    state.reset();
    CHECK_FALSE(state.access().realmUnlocks);
    CHECK_FALSE(state.access().realmOwned(1));
    const auto settled = state.access().revision;
    state.reset(); // nothing changed
    state.clearItems();
    CHECK(state.access().revision == settled);
}

TEST_CASE("a successful addItem bumps the revision by exactly one", "[archipelago][progression]") {
    ProgressionState state;
    const auto start = state.access().revision;
    CHECK(state.addItem(1094));
    CHECK(state.access().revision == start + 1);
    CHECK_FALSE(state.addItem(1094));
    CHECK(state.access().revision == start + 1);
}

TEST_CASE("clearItems and reset bump the revision when they change something",
          "[archipelago][progression]") {
    ProgressionState state;
    state.addItem(1102);
    const auto owned = state.access().revision;
    state.clearItems();
    CHECK(state.access().revision == owned + 1);

    state.setOption(ProgressionState::Option::Shards, true);
    const auto optioned = state.access().revision;
    state.reset();
    CHECK(state.access().revision == optioned + 1);
}

TEST_CASE("negative and extreme ids are ignored by addItem", "[archipelago][progression]") {
    ProgressionState state;
    const auto start = state.access().revision;
    CHECK_FALSE(state.addItem(-1));
    CHECK_FALSE(state.addItem(std::numeric_limits<int64_t>::min()));
    CHECK_FALSE(state.addItem(std::numeric_limits<int64_t>::max()));
    CHECK(state.access() == ProgressionAccess{});
    CHECK(state.access().revision == start);
}

TEST_CASE("concurrent adds only ever grow the snapshot", "[archipelago][progression]") {
    ProgressionState state;
    std::thread writer([&state] {
        for (int64_t id = 1102; id <= 1152; ++id) {
            state.addItem(id);
        }
    });
    ProgressionAccess previous = state.access();
    for (int i = 0; i < 20000; ++i) {
        const ProgressionAccess current = state.access();
        CHECK((current.levelMask & previous.levelMask) == previous.levelMask);
        CHECK(current.revision >= previous.revision);
        previous = current;
    }
    writer.join();
    const ProgressionAccess last = state.access();
    CHECK((last.levelMask & previous.levelMask) == previous.levelMask);
    CHECK(last.revision >= previous.revision);
    for (int32_t slot = 0; slot < kLevelItemCount; ++slot) {
        CHECK((last.levelMask & (uint64_t{1} << slot)) != 0);
    }
}

TEST_CASE("grantShard records the game's own mirror shards in the session set",
          "[archipelago][progression][shard]") {
    ProgressionState state;
    CHECK(state.grantShard(1));
    CHECK(state.grantShard(9));        // Temple
    CHECK(state.grantShard(10));       // Underworld
    CHECK_FALSE(state.grantShard(1));  // already held
    CHECK_FALSE(state.grantShard(0));  // below the tower's first shard
    CHECK_FALSE(state.grantShard(11)); // the battlefield has no mirror shard
    const ProgressionAccess items = state.access();
    CHECK(items.shardMask == static_cast<uint16_t>((1U << 1) | (1U << 9) | (1U << 10)));
    CHECK_FALSE(items.shards); // granting a shard is not the world turning an option on
}

TEST_CASE("grantShard bumps the revision only when the set changes",
          "[archipelago][progression][shard]") {
    ProgressionState state;
    const uint32_t before = state.access().revision;
    REQUIRE(state.grantShard(4));
    CHECK(state.access().revision == before + 1);
    CHECK_FALSE(state.grantShard(4));
    CHECK(state.access().revision == before + 1);
}
