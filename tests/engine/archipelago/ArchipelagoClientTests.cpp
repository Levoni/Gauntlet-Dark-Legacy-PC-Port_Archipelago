#include <catch2/catch_test_macros.hpp>

#include <Archipelago.h>
#include <algorithm>
#include <cstdint>
#include <set>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "engine/archipelago/ArchipelagoClient.h"
#include "engine/assets/WorldLayout.h"

using gdl::ItemInfo;
using gdl::archipelago::ArchipelagoClient;
using gdl::archipelago::ItemMapping;

namespace {
// Subtypes WorldLayout.h does not name; values match the retail world.json powerup subtypes.
constexpr int32_t kSubKey = 2;
constexpr int32_t kSubTimeBomb = 44;
constexpr int32_t kPlacedEnemySub = 0;
constexpr std::size_t kExpectedItemCount = 72;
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
    client.updateDebugInfo(); // must not touch APCpp or crash
    client.updateDebugInfo();
    CHECK_FALSE(client.isInitialized());
    CHECK(client.assignedItemName(1) == "Apple");
}

TEST_CASE("destroying a non-active client leaves current() unchanged", "[archipelago]") {
    ArchipelagoClient active;
    active.markActive();
    {
        ArchipelagoClient other;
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

TEST_CASE("item table has the expected number of entries", "[archipelago]") {
    CHECK(ArchipelagoClient::getAllItemMappings().size() == kExpectedItemCount);
}

TEST_CASE("unknown item names have no mapping", "[archipelago]") {
    CHECK(ArchipelagoClient::getItemMapping("Not An Item") == nullptr);
    CHECK(ArchipelagoClient::getItemMapping("") == nullptr);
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

    AP_NetworkItem first{};
    first.item = 1010;
    first.location = 3;
    first.itemName = "Apple";
    AP_NetworkItem second{};
    second.item = 1008;
    second.location = 4;
    second.itemName = "Key";
    ArchipelagoClient::ingestLocationInfoForTest({first, second});

    CHECK(client.assignedItemName(3) == "Apple");
    CHECK(client.assignedItemName(4) == "Key");
    CHECK(client.assignedItemName(5).empty());
}

TEST_CASE("location info with no active client is ignored", "[archipelago]") {
    AP_NetworkItem item{};
    item.location = 3;
    item.itemName = "Apple";
    ArchipelagoClient::ingestLocationInfoForTest({item}); // must not crash
    ArchipelagoClient client;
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
    client.shutdown(); // never initialized: must not call into APCpp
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
    std::vector<AP_NetworkItem> items;
    for (int i = 0; i < kCount; ++i) {
        AP_NetworkItem item{};
        item.location = i + 1;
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
    client.setArchipelagoModeSelected(true);
    client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
    client.cacheAssignmentForTest(1, "Apple");
    client.cacheAssignmentForTest(2, "Death");

    auto calls = runOverrides(client);
    REQUIRE(calls.size() == 2);
    std::ranges::sort(calls, {}, &Applied::instanceId);
    CHECK(calls[0].instanceId == 31);
    CHECK(calls[0].item.recordName == "APPLE");
    CHECK(calls[0].item.gameItemType == 1);
    CHECK(calls[1].instanceId == 34);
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
    client.setArchipelagoModeSelected(true);
    client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
    client.cacheAssignmentForTest(1, "Apple");
    CHECK(runOverrides(client, true, "levelg1").size() == 1);
    CHECK(runOverrides(client, true, "LevelG1").size() == 1);
}

TEST_CASE("assignedRecordNames lists own-slot mapped records once, sorted", "[archipelago]") {
    ArchipelagoClient client;
    client.setArchipelagoModeSelected(true);
    client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
    client.cacheAssignmentForTest(1, "Rune B1");
    client.cacheAssignmentForTest(2, "Apple");
    client.cacheAssignmentForTest(3, "Apple");
    client.cacheAssignmentForTest(4, "Key", ArchipelagoClient::kTestOwnSlot + 1); // other player
    client.cacheAssignmentForTest(5, "Not An Item");                              // unknown name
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
    client.setArchipelagoModeSelected(true);
    client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
    client.cacheAssignmentForTest(1, "Apple");
    client.cacheAssignmentForTest(2, "Gold");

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
    AP_NetworkItem item{};
    item.location = 5;
    item.itemName = "Key";
    item.player = kPlayer;
    ArchipelagoClient::ingestLocationInfoForTest({item});

    const auto stored = client.assignment(5);
    REQUIRE(stored.has_value());
    CHECK(stored->itemName == "Key");
    CHECK(stored->player == kPlayer);
    CHECK_FALSE(client.assignment(6).has_value());
}
