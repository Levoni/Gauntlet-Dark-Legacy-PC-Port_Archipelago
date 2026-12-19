#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <set>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "engine/archipelago/ArchipelagoClient.h"
#include "engine/assets/WorldLayout.h"

namespace ap = gdl::archipelago::ap;

using gdl::ItemInfo;
using gdl::archipelago::ArchipelagoClient;
using gdl::archipelago::ItemMapping;

namespace {
// Subtypes WorldLayout.h does not name; values match the retail world.json powerup subtypes.
constexpr int32_t kSubKey = 2;
constexpr int32_t kSubTimeBomb = 44;
constexpr int32_t kPlacedEnemySub = 0;
constexpr std::size_t kExpectedItemCount = 84;
constexpr int32_t kSubLegend = 13;
constexpr int kExpectedLegends = 9;
constexpr int32_t kSubGargoyleKey = 16;
constexpr int kExpectedRunestones = 13;
} // namespace

TEST_CASE("startup archipelago flag defaults false and is settable", "[archipelago]") {
    ArchipelagoClient client;
    CHECK_FALSE(client.archipelagoModeSelected());
    client.setArchipelagoModeSelected(true);
    CHECK(client.archipelagoModeSelected());
}

TEST_CASE("current() returns the active client or null", "[archipelago]") {
    auto* const before = ArchipelagoClient::current();
    {
        ArchipelagoClient client;
        client.markActive();
        CHECK(ArchipelagoClient::current() == &client);
    }
    // Destruction clears the active pointer.
    CHECK(ArchipelagoClient::current() == nullptr);
    (void)before;
}

TEST_CASE("session() is one process-wide active instance", "[archipelago]") {
    ArchipelagoClient& first = ArchipelagoClient::session();
    CHECK(&ArchipelagoClient::session() == &first);
    CHECK(ArchipelagoClient::current() == &first);
    ArchipelagoClient::resetSessionForTest();
    CHECK(ArchipelagoClient::current() == nullptr);
    CHECK(&ArchipelagoClient::session() == &first); // same object, active again
    ArchipelagoClient::resetSessionForTest();
}

TEST_CASE("the session mode flag can be set and cleared through current()", "[archipelago]") {
    auto& session = ArchipelagoClient::session();
    session.setArchipelagoModeSelected(true);
    REQUIRE(ArchipelagoClient::current() != nullptr);
    CHECK(ArchipelagoClient::current()->archipelagoModeSelected());
    ArchipelagoClient::current()->setArchipelagoModeSelected(false);
    CHECK_FALSE(session.archipelagoModeSelected());
    session.setArchipelagoModeSelected(true);
    ArchipelagoClient::resetSessionForTest(); // reset also clears the mode
    CHECK_FALSE(session.archipelagoModeSelected());
    CHECK(session.assignedItemName(1).empty());
}

TEST_CASE("updateDebugInfo is a no-op on a never-initialized client", "[archipelago]") {
    ArchipelagoClient client;
    client.cacheAssignmentForTest(1, "Apple");
    client.updateDebugInfo(); // must not touch the library or crash
    client.updateDebugInfo();
    CHECK_FALSE(client.isInitialized());
    CHECK(client.assignedItemName(1) == "Apple");
}

TEST_CASE("destroying a non-active client leaves current() unchanged", "[archipelago]") {
    ArchipelagoClient active;
    active.markActive();
    {
        const ArchipelagoClient other;
    }
    CHECK(ArchipelagoClient::current() == &active);
}

TEST_CASE("markActive() on another client replaces the first", "[archipelago]") {
    ArchipelagoClient second;
    {
        ArchipelagoClient first;
        first.markActive();
        second.markActive();
        CHECK(ArchipelagoClient::current() == &second);
    }
    // Destroying the no-longer-active first client must not clear the pointer.
    CHECK(ArchipelagoClient::current() == &second);
}

TEST_CASE("every mapped item has a non-empty record name", "[archipelago]") {
    for (const auto& [name, mapping] : ArchipelagoClient::getAllItemMappings()) {
        INFO("item " << name);
        CHECK_FALSE(mapping.recordName.empty());
    }
}

TEST_CASE("item map keys equal the mapping names", "[archipelago]") {
    for (const auto& [key, mapping] : ArchipelagoClient::getAllItemMappings()) {
        INFO("item " << key);
        CHECK(key == mapping.name);
    }
}

TEST_CASE("item ids are unique and contiguous from 1000", "[archipelago]") {
    constexpr int64_t kFirstId = 1000;
    std::set<int64_t> ids;
    for (const auto& [name, mapping] : ArchipelagoClient::getAllItemMappings()) {
        INFO("item " << name);
        CHECK(mapping.archipelagoId >= kFirstId);
        CHECK(ids.insert(mapping.archipelagoId).second);
    }
    REQUIRE_FALSE(ids.empty());
    CHECK(*ids.begin() == kFirstId);
    CHECK(*ids.rbegin() == kFirstId + static_cast<int64_t>(ids.size()) - 1);
}

TEST_CASE("item record names are unique", "[archipelago]") {
    std::set<std::string> records;
    for (const auto& [name, mapping] : ArchipelagoClient::getAllItemMappings()) {
        INFO("item " << name);
        CHECK(records.insert(mapping.recordName).second);
    }
}

TEST_CASE("generic category names and raw record names are not item keys", "[archipelago]") {
    for (const char* name : {"Food", "Potion", "WeaponPowerUp", "ArmorPowerUp", "TREAS_GOLD"}) {
        INFO("item " << name);
        CHECK(ArchipelagoClient::getItemMapping(name) == nullptr);
    }
    // "Gold" is now the real TREAS_GOLD record rather than a generic category.
    const auto* gold = ArchipelagoClient::getItemMapping("Gold");
    REQUIRE(gold != nullptr);
    CHECK(gold->gameItemType == ItemInfo::kPowerup);
    CHECK(gold->gameItemSubId == ItemInfo::kGold);
    CHECK(gold->recordName == "TREAS_GOLD");
}

TEST_CASE("item mapping exposes real record data", "[archipelago]") {
    const auto* key = ArchipelagoClient::getItemMapping("Key");
    REQUIRE(key != nullptr);
    CHECK(key->gameItemType == ItemInfo::kPowerup);
    CHECK(key->gameItemSubId == kSubKey);
    CHECK(key->recordName == "KEY");

    const auto* ring = ArchipelagoClient::getItemMapping("Key Ring");
    REQUIRE(ring != nullptr);
    CHECK(ring->gameItemSubId == kSubKey);
    CHECK(ring->recordName == "KEYRING");

    const auto* bomb = ArchipelagoClient::getItemMapping("Time Bomb");
    REQUIRE(bomb != nullptr);
    CHECK(bomb->gameItemType == ItemInfo::kPowerup);
    CHECK(bomb->gameItemSubId == kSubTimeBomb);
    CHECK(bomb->recordName == "TIMEBOMB");

    const auto* death = ArchipelagoClient::getItemMapping("Death");
    REQUIRE(death != nullptr);
    CHECK(death->gameItemType == ItemInfo::kPlacedEnemy);
    CHECK(death->gameItemSubId == kPlacedEnemySub);
    CHECK(death->recordName == "DEATH");

    const auto* hammer = ArchipelagoClient::getItemMapping("Hammer Power-Up");
    REQUIRE(hammer != nullptr);
    CHECK(hammer->recordName == "HAMMER_ICON");
}

TEST_CASE("runestone entries are runestone powerups for all thirteen runes", "[archipelago]") {
    const auto* rune = ArchipelagoClient::getItemMapping("Rune A1");
    REQUIRE(rune != nullptr);
    CHECK(rune->gameItemType == ItemInfo::kPowerup);
    CHECK(rune->gameItemSubId == ItemInfo::kRunestone);
    CHECK(rune->recordName == "RUNEA1");

    // Intentionally guards that exactly 13 records are named RUNE*: adding or removing one
    // (or a non-runestone record with that prefix) must be a deliberate change to this test.
    int runes = 0;
    for (const auto& [name, mapping] : ArchipelagoClient::getAllItemMappings()) {
        if (mapping.recordName.starts_with("RUNE")) {
            ++runes;
            INFO("item " << name);
            CHECK(mapping.gameItemType == ItemInfo::kPowerup);
            CHECK(mapping.gameItemSubId == ItemInfo::kRunestone);
        }
    }
    CHECK(runes == kExpectedRunestones);
}

TEST_CASE("legend items are useful legend powerups for nine realms", "[archipelago]") {
    const auto* sword = ArchipelagoClient::getItemMapping("Legend Scimitar");
    REQUIRE(sword != nullptr);
    CHECK(sword->gameItemType == ItemInfo::kPowerup);
    CHECK(sword->gameItemSubId == kSubLegend);
    CHECK(sword->recordName == "QUEST_SWORD");
    CHECK(sword->priority == gdl::archipelago::ItemPriority::Useful);

    int legends = 0;
    for (const auto& [name, mapping] : ArchipelagoClient::getAllItemMappings()) {
        if (mapping.recordName.starts_with("QUEST_")) {
            ++legends;
            INFO("item " << name);
            CHECK(mapping.gameItemType == ItemInfo::kPowerup);
            CHECK(mapping.gameItemSubId == kSubLegend);
            CHECK(mapping.priority == gdl::archipelago::ItemPriority::Useful);
        }
    }
    CHECK(legends == kExpectedLegends);
}

TEST_CASE("gargoyle keys are progression powerups for the three statue kinds", "[archipelago]") {
    const std::set<std::string> expected{"GARGSERP", "GARGEAGL", "GARGLION"};
    std::set<std::string> found;
    for (const auto& [name, mapping] : ArchipelagoClient::getAllItemMappings()) {
        if (mapping.gameItemSubId == kSubGargoyleKey) {
            INFO("item " << name);
            CHECK(mapping.gameItemType == ItemInfo::kPowerup);
            CHECK(mapping.priority == gdl::archipelago::ItemPriority::Progression);
            found.insert(mapping.recordName);
        }
    }
    CHECK(found == expected);
}

TEST_CASE("item table has the expected number of entries", "[archipelago]") {
    CHECK(ArchipelagoClient::getAllItemMappings().size() == kExpectedItemCount);
}

TEST_CASE("unknown item names have no mapping", "[archipelago]") {
    CHECK(ArchipelagoClient::getItemMapping("Not An Item") == nullptr);
    CHECK(ArchipelagoClient::getItemMapping("") == nullptr);
}

TEST_CASE("item priorities follow the classification rules", "[archipelago]") {
    using gdl::archipelago::ItemPriority;
    const std::set<std::string_view> traps{"BADMEAT", "GAPPLE", "TIMEBOMB", "DEATH"};
    // Treasure (gold subtype), keys, food and potions are filler unless bad.
    const std::set<int32_t> fillerSubtypes{ItemInfo::kGold, kSubKey, 3, 4};
    std::array<int, 4> counts{};
    for (const auto& [name, mapping] : ArchipelagoClient::getAllItemMappings()) {
        INFO("item " << name);
        ItemPriority expected = ItemPriority::Useful;
        if (traps.contains(mapping.recordName)) {
            expected = ItemPriority::Trap;
        } else if (mapping.gameItemSubId == ItemInfo::kRunestone ||
                   mapping.gameItemSubId == kSubGargoyleKey) {
            expected = ItemPriority::Progression;
        } else if (fillerSubtypes.contains(mapping.gameItemSubId)) {
            expected = ItemPriority::Filler;
        }
        CHECK(mapping.priority == expected);
        ++counts[static_cast<std::size_t>(mapping.priority)];
    }
    CHECK(counts == std::array<int, 4>{24, 40, 16, 4}); // filler, useful, progression, trap
}

TEST_CASE("item priority spot checks", "[archipelago]") {
    using gdl::archipelago::ItemPriority;
    const auto priority = [](const char* name) {
        const auto* mapping = ArchipelagoClient::getItemMapping(name);
        REQUIRE(mapping != nullptr);
        return mapping->priority;
    };
    CHECK(priority("Apple") == ItemPriority::Filler);
    CHECK(priority("Gold") == ItemPriority::Filler);
    CHECK(priority("Junk") == ItemPriority::Filler);
    CHECK(priority("Key Ring") == ItemPriority::Filler);
    CHECK(priority("Red Potion") == ItemPriority::Filler);
    CHECK(priority("Hammer Power-Up") == ItemPriority::Useful);
    CHECK(priority("Shrink Potion") == ItemPriority::Useful); // a special power-up, not a potion
    CHECK(priority("Scroll") == ItemPriority::Useful);
    CHECK(priority("Rune E1") == ItemPriority::Progression);
    CHECK(priority("Bad Meat") == ItemPriority::Trap);
    CHECK(priority("Rotten Apple") == ItemPriority::Trap);
    CHECK(priority("Time Bomb") == ItemPriority::Trap);
    CHECK(priority("Death") == ItemPriority::Trap);
    CHECK(static_cast<int32_t>(ItemPriority::Filler) == 0);
    CHECK(static_cast<int32_t>(ItemPriority::Useful) == 1);
    CHECK(static_cast<int32_t>(ItemPriority::Progression) == 2);
    CHECK(static_cast<int32_t>(ItemPriority::Trap) == 3);
}

TEST_CASE("assignedItemName is empty until an assignment is cached", "[archipelago]") {
    ArchipelagoClient client;
    CHECK(client.assignedItemName(1).empty());

    client.cacheAssignmentForTest(1, "Apple");
    CHECK(client.assignedItemName(1) == "Apple");
    CHECK(client.assignedItemName(2).empty());

    client.cacheAssignmentForTest(1, "Key");
    CHECK(client.assignedItemName(1) == "Key");
}

TEST_CASE("scout request and poll are safe no-ops when not initialized", "[archipelago]") {
    ArchipelagoClient client;
    CHECK_FALSE(client.requestChestLocationScouts());
    client.pollScouts();
    client.pollScouts();
    CHECK_FALSE(client.isConnected());
    CHECK(client.assignedItemName(1).empty());
}

TEST_CASE("location info callback path caches item names by location", "[archipelago]") {
    ArchipelagoClient client;
    client.markActive();

    ap::ScoutedLocation first{};
    first.itemId = 1010;
    first.locationId = 3;
    first.itemName = "Apple";
    ap::ScoutedLocation second{};
    second.itemId = 1008;
    second.locationId = 4;
    second.itemName = "Key";
    ArchipelagoClient::ingestLocationInfoForTest({first, second});

    CHECK(client.assignedItemName(3) == "Apple");
    CHECK(client.assignedItemName(4) == "Key");
    CHECK(client.assignedItemName(5).empty());
}

TEST_CASE("location info with no active client is ignored", "[archipelago]") {
    ap::ScoutedLocation item{};
    item.locationId = 3;
    item.itemName = "Apple";
    ArchipelagoClient::ingestLocationInfoForTest({item}); // must not crash
    const ArchipelagoClient client;
    CHECK(client.assignedItemName(3).empty());
}

TEST_CASE("assignment cache tolerates a concurrent writer and reader", "[archipelago]") {
    constexpr int kIterations = 1000;
    ArchipelagoClient client;
    std::thread writer([&client] {
        for (int i = 0; i < kIterations; ++i) {
            client.cacheAssignmentForTest(i % 10, "Item" + std::to_string(i));
        }
    });
    for (int i = 0; i < kIterations; ++i) {
        const std::string name = client.assignedItemName(i % 10);
        CHECK((name.empty() || name.starts_with("Item")));
    }
    writer.join();
    CHECK_FALSE(client.assignedItemName(9).empty());
}

TEST_CASE("requestChestLocationScouts returns false when not connected", "[archipelago]") {
    ArchipelagoClient client;
    CHECK_FALSE(client.requestChestLocationScouts());
}

TEST_CASE("shutdown clears cached assignments and is safe to repeat", "[archipelago]") {
    ArchipelagoClient client;
    client.cacheAssignmentForTest(1, "Apple");
    client.shutdown(); // never initialized: must not call into the library
    CHECK(client.assignedItemName(1).empty());
    client.shutdown();
    CHECK_FALSE(client.isInitialized());
}

TEST_CASE("destroying a never-initialized client with assignments is harmless", "[archipelago]") {
    ArchipelagoClient active;
    active.markActive();
    {
        ArchipelagoClient other;
        other.cacheAssignmentForTest(1, "Apple");
    }
    CHECK(ArchipelagoClient::current() == &active);
}

TEST_CASE("batch ingest stores every item", "[archipelago]") {
    constexpr int kCount = 10;
    ArchipelagoClient client;
    client.markActive();
    std::vector<ap::ScoutedLocation> items;
    for (int i = 0; i < kCount; ++i) {
        ap::ScoutedLocation item{};
        item.locationId = i + 1;
        item.itemName = "Item" + std::to_string(i + 1);
        items.push_back(item);
    }
    ArchipelagoClient::ingestLocationInfoForTest(items);
    for (int i = 0; i < kCount; ++i) {
        CHECK(client.assignedItemName(i + 1) == "Item" + std::to_string(i + 1));
    }
}

namespace {
struct Applied {
    int64_t instanceId;
    ItemMapping item;
};

std::vector<Applied> runOverrides(ArchipelagoClient& client, bool result = true,
                                  std::string_view level = "LEVELG1") {
    std::vector<Applied> calls;
    client.applyChestOverrides(level, [&](int64_t instanceId, const ItemMapping& item) {
        calls.push_back({instanceId, item});
        return result;
    });
    return calls;
}

} // namespace

TEST_CASE("applyChestOverrides is a no-op when the mode is not selected", "[archipelago]") {
    ArchipelagoClient client;
    client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
    client.cacheAssignmentForTest(1, "Apple");
    CHECK(runOverrides(client).empty());
}

TEST_CASE("applyChestOverrides tolerates an empty callback", "[archipelago]") {
    ArchipelagoClient client;
    client.setArchipelagoModeSelected(true);
    client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
    client.cacheAssignmentForTest(1, "Apple");
    CHECK_NOTHROW(client.applyChestOverrides("LEVELG1", {}));
}

TEST_CASE("applyChestOverrides applies own-slot assignments to the mapped chests",
          "[archipelago]") {
    ArchipelagoClient client;
    client.markActive(); // the valid-locations/toggle ingest statics target the active client
    client.setArchipelagoModeSelected(true);
    client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
    client.cacheAssignmentForTest(1, "Apple");
    client.cacheAssignmentForTest(2, "Death");
    ArchipelagoClient::ingestSlotOptionForTest("chest_randomization", "1");
    ArchipelagoClient::ingestValidLocationsForTest("[1,2,3,4,5,6,7,8,9,10]");

    auto calls = runOverrides(client);
    REQUIRE(calls.size() == 2);
    std::ranges::sort(calls, {}, &Applied::instanceId);
    CHECK(calls[0].instanceId == 30); // "Town - Fields - Chest 1"
    CHECK(calls[0].item.recordName == "APPLE");
    CHECK(calls[0].item.gameItemType == 1);
    CHECK(calls[1].instanceId == 31); // "Town - Fields - Chest 2"
    CHECK(calls[1].item.recordName == "DEATH");
    CHECK(calls[1].item.gameItemType == 4);
}

TEST_CASE("applyChestOverrides skips foreign, unknown and missing assignments", "[archipelago]") {
    ArchipelagoClient client;
    client.setArchipelagoModeSelected(true);
    client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
    client.cacheAssignmentForTest(1, "Key", ArchipelagoClient::kTestOwnSlot + 1); // other player
    client.cacheAssignmentForTest(2, "Not An Item");                              // unknown name
    // locations 3..10 have no assignment

    CHECK(runOverrides(client).empty());
}

TEST_CASE("applyChestOverrides matches the level name case-insensitively", "[archipelago]") {
    ArchipelagoClient client;
    client.markActive(); // the valid-locations/toggle ingest statics target the active client
    client.setArchipelagoModeSelected(true);
    client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
    client.cacheAssignmentForTest(1, "Apple");
    ArchipelagoClient::ingestSlotOptionForTest("chest_randomization", "1");
    ArchipelagoClient::ingestValidLocationsForTest("[1,2,3,4,5,6,7,8,9,10]");
    CHECK(runOverrides(client, true, "levelg1").size() == 1);
    CHECK(runOverrides(client, true, "LevelG1").size() == 1);
}

TEST_CASE("assignedRecordNames lists own-slot mapped records once, sorted", "[archipelago]") {
    ArchipelagoClient client;
    client.markActive(); // the valid-locations/toggle ingest statics target the active client
    client.setArchipelagoModeSelected(true);
    client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
    client.cacheAssignmentForTest(1, "Rune B1");
    client.cacheAssignmentForTest(2, "Apple");
    client.cacheAssignmentForTest(3, "Apple");
    client.cacheAssignmentForTest(4, "Key", ArchipelagoClient::kTestOwnSlot + 1); // other player
    client.cacheAssignmentForTest(5, "Not An Item");                              // unknown name
    ArchipelagoClient::ingestSlotOptionForTest("chest_randomization", "1");
    ArchipelagoClient::ingestValidLocationsForTest("[1,2,3,4,5,6,7,8,9,10]");
    const std::vector<std::string> expected{"APPLE", "RUNEB1"};
    CHECK(client.assignedRecordNames("levelg1") == expected);
    CHECK(client.assignedRecordNames("LEVELD3").empty());
    CHECK(client.assignedRecordNames("").empty());
}

TEST_CASE("assignedRecordNames is empty without the mode or an own slot", "[archipelago]") {
    ArchipelagoClient client;
    client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
    client.cacheAssignmentForTest(1, "Rune B1");
    CHECK(client.assignedRecordNames("LEVELG1").empty()); // mode not selected
    client.setArchipelagoModeSelected(true);
    client.setOwnSlotForTest(0); // unknown slot
    CHECK(client.assignedRecordNames("LEVELG1").empty());
}

TEST_CASE("applyChestOverrides ignores other levels and an empty level name", "[archipelago]") {
    ArchipelagoClient client;
    client.setArchipelagoModeSelected(true);
    client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
    client.cacheAssignmentForTest(1, "Apple");
    client.cacheAssignmentForTest(2, "Death");
    CHECK(runOverrides(client, true, "LEVELD3").empty());
    CHECK(runOverrides(client, true, "").empty());
}

TEST_CASE("applyChestOverrides treats a false callback result as vanilla", "[archipelago]") {
    ArchipelagoClient client;
    client.markActive(); // the valid-locations/toggle ingest statics target the active client
    client.setArchipelagoModeSelected(true);
    client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
    client.cacheAssignmentForTest(1, "Apple");
    client.cacheAssignmentForTest(2, "Gold");
    ArchipelagoClient::ingestSlotOptionForTest("chest_randomization", "1");
    ArchipelagoClient::ingestValidLocationsForTest("[1,2,3,4,5,6,7,8,9,10]");

    std::vector<Applied> calls;
    CHECK_NOTHROW(calls = runOverrides(client, false));
    CHECK(calls.size() == 2);
}

TEST_CASE("applyChestOverrides applies nothing when the own slot is unknown", "[archipelago]") {
    ArchipelagoClient client;
    client.setArchipelagoModeSelected(true);
    client.setOwnSlotForTest(-1);
    client.cacheAssignmentForTest(1, "Apple", -1);
    CHECK(runOverrides(client).empty());

    ArchipelagoClient disconnected; // no override: getPlayerId() is -1 when not connected
    disconnected.setArchipelagoModeSelected(true);
    disconnected.cacheAssignmentForTest(1, "Apple", -1);
    CHECK(runOverrides(disconnected).empty());
}

TEST_CASE("applyChestOverrides treats slot 0 as unknown", "[archipelago]") {
    ArchipelagoClient client;
    client.setArchipelagoModeSelected(true);
    client.setOwnSlotForTest(0);
    client.cacheAssignmentForTest(1, "Apple", 0);
    CHECK(runOverrides(client).empty());
}

TEST_CASE("location info caches the owning player", "[archipelago]") {
    ArchipelagoClient client;
    client.markActive();

    constexpr int kPlayer = 7;
    ap::ScoutedLocation item{};
    item.locationId = 5;
    item.itemName = "Key";
    item.receiver.slot = kPlayer;
    ArchipelagoClient::ingestLocationInfoForTest({item});

    const auto stored = client.assignment(5);
    REQUIRE(stored.has_value());
    CHECK(stored->itemName == "Key");
    CHECK(stored->player == kPlayer);
    CHECK_FALSE(client.assignment(6).has_value());
}

// --- valid locations (slot data) -------------------------------------------------------------

TEST_CASE("no valid locations are known before slot data arrives", "[archipelago]") {
    const ArchipelagoClient client;
    CHECK_FALSE(client.validLocationsReceived());
    CHECK(client.scoutableLocationIds().empty());
    CHECK_FALSE(client.isValidLocation(1));
}

TEST_CASE("valid locations parse from the world's name -> id object", "[archipelago]") {
    ArchipelagoClient client;
    client.markActive();
    ArchipelagoClient::ingestSlotOptionForTest("chest_randomization", "1");
    ArchipelagoClient::ingestValidLocationsForTest(
        R"({"Town - Fields - Chest 2": 2, "Town - Fields - Chest 5": 5})");
    CHECK(client.validLocationsReceived());
    CHECK(client.isValidLocation(2));
    CHECK(client.isValidLocation(5));
    CHECK_FALSE(client.isValidLocation(1));
    CHECK(client.scoutableLocationIds() == std::set<int64_t>{2, 5});
}

TEST_CASE("valid locations also parse from a plain id array", "[archipelago]") {
    ArchipelagoClient client;
    client.markActive();
    ArchipelagoClient::ingestSlotOptionForTest("chest_randomization", "1");
    ArchipelagoClient::ingestValidLocationsForTest("[2, 501]");
    CHECK(client.validLocationsReceived());
    CHECK(client.scoutableLocationIds() == std::set<int64_t>{2, 501});
}

TEST_CASE("scoutable ids exclude valid ids that are not known chests", "[archipelago]") {
    ArchipelagoClient client;
    client.markActive();
    ArchipelagoClient::ingestSlotOptionForTest("chest_randomization", "1");
    // 499 is not a chest location in the client's table; 3 is.
    ArchipelagoClient::ingestValidLocationsForTest("[3, 499]");
    CHECK(client.isValidLocation(499));
    CHECK(client.scoutableLocationIds() == std::set<int64_t>{3});
}

TEST_CASE("non-integer valid-location entries are ignored", "[archipelago]") {
    ArchipelagoClient client;
    client.markActive();
    ArchipelagoClient::ingestSlotOptionForTest("chest_randomization", "1");
    ArchipelagoClient::ingestValidLocationsForTest(R"({"a": 2, "b": "3", "c": 4.5, "d": null})");
    CHECK(client.validLocationsReceived());
    CHECK(client.scoutableLocationIds() == std::set<int64_t>{2});
}

TEST_CASE("malformed or wrong-shaped valid locations leave nothing to scout", "[archipelago]") {
    ArchipelagoClient client;
    client.markActive();
    for (const char* json : {"not json", "{", "7", R"("text")", "null"}) {
        INFO("json " << json);
        ArchipelagoClient::ingestValidLocationsForTest("[2]");
        ArchipelagoClient::ingestValidLocationsForTest(json);
        CHECK_FALSE(client.validLocationsReceived());
        CHECK(client.scoutableLocationIds().empty());
    }
}

TEST_CASE("an empty valid-location list is received but scouts nothing", "[archipelago]") {
    ArchipelagoClient client;
    client.markActive();
    ArchipelagoClient::ingestValidLocationsForTest("{}");
    CHECK(client.validLocationsReceived());
    CHECK(client.scoutableLocationIds().empty());
}

TEST_CASE("valid locations with no active client are ignored", "[archipelago]") {
    ArchipelagoClient::ingestValidLocationsForTest("[2]"); // must not crash
    const ArchipelagoClient client;
    CHECK_FALSE(client.validLocationsReceived());
}

TEST_CASE("a new valid-location list replaces the previous one", "[archipelago]") {
    ArchipelagoClient client;
    client.markActive();
    ArchipelagoClient::ingestSlotOptionForTest("chest_randomization", "1");
    ArchipelagoClient::ingestValidLocationsForTest("[2, 3]");
    ArchipelagoClient::ingestValidLocationsForTest("[4]");
    CHECK(client.scoutableLocationIds() == std::set<int64_t>{4});
}

TEST_CASE("legend randomization option defaults off", "[archipelago]") {
    ArchipelagoClient client;
    client.markActive();
    CHECK_FALSE(client.legendRandomization());
}

TEST_CASE("legend randomization option reads boolean and integer forms", "[archipelago]") {
    ArchipelagoClient client;
    client.markActive();
    CHECK(client.ingestSlotOptionForTest("legend_randomization", "true"));
    CHECK(client.legendRandomization());
    CHECK(client.ingestSlotOptionForTest("legend_randomization", "false"));
    CHECK_FALSE(client.legendRandomization());
    CHECK(client.ingestSlotOptionForTest("legend_randomization", "1"));
    CHECK(client.legendRandomization());
    CHECK(client.ingestSlotOptionForTest("legend_randomization", "0"));
    CHECK_FALSE(client.legendRandomization());
}

TEST_CASE("legend randomization option treats junk as off", "[archipelago]") {
    ArchipelagoClient client;
    client.markActive();
    CHECK(client.ingestSlotOptionForTest("legend_randomization", "1"));
    CHECK(client.ingestSlotOptionForTest("legend_randomization", R"("yes")"));
    CHECK_FALSE(client.legendRandomization());
}

TEST_CASE("chest randomization defaults off", "[archipelago][chest]") {
    ArchipelagoClient client;
    client.markActive();
    CHECK_FALSE(client.chestRandomization());
}

TEST_CASE("chest randomization option reads boolean and integer forms", "[archipelago][chest]") {
    ArchipelagoClient client;
    client.markActive();
    CHECK(client.ingestSlotOptionForTest("chest_randomization", "true"));
    CHECK(client.chestRandomization());
    CHECK(client.ingestSlotOptionForTest("chest_randomization", "false"));
    CHECK_FALSE(client.chestRandomization());
    CHECK(client.ingestSlotOptionForTest("chest_randomization", "1"));
    CHECK(client.chestRandomization());
    CHECK(client.ingestSlotOptionForTest("chest_randomization", "0"));
    CHECK_FALSE(client.chestRandomization());
}

TEST_CASE("chest randomization option treats junk as off", "[archipelago][chest]") {
    ArchipelagoClient client;
    client.markActive();
    CHECK(client.ingestSlotOptionForTest("chest_randomization", "1"));
    CHECK(client.ingestSlotOptionForTest("chest_randomization", R"("yes")"));
    CHECK_FALSE(client.chestRandomization());
}

TEST_CASE("a reconnect clears the chest toggle", "[archipelago][chest]") {
    ArchipelagoClient client;
    client.markActive();
    CHECK(client.ingestSlotOptionForTest("chest_randomization", "true"));
    CHECK(client.chestRandomization());
    ArchipelagoClient::ingestItemClearForTest(); // the start of the next connection
    CHECK_FALSE(client.chestRandomization());
}

TEST_CASE("barrel randomization defaults off", "[archipelago][barrel]") {
    ArchipelagoClient client;
    client.markActive();
    CHECK_FALSE(client.barrelRandomization());
}

TEST_CASE("barrel randomization option reads boolean and integer forms", "[archipelago][barrel]") {
    ArchipelagoClient client;
    client.markActive();
    CHECK(client.ingestSlotOptionForTest("barrel_randomization", "true"));
    CHECK(client.barrelRandomization());
    CHECK(client.ingestSlotOptionForTest("barrel_randomization", "false"));
    CHECK_FALSE(client.barrelRandomization());
    CHECK(client.ingestSlotOptionForTest("barrel_randomization", "1"));
    CHECK(client.barrelRandomization());
    CHECK(client.ingestSlotOptionForTest("barrel_randomization", "0"));
    CHECK_FALSE(client.barrelRandomization());
}

TEST_CASE("barrel randomization option treats junk as off", "[archipelago][barrel]") {
    ArchipelagoClient client;
    client.markActive();
    CHECK(client.ingestSlotOptionForTest("barrel_randomization", "1"));
    CHECK(client.ingestSlotOptionForTest("barrel_randomization", R"("yes")"));
    CHECK_FALSE(client.barrelRandomization());
}

TEST_CASE("a reconnect clears the barrel toggle", "[archipelago][barrel]") {
    ArchipelagoClient client;
    client.markActive();
    CHECK(client.ingestSlotOptionForTest("barrel_randomization", "true"));
    CHECK(client.barrelRandomization());
    ArchipelagoClient::ingestItemClearForTest(); // the start of the next connection
    CHECK_FALSE(client.barrelRandomization());
}

TEST_CASE("barrel locations are scoutable only when the toggle is on", "[archipelago][barrel]") {
    ArchipelagoClient client;
    client.markActive();
    ArchipelagoClient::ingestSlotOptionForTest("chest_randomization",
                                               "1"); // chest 1 is the control
    ArchipelagoClient::ingestValidLocationsForTest("[1, 29]");

    // Barrel off: 29 is excluded, the chest remains.
    CHECK(client.scoutableLocationIds() == std::set<int64_t>{1});

    // Barrel on: 29 joins the set.
    CHECK(client.ingestSlotOptionForTest("barrel_randomization", "1"));
    CHECK(client.scoutableLocationIds() == std::set<int64_t>{1, 29});
}

TEST_CASE("barrel locations not in valid list stay out of scouting", "[archipelago][barrel]") {
    ArchipelagoClient client;
    client.markActive();
    CHECK(client.ingestSlotOptionForTest("barrel_randomization", "1"));
    ArchipelagoClient::ingestSlotOptionForTest("chest_randomization",
                                               "1");       // chest 1 is the control
    ArchipelagoClient::ingestValidLocationsForTest("[1]"); // barrel 29 not listed
    CHECK(client.scoutableLocationIds() == std::set<int64_t>{1});
}

TEST_CASE("legend locations are scoutable only when randomized and valid", "[archipelago]") {
    ArchipelagoClient client;
    client.markActive();
    ArchipelagoClient::ingestSlotOptionForTest("chest_randomization",
                                               "1"); // chest 2 is the control
    // 1077 is the Cemetary legend (type 4); 2 is a chest.
    ArchipelagoClient::ingestValidLocationsForTest("[2, 1077]");

    // Legend off: 1077 is excluded, the chest remains.
    CHECK(client.scoutableLocationIds() == std::set<int64_t>{2});

    // Legend on: 1077 joins the set.
    CHECK(client.ingestSlotOptionForTest("legend_randomization", "1"));
    CHECK(client.scoutableLocationIds() == std::set<int64_t>{2, 1077});
}

TEST_CASE("legend locations not in valid list stay out of scouting", "[archipelago]") {
    ArchipelagoClient client;
    client.markActive();
    CHECK(client.ingestSlotOptionForTest("legend_randomization", "1"));
    ArchipelagoClient::ingestSlotOptionForTest("chest_randomization",
                                               "1");       // chest 2 is the control
    ArchipelagoClient::ingestValidLocationsForTest("[2]"); // legend 1077 not listed
    CHECK(client.scoutableLocationIds() == std::set<int64_t>{2});
}

TEST_CASE("requestChestLocationScouts does not scout while not connected even with valid ids",
          "[archipelago]") {
    ArchipelagoClient client;
    client.markActive();
    ArchipelagoClient::ingestValidLocationsForTest("[2]");
    CHECK_FALSE(client.requestChestLocationScouts());
}

TEST_CASE("shutdown clears the valid locations", "[archipelago]") {
    ArchipelagoClient client;
    client.markActive();
    ArchipelagoClient::ingestValidLocationsForTest("[2]");
    client.shutdown(); // never initialized: must not call into the library
    CHECK_FALSE(client.validLocationsReceived());
    CHECK(client.scoutableLocationIds().empty());
}

// --- reconnect --------------------------------------------------------------------------------

TEST_CASE("a (re)connection forgets valid locations and allows scouting again", "[archipelago]") {
    ArchipelagoClient client;
    client.markActive();
    ArchipelagoClient::ingestSlotOptionForTest("chest_randomization", "1");
    ArchipelagoClient::ingestValidLocationsForTest("[2]");
    client.markScoutsRequestedForTest(); // the previous connection already scouted
    client.cacheAssignmentForTest(2, "Apple");

    ArchipelagoClient::ingestItemClearForTest();

    CHECK_FALSE(client.scoutsRequestedForTest());
    CHECK_FALSE(client.validLocationsReceived());
    CHECK(client.scoutableLocationIds().empty());
    CHECK(client.assignedItemName(2) == "Apple"); // same seed: assignments are kept

    // The new connection's slot data arrives next and is used for the next scout. The item-clear
    // also reset the chest toggle, so the reconnect re-sends it alongside the valid locations.
    ArchipelagoClient::ingestSlotOptionForTest("chest_randomization", "1");
    ArchipelagoClient::ingestValidLocationsForTest("[2, 3]");
    CHECK(client.scoutableLocationIds() == std::set<int64_t>{2, 3});
}

TEST_CASE("item clear with no active client is ignored", "[archipelago]") {
    ArchipelagoClient client;
    client.markScoutsRequestedForTest();
    ArchipelagoClient::ingestItemClearForTest(); // no active client: must not crash or reset
    CHECK(client.scoutsRequestedForTest());
}

// --- location lookup ----------------------------------------------------------------------------

TEST_CASE("findLocation maps a level's chest instance to its location", "[archipelago]") {
    // "Town - Fields - Chest 2" is instance 31 of LEVELG1 (ArchipelagoLocations.inc).
    const auto* location = ArchipelagoClient::findLocation("LEVELG1", 31);
    REQUIRE(location != nullptr);
    CHECK(location->name == "Town - Fields - Chest 2");
    CHECK(location->archipelagoId == 2);
    CHECK(ArchipelagoClient::findLocation("levelg1", 31) == location); // case-insensitive
}

TEST_CASE("findLocation keeps instance ids apart by level", "[archipelago]") {
    // Instance 43 is Fields' chest 14 and Town's chest 1.
    const auto* fields = ArchipelagoClient::findLocation("LEVELG1", 43);
    const auto* town = ArchipelagoClient::findLocation("LEVELG2", 43);
    REQUIRE(fields != nullptr);
    REQUIRE(town != nullptr);
    CHECK(fields->name == "Town - Fields - Chest 14");
    CHECK(town->name == "Town - Town - Chest 1");
}

TEST_CASE("findLocation returns null for unknown instances and levels", "[archipelago]") {
    CHECK(ArchipelagoClient::findLocation("LEVELG1", 0) == nullptr);
    CHECK(ArchipelagoClient::findLocation("NOLEVEL", 31) == nullptr);
    CHECK(ArchipelagoClient::findLocation("", 31) == nullptr);
}

// --- runestone locations ---------------------------------------------------------------------

namespace {
std::vector<Applied> runRunestones(ArchipelagoClient& client, std::string_view level = "LEVELG1") {
    std::vector<Applied> calls;
    client.applyRunestoneOverrides(level, [&](int64_t instanceId, const ItemMapping& item) {
        calls.push_back({instanceId, item});
        return true;
    });
    return calls;
}

std::vector<Applied> runLegends(ArchipelagoClient& client, std::string_view level = "LEVELG3") {
    std::vector<Applied> calls;
    client.applyLegendOverrides(level, [&](int64_t instanceId, const ItemMapping& item) {
        calls.push_back({instanceId, item});
        return true;
    });
    return calls;
}

std::vector<Applied> runBarrels(ArchipelagoClient& client, std::string_view level = "LEVELG1") {
    std::vector<Applied> calls;
    client.applyBarrelOverrides(level, [&](int64_t instanceId, const ItemMapping& item) {
        calls.push_back({instanceId, item});
        return true;
    });
    return calls;
}

// Puts the client in Archipelago mode as the active session, owning slot kTestOwnSlot.
void startSeed(ArchipelagoClient& client) {
    client.markActive();
    client.setArchipelagoModeSelected(true);
    client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
}
} // namespace

TEST_CASE("chests stay vanilla while the chest toggle is off", "[archipelago][chest]") {
    ArchipelagoClient client;
    startSeed(client);
    ArchipelagoClient::ingestValidLocationsForTest("[1, 2]");
    client.cacheAssignmentForTest(1, "Apple");
    client.cacheAssignmentForTest(2, "Death");

    CHECK(runOverrides(client).empty());          // toggle off: nothing applied
    CHECK(client.scoutableLocationIds().empty()); // and nothing scouted

    CHECK(client.ingestSlotOptionForTest("chest_randomization", "1"));
    CHECK(runOverrides(client).size() == 2); // toggle on: both chests apply
    CHECK(client.scoutableLocationIds() == std::set<int64_t>{1, 2});
}

TEST_CASE("an on chest toggle still needs the location in the valid list", "[archipelago][chest]") {
    ArchipelagoClient client;
    startSeed(client);
    CHECK(client.ingestSlotOptionForTest("chest_randomization", "1"));
    ArchipelagoClient::ingestValidLocationsForTest("[1]"); // chest 2 not listed
    client.cacheAssignmentForTest(1, "Apple");
    client.cacheAssignmentForTest(2, "Death");

    const auto calls = runOverrides(client);
    REQUIRE(calls.size() == 1);       // only the listed chest applies
    CHECK(calls[0].instanceId == 30); // location 1 -> instance 30
    CHECK(client.scoutableLocationIds() == std::set<int64_t>{1});
}

TEST_CASE("scoutable ids include valid runestone locations", "[archipelago][runestone]") {
    ArchipelagoClient client;
    client.markActive();
    ArchipelagoClient::ingestSlotOptionForTest("chest_randomization",
                                               "1"); // chest 2 stays in the set
    // 62 and 1565 are runestones; 63 is a beat-level row and stays out.
    ArchipelagoClient::ingestValidLocationsForTest("[2, 62, 63, 1565]");
    CHECK(client.scoutableLocationIds() == std::set<int64_t>{2, 62, 1565});
}

TEST_CASE("a valid own-slot runestone assignment is applied to its instance",
          "[archipelago][runestone]") {
    ArchipelagoClient client;
    startSeed(client);
    ArchipelagoClient::ingestValidLocationsForTest("[62, 1565]");
    client.cacheAssignmentForTest(62, "Apple");
    client.cacheAssignmentForTest(1565, "Key"); // LEVELG4, not the level asked for

    const auto calls = runRunestones(client);
    REQUIRE(calls.size() == 1);
    CHECK(calls[0].instanceId == 466);
    CHECK(calls[0].item.recordName == "APPLE");
    CHECK(runRunestones(client, "levelg4").size() == 1); // level match ignores case
}

TEST_CASE("runestones stay vanilla unless the seed lists them", "[archipelago][runestone]") {
    ArchipelagoClient client;
    startSeed(client);
    client.cacheAssignmentForTest(62, "Apple");
    CHECK(runRunestones(client).empty()); // no valid-location data received

    ArchipelagoClient::ingestValidLocationsForTest("[2]"); // data, but not this runestone
    CHECK(runRunestones(client).empty());
    CHECK(client.assignedRecordNames("LEVELG1").empty());

    ArchipelagoClient::ingestValidLocationsForTest("not json");
    CHECK(runRunestones(client).empty());
}

TEST_CASE("runestones skip foreign, unknown and missing assignments", "[archipelago][runestone]") {
    ArchipelagoClient client;
    startSeed(client);
    ArchipelagoClient::ingestValidLocationsForTest("[62]");
    CHECK(runRunestones(client).empty()); // no assignment yet

    client.cacheAssignmentForTest(62, "Key", ArchipelagoClient::kTestOwnSlot + 1);
    CHECK(runRunestones(client).empty()); // another player's item

    client.cacheAssignmentForTest(62, "Not An Item");
    CHECK(runRunestones(client).empty());
}

TEST_CASE("runestone overrides are a no-op without the mode or an empty callback",
          "[archipelago][runestone]") {
    ArchipelagoClient client;
    client.markActive();
    client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
    ArchipelagoClient::ingestValidLocationsForTest("[62]");
    client.cacheAssignmentForTest(62, "Apple");
    CHECK(runRunestones(client).empty()); // mode not selected

    client.setArchipelagoModeSelected(true);
    CHECK_NOTHROW(client.applyRunestoneOverrides("LEVELG1", {}));
}

TEST_CASE("chest overrides ignore runestone assignments", "[archipelago][runestone]") {
    ArchipelagoClient client;
    startSeed(client);
    ArchipelagoClient::ingestValidLocationsForTest("[62]");
    client.cacheAssignmentForTest(62, "Apple");
    CHECK(runOverrides(client).empty());
}

TEST_CASE("assignedRecordNames also lists valid runestone records", "[archipelago][runestone]") {
    ArchipelagoClient client;
    startSeed(client);
    // Chests are now gated behind the toggle and the valid list, so enable chest randomization
    // and list chest 1 alongside runestone 62.
    ArchipelagoClient::ingestSlotOptionForTest("chest_randomization", "1");
    ArchipelagoClient::ingestValidLocationsForTest("[1,62]");
    client.cacheAssignmentForTest(1, "Apple"); // a chest, now gated by the toggle and valid list
    client.cacheAssignmentForTest(62, "Rune B1");
    const std::vector<std::string> expected{"APPLE", "RUNEB1"};
    CHECK(client.assignedRecordNames("LEVELG1") == expected);
}

TEST_CASE("legends stay vanilla unless randomized and listed", "[archipelago][legend]") {
    ArchipelagoClient client;
    startSeed(client);
    client.cacheAssignmentForTest(1077, "Apple");

    CHECK(runLegends(client).empty()); // not randomized, not listed

    ArchipelagoClient::ingestValidLocationsForTest("[1077]");
    CHECK(runLegends(client).empty()); // listed but randomization off

    ArchipelagoClient::ingestValidLocationsForTest("[2]");
    CHECK(client.ingestSlotOptionForTest("legend_randomization", "1"));
    CHECK(runLegends(client).empty()); // randomized but not listed
}

TEST_CASE("legends are replaced when randomized and listed", "[archipelago][legend]") {
    ArchipelagoClient client;
    startSeed(client);
    CHECK(client.ingestSlotOptionForTest("legend_randomization", "1"));
    ArchipelagoClient::ingestValidLocationsForTest("[1077]");
    client.cacheAssignmentForTest(1077, "Apple");

    const auto calls = runLegends(client);
    REQUIRE(calls.size() == 1);
    CHECK(calls[0].instanceId == 441); // the Cemetary legend's ItemInstance id
    CHECK(calls[0].item.recordName == "APPLE");
    CHECK(runLegends(client, "levelg3").size() == 1); // level match ignores case
}

TEST_CASE("assignedRecordNames lists valid legend records when randomized",
          "[archipelago][legend]") {
    ArchipelagoClient client;
    startSeed(client);
    CHECK(client.ingestSlotOptionForTest("legend_randomization", "1"));
    ArchipelagoClient::ingestValidLocationsForTest("[1077]");
    client.cacheAssignmentForTest(1077, "Apple");
    const std::vector<std::string> expected{"APPLE"};
    CHECK(client.assignedRecordNames("LEVELG3") == expected);
}

TEST_CASE("barrels stay vanilla unless randomized and listed", "[archipelago][barrel]") {
    ArchipelagoClient client;
    startSeed(client);
    client.cacheAssignmentForTest(29, "Apple");

    CHECK(runBarrels(client).empty()); // not randomized, not listed

    ArchipelagoClient::ingestValidLocationsForTest("[29]");
    CHECK(runBarrels(client).empty()); // listed but randomization off

    ArchipelagoClient::ingestValidLocationsForTest("[2]");
    CHECK(client.ingestSlotOptionForTest("barrel_randomization", "1"));
    CHECK(runBarrels(client).empty()); // randomized but not listed
}

TEST_CASE("barrels are resolved when randomized and listed", "[archipelago][barrel]") {
    ArchipelagoClient client;
    startSeed(client);
    CHECK(client.ingestSlotOptionForTest("barrel_randomization", "1"));
    ArchipelagoClient::ingestValidLocationsForTest("[29]");
    client.cacheAssignmentForTest(29, "Apple");

    const auto calls = runBarrels(client);
    REQUIRE(calls.size() == 1);
    CHECK(calls[0].instanceId == 14); // Barrel 1's localGameInstanceId
    CHECK(calls[0].item.recordName == "APPLE");
    CHECK(runBarrels(client, "levelg1").size() == 1); // level match ignores case
}

TEST_CASE("barrels skip foreign, unknown and missing assignments", "[archipelago][barrel]") {
    ArchipelagoClient client;
    startSeed(client);
    CHECK(client.ingestSlotOptionForTest("barrel_randomization", "1"));
    ArchipelagoClient::ingestValidLocationsForTest("[29]");
    CHECK(runBarrels(client).empty()); // no assignment yet

    client.cacheAssignmentForTest(29, "Key", ArchipelagoClient::kTestOwnSlot + 1);
    CHECK(runBarrels(client).empty()); // another player's item

    client.cacheAssignmentForTest(29, "Not An Item");
    CHECK(runBarrels(client).empty());
}

TEST_CASE("assignedRecordNames lists valid barrel records when randomized",
          "[archipelago][barrel]") {
    ArchipelagoClient client;
    startSeed(client);
    CHECK(client.ingestSlotOptionForTest("barrel_randomization", "1"));
    ArchipelagoClient::ingestValidLocationsForTest("[29]");
    client.cacheAssignmentForTest(29, "Apple");
    const std::vector<std::string> expected{"APPLE"};
    CHECK(client.assignedRecordNames("LEVELG1") == expected);
}

TEST_CASE("assignedRecordNames omits barrels when the toggle is off", "[archipelago][barrel]") {
    ArchipelagoClient client;
    startSeed(client);
    ArchipelagoClient::ingestValidLocationsForTest("[29]");
    client.cacheAssignmentForTest(29, "Apple");
    CHECK(client.assignedRecordNames("LEVELG1").empty()); // barrel toggle off
}
