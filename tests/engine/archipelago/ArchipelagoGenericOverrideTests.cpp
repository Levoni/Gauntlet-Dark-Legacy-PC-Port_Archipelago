#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "engine/archipelago/ArchipelagoClient.h"
#include "engine/archipelago/ProgressionItems.h"

namespace {

using namespace gdl::archipelago;

constexpr int kOther = ArchipelagoClient::kTestOwnSlot + 1;
constexpr const char* kLevelUnlock = "Battlefield - Citadel Unlock"; // item id 1152

struct Call {
    int64_t instanceId;
    ItemMapping item;
};
using Collect = std::function<bool(int64_t, const ItemMapping&)>;

struct Seed {
    ArchipelagoClient client;
    Seed() {
        ArchipelagoClient::resetSessionForTest();
        client.markActive();
        client.setArchipelagoModeSelected(true);
        client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
    }
    ~Seed() { ArchipelagoClient::resetSessionForTest(); }
    Seed(const Seed&) = delete;
    Seed& operator=(const Seed&) = delete;

    static void listed(std::string_view ids) {
        ArchipelagoClient::ingestValidLocationsForTest(std::string{ids});
    }
    static void toggle(std::string_view key) {
        ArchipelagoClient::ingestSlotOptionForTest(key, "true");
    }

    std::vector<Call> generic(int32_t type, std::string_view level = "LEVELG1") {
        std::vector<Call> calls;
        const Collect collect = [&](int64_t id, const ItemMapping& item) {
            calls.push_back({id, item});
            return true;
        };
        client.applyGenericOverrides(level, type, collect);
        return calls;
    }
    std::vector<Call> runestones(std::string_view level = "LEVELG1") {
        std::vector<Call> calls;
        client.applyRunestoneOverrides(level, [&](int64_t id, const ItemMapping& item) {
            calls.push_back({id, item});
            return true;
        });
        return calls;
    }
};

TEST_CASE("another player's item is visited by the generic pass only",
          "[archipelago][generic-item]") {
    Seed s;
    Seed::listed("[62]");
    s.client.cacheAssignmentForTest(62, "Key", kOther);
    CHECK(s.runestones().empty()); // unchanged: another player's item keeps the vanilla contents
    const auto calls = s.generic(kLocationTypeRunestone);
    REQUIRE(calls.size() == 1);
    CHECK(calls[0].instanceId == 466);
    CHECK(calls[0].item.recordName == "ARCHIPELAGO");
    CHECK(calls[0].item.name == "Archipelago Item");
    CHECK(calls[0].item.gameItemType == 1);
    CHECK(calls[0].item.gameItemSubId == 17);
}

TEST_CASE("an own item with an in-game equivalent is not visited by the generic pass",
          "[archipelago][generic-item]") {
    Seed s;
    Seed::listed("[62]");
    s.client.cacheAssignmentForTest(62, "Apple");
    CHECK(s.runestones().size() == 1);
    CHECK(s.generic(kLocationTypeRunestone).empty());
}

TEST_CASE(
    "an own level unlock keeps its mapping in the old pass and is visited by the generic pass",
    "[archipelago][generic-item]") {
    Seed s;
    Seed::listed("[62]");
    s.client.cacheAssignmentForTest(62, kLevelUnlock);
    const auto old = s.runestones();
    REQUIRE(old.size() == 1);
    CHECK(old[0].item.recordName == "APPLE"); // the mapping is unchanged; the level skips it
    CHECK(isFlagItem(old[0].item.archipelagoId));
    CHECK(s.generic(kLocationTypeRunestone).size() == 1);
}

TEST_CASE("every shard, realm unlock and level unlock item is visited by the generic pass",
          "[archipelago][generic-item]") {
    Seed s;
    Seed::listed("[62]");
    for (const ProgressionItem& item : progressionItems()) {
        CAPTURE(item.name);
        s.client.cacheAssignmentForTest(62, item.name);
        CHECK(s.generic(kLocationTypeRunestone).size() == 1);
    }
}

TEST_CASE("an own item the game does not know stays out of both passes",
          "[archipelago][generic-item]") {
    Seed s;
    Seed::listed("[62]");
    s.client.cacheAssignmentForTest(62, "Not An Item");
    CHECK(s.runestones().empty());
    CHECK(s.generic(kLocationTypeRunestone).empty());
}

TEST_CASE("another player's item with any name is visited", "[archipelago][generic-item]") {
    Seed s;
    Seed::listed("[62]");
    s.client.cacheAssignmentForTest(62, "Not An Item", kOther);
    CHECK(s.generic(kLocationTypeRunestone).size() == 1);
}

TEST_CASE("the generic pass follows the same gates as the old passes",
          "[archipelago][generic-item]") {
    struct Row {
        int32_t type;
        int64_t location;
        int64_t instance;
        const char* level;
        std::string_view toggle; // empty: the type has no toggle
    };
    const auto rows = std::to_array<Row>({
        {kLocationTypeChest, 1, 30, "LEVELG1", ArchipelagoClient::kChestRandomizationKey},
        {kLocationTypeBarrel, 29, 14, "LEVELG1", ArchipelagoClient::kBarrelRandomizationKey},
        {kLocationTypeRunestone, 62, 466, "LEVELG1", {}},
        {kLocationTypeGargoyleKey, 64, 465, "LEVELG1",
         ArchipelagoClient::kGargoyleKeyRandomizationKey},
        {kLocationTypeLegend, 1077, 441, "LEVELG3", ArchipelagoClient::kLegendRandomizationKey},
    });
    for (const Row& row : rows) {
        CAPTURE(row.type, row.location);
        const std::string ids = "[" + std::to_string(row.location) + "]";
        {
            Seed s; // toggled on and listed: visited
            if (!row.toggle.empty()) {
                Seed::toggle(row.toggle);
            }
            Seed::listed(ids);
            s.client.cacheAssignmentForTest(row.location, "Key", kOther);
            const auto calls = s.generic(row.type, row.level);
            REQUIRE(calls.size() == 1);
            CHECK(calls[0].instanceId == row.instance);
        }
        if (!row.toggle.empty()) {
            Seed s; // toggled off: not visited
            Seed::listed(ids);
            s.client.cacheAssignmentForTest(row.location, "Key", kOther);
            CHECK(s.generic(row.type, row.level).empty());
        }
        {
            Seed s; // not in the seed: not visited
            if (!row.toggle.empty()) {
                Seed::toggle(row.toggle);
            }
            Seed::listed("[99999]");
            s.client.cacheAssignmentForTest(row.location, "Key", kOther);
            CHECK(s.generic(row.type, row.level).empty());
        }
        {
            Seed s; // another level: not visited
            if (!row.toggle.empty()) {
                Seed::toggle(row.toggle);
            }
            Seed::listed(ids);
            s.client.cacheAssignmentForTest(row.location, "Key", kOther);
            CHECK(s.generic(row.type, "LEVELD3").empty());
        }
    }
}

TEST_CASE("without a known slot or the mode the generic pass visits nothing",
          "[archipelago][generic-item]") {
    {
        Seed s;
        Seed::listed("[62]");
        s.client.cacheAssignmentForTest(62, "Key", kOther);
        s.client.setOwnSlotForTest(-1);
        CHECK(s.generic(kLocationTypeRunestone).empty());
    }
    {
        Seed s;
        Seed::listed("[62]");
        s.client.cacheAssignmentForTest(62, "Key", kOther);
        s.client.setArchipelagoModeSelected(false);
        CHECK(s.generic(kLocationTypeRunestone).empty());
    }
}

TEST_CASE("a callback that declines is tolerated", "[archipelago][generic-item]") {
    Seed s;
    Seed::listed("[62]");
    s.client.cacheAssignmentForTest(62, "Key", kOther);
    const Collect decline = [](int64_t, const ItemMapping&) { return false; };
    CHECK_NOTHROW(s.client.applyGenericOverrides("LEVELG1", kLocationTypeRunestone, decline));
    CHECK_NOTHROW(s.client.applyGenericOverrides("LEVELG1", kLocationTypeRunestone, {}));
}

TEST_CASE("hasGenericItems tells which levels need the model", "[archipelago][generic-item]") {
    Seed s;
    Seed::listed("[62]");
    CHECK_FALSE(s.client.hasGenericItems("LEVELG1")); // nothing assigned yet
    s.client.cacheAssignmentForTest(62, "Key", kOther);
    CHECK(s.client.hasGenericItems("LEVELG1"));
    CHECK(s.client.hasGenericItems("levelg1")); // the level match ignores case
    CHECK_FALSE(s.client.hasGenericItems("LEVELD3"));
    CHECK_FALSE(s.client.hasGenericItems(""));
    s.client.cacheAssignmentForTest(62, "Apple");
    CHECK_FALSE(s.client.hasGenericItems("LEVELG1"));
}

TEST_CASE("the generic stand-in is in no mapping table", "[archipelago][generic-item]") {
    const ItemMapping& mapping = ArchipelagoClient::genericItemMapping();
    CHECK(mapping.archipelagoId == 0);
    CHECK(ArchipelagoClient::findItemMappingById(0) == nullptr);
    CHECK(ArchipelagoClient::getItemMapping("Archipelago Item") == nullptr);
    CHECK(&mapping == &ArchipelagoClient::genericItemMapping());
}

} // namespace

TEST_CASE("event-only location types are never visited by the generic pass",
          "[archipelago][generic-item]") {
    using namespace gdl::archipelago;
    ArchipelagoClient::resetSessionForTest();
    ArchipelagoClient client;
    client.markActive();
    client.setArchipelagoModeSelected(true);
    client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
    ArchipelagoClient::ingestValidLocationsForTest("[63]");
    client.cacheAssignmentForTest(63, "Key", ArchipelagoClient::kTestOwnSlot + 1); // Beat Level
    int calls = 0;
    client.applyGenericOverrides("LEVELG1", kLocationTypeBeatLevel,
                                 [&](int64_t, const ItemMapping&) { return ++calls > 0; });
    CHECK(calls == 0);
    CHECK_FALSE(client.hasGenericItems("LEVELG1"));
    ArchipelagoClient::resetSessionForTest();
}
