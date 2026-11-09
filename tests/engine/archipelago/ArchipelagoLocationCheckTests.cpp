#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "engine/archipelago/ArchipelagoClient.h"
#include "engine/archipelago/ProgressionItems.h"

#include "game/level/ArchipelagoLocationChecks.h"

using namespace gdl::archipelago;

TEST_CASE("shardLocationId maps tower order to the mirror-shard block", "[archipelago][shard]") {
    REQUIRE(shardLocationId(1) == 25508);  // Town
    REQUIRE(shardLocationId(10) == 25517); // Underworld
    REQUIRE(shardLocationId(5) == 25512);  // Forest
    REQUIRE(shardLocationId(0) == 0);      // out of range
    REQUIRE(shardLocationId(11) == 0);     // out of range
}

TEST_CASE("checkLocation sends once for a valid location and dedupes", "[archipelago][check]") {
    ArchipelagoClient::resetSessionForTest();
    ArchipelagoClient client;
    client.markActive();
    client.setArchipelagoModeSelected(true);
    client.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready);
    client.ingestValidLocationsForTest(R"([1,2,25508])");

    std::vector<int64_t> sent;
    client.setSendObserverForTest([&](int64_t id) { sent.push_back(id); });

    client.checkLocation(1);    // valid: sends
    client.checkLocation(1);    // dedup: no second send
    client.checkLocation(9999); // not valid: no send

    REQUIRE(sent == std::vector<int64_t>{1});
}

TEST_CASE("checkLocation does nothing when mode is off", "[archipelago][check]") {
    ArchipelagoClient::resetSessionForTest();
    ArchipelagoClient client;
    client.markActive();
    client.setArchipelagoModeSelected(false);
    client.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready);
    client.ingestValidLocationsForTest(R"([1])");
    std::vector<int64_t> sent;
    client.setSendObserverForTest([&](int64_t id) { sent.push_back(id); });
    client.checkLocation(1);
    REQUIRE(sent.empty());
}

TEST_CASE("checkLocation does nothing when not authenticated", "[archipelago][check]") {
    ArchipelagoClient::resetSessionForTest();
    ArchipelagoClient client;
    client.markActive();
    client.setArchipelagoModeSelected(true);
    client.setConnectStateForTest(ArchipelagoClient::ConnectState::Connecting);
    client.ingestValidLocationsForTest(R"([1])");
    std::vector<int64_t> sent;
    client.setSendObserverForTest([&](int64_t id) { sent.push_back(id); });
    client.checkLocation(1);
    REQUIRE(sent.empty());
}

TEST_CASE("checkLocation dedupe persists across a reload of the set", "[archipelago][check]") {
    ArchipelagoClient::resetSessionForTest();
    ArchipelagoClient a;
    a.markActive();
    a.setArchipelagoModeSelected(true);
    a.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready);
    a.ingestValidLocationsForTest(R"([1])");
    a.bindCheckedSession("seed-abc", 2);
    std::vector<int64_t> sentA;
    a.setSendObserverForTest([&](int64_t id) { sentA.push_back(id); });
    a.checkLocation(1);
    REQUIRE(sentA == std::vector<int64_t>{1});
    const std::string saved = a.checkedLocationsJson();

    ArchipelagoClient::resetSessionForTest();
    ArchipelagoClient b;
    b.markActive();
    b.setArchipelagoModeSelected(true);
    b.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready);
    b.ingestValidLocationsForTest(R"([1])");
    b.bindCheckedSession("seed-abc", 2);
    REQUIRE(b.loadCheckedLocations(saved));
    std::vector<int64_t> sentB;
    b.setSendObserverForTest([&](int64_t id) { sentB.push_back(id); });
    b.checkLocation(1); // already checked in the restored set
    REQUIRE(sentB.empty());
}

TEST_CASE("notifyCrystalTypeComplete sends the crystal location", "[archipelago][check]") {
    ArchipelagoClient::resetSessionForTest();
    ArchipelagoClient client;
    client.markActive();
    client.setArchipelagoModeSelected(true);
    client.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready);
    client.ingestValidLocationsForTest(R"([25501])"); // gate 2
    std::vector<int64_t> sent;
    client.setSendObserverForTest([&](int64_t id) { sent.push_back(id); });
    ArchipelagoClient::notifyCrystalTypeComplete(2); // crystalLocationId(2) == 25501
    REQUIRE(sent == std::vector<int64_t>{25501});
}

TEST_CASE("notifyLevelBeaten sends the beat-level location", "[archipelago][check]") {
    ArchipelagoClient::resetSessionForTest();
    ArchipelagoClient client;
    client.markActive();
    client.setArchipelagoModeSelected(true);
    client.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready);
    client.ingestValidLocationsForTest(R"([63])"); // Town - Fields beat-level id (realm 7, index 0)
    std::vector<int64_t> sent;
    client.setSendObserverForTest([&](int64_t id) { sent.push_back(id); });
    ArchipelagoClient::notifyLevelBeaten(7, 0);
    REQUIRE(sent == std::vector<int64_t>{63});
}

TEST_CASE("notifyShardEarned sends the mirror-shard location when shard randomization is on",
          "[archipelago][check]") {
    ArchipelagoClient::resetSessionForTest();
    ArchipelagoClient client;
    client.markActive();
    client.setArchipelagoModeSelected(true);
    client.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready);
    client.ingestValidLocationsForTest(R"([25508])"); // order 1 == Town
    ArchipelagoClient::ingestSlotOptionForTest(ArchipelagoClient::kShardRandomizationKey, "true");
    std::vector<int64_t> sent;
    client.setSendObserverForTest([&](int64_t id) { sent.push_back(id); });
    ArchipelagoClient::notifyShardEarned(1);
    REQUIRE(sent == std::vector<int64_t>{25508});
}

TEST_CASE("notifyShardEarned does nothing when shard randomization is off",
          "[archipelago][check]") {
    ArchipelagoClient::resetSessionForTest();
    ArchipelagoClient client;
    client.markActive();
    client.setArchipelagoModeSelected(true);
    client.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready);
    client.ingestValidLocationsForTest(R"([25508])");
    // shard randomization left OFF
    std::vector<int64_t> sent;
    client.setSendObserverForTest([&](int64_t id) { sent.push_back(id); });
    ArchipelagoClient::notifyShardEarned(1);
    REQUIRE(sent.empty());
}

TEST_CASE("checkLevelLocation sends a chest location when chest randomization is on",
          "[archipelago][check]") {
    ArchipelagoClient::resetSessionForTest();
    ArchipelagoClient client;
    client.markActive();
    client.setArchipelagoModeSelected(true);
    client.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready);
    client.ingestValidLocationsForTest(R"([1])"); // Town-Fields Chest 1
    ArchipelagoClient::ingestSlotOptionForTest(ArchipelagoClient::kChestRandomizationKey, "true");
    std::vector<int64_t> sent;
    client.setSendObserverForTest([&](int64_t id) { sent.push_back(id); });

    gdl::game::checkLevelLocation("LEVELG1", /*instanceId=*/30); // -> archipelagoId 1
    REQUIRE(sent == std::vector<int64_t>{1});
}

TEST_CASE("checkLevelLocation does not send a chest location when chest randomization is off",
          "[archipelago][check]") {
    ArchipelagoClient::resetSessionForTest();
    ArchipelagoClient client;
    client.markActive();
    client.setArchipelagoModeSelected(true);
    client.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready);
    client.ingestValidLocationsForTest(R"([1])");
    // chest_randomization left OFF
    std::vector<int64_t> sent;
    client.setSendObserverForTest([&](int64_t id) { sent.push_back(id); });
    gdl::game::checkLevelLocation("LEVELG1", 30);
    REQUIRE(sent.empty());
}

TEST_CASE("checkLevelLocation sends each of the 13 runestone locations",
          "[archipelago][location-check][runestone]") {
    struct Row {
        const char* level;
        int64_t instance;
        int64_t id;
    };
    const auto row =
        GENERATE(Row{"LEVELG1", 466, 62}, Row{"LEVELG4", 453, 1565}, Row{"LEVELB1", 97, 2520},
                 Row{"LEVELA3", 251, 7050}, Row{"LEVELK3", 475, 9090}, Row{"LEVELK1", 192, 10129},
                 Row{"LEVELD2", 347, 11571}, Row{"LEVELC1", 429, 13574}, Row{"LEVELI2", 505, 16604},
                 Row{"LEVELI3", 596, 17095}, Row{"LEVELJ6", 609, 20116}, Row{"LEVELJ4", 439, 20566},
                 Row{"LEVELH3", 545, 24588});
    CAPTURE(row.level, row.instance, row.id);

    ArchipelagoClient::resetSessionForTest();
    ArchipelagoClient client;
    client.markActive();
    client.setArchipelagoModeSelected(true);
    client.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready);
    ArchipelagoClient::ingestValidLocationsForTest("[" + std::to_string(row.id) + "]");
    std::vector<int64_t> sent;
    client.setSendObserverForTest([&](int64_t id) { sent.push_back(id); });

    gdl::game::checkLevelLocation(row.level, row.instance);
    CHECK(sent == std::vector<int64_t>{row.id});
    gdl::game::checkLevelLocation(row.level, row.instance); // once only
    CHECK(sent == std::vector<int64_t>{row.id});
    ArchipelagoClient::resetSessionForTest();
}

TEST_CASE("notifyBossDefeated reports the goal for the Lich when connected",
          "[archipelago][check][goal]") {
    ArchipelagoClient::resetSessionForTest();
    ArchipelagoClient client;
    client.markActive();
    client.setArchipelagoModeSelected(true);
    client.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready);
    int reports = 0;
    client.setGoalObserverForTest([&] { ++reports; });

    const auto result = ArchipelagoClient::notifyBossDefeated(41); // the Lich
    CHECK(result.has_value());
    CHECK(reports == 1);
    client.setGoalObserverForTest({});
}

TEST_CASE("notifyBossDefeated does nothing for a non-goal boss", "[archipelago][check][goal]") {
    ArchipelagoClient::resetSessionForTest();
    ArchipelagoClient client;
    client.markActive();
    client.setArchipelagoModeSelected(true);
    client.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready);
    int reports = 0;
    client.setGoalObserverForTest([&] { ++reports; });

    CHECK_FALSE(ArchipelagoClient::notifyBossDefeated(35).has_value()); // the Dragon
    CHECK_FALSE(ArchipelagoClient::notifyBossDefeated(42).has_value()); // the Temple's boss
    CHECK(reports == 0);
    client.setGoalObserverForTest({});
}

TEST_CASE("notifyBossDefeated does nothing when mode is off", "[archipelago][check][goal]") {
    ArchipelagoClient::resetSessionForTest();
    ArchipelagoClient client;
    client.markActive();
    client.setArchipelagoModeSelected(false);
    client.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready);
    int reports = 0;
    client.setGoalObserverForTest([&] { ++reports; });
    CHECK_FALSE(ArchipelagoClient::notifyBossDefeated(41).has_value());
    CHECK(reports == 0);
    client.setGoalObserverForTest({});
}

TEST_CASE("notifyBossDefeated does nothing when there is no active client",
          "[archipelago][check][goal]") {
    ArchipelagoClient::resetSessionForTest(); // leaves no active client
    CHECK_FALSE(ArchipelagoClient::notifyBossDefeated(41).has_value());
}

TEST_CASE("notifyBossDefeated does not consume the guard when not connected",
          "[archipelago][check][goal]") {
    ArchipelagoClient::resetSessionForTest();
    ArchipelagoClient client;
    client.markActive();
    client.setArchipelagoModeSelected(true);
    int reports = 0;
    client.setGoalObserverForTest([&] { ++reports; });

    client.setConnectStateForTest(ArchipelagoClient::ConnectState::Connecting); // not connected
    CHECK_FALSE(ArchipelagoClient::notifyBossDefeated(41).has_value());
    CHECK(reports == 0);

    client.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready); // now connected
    CHECK(ArchipelagoClient::notifyBossDefeated(41).has_value());
    CHECK(reports == 1);
    client.setGoalObserverForTest({});
}

TEST_CASE("notifyBossDefeated reports at most once per session", "[archipelago][check][goal]") {
    ArchipelagoClient::resetSessionForTest();
    ArchipelagoClient client;
    client.markActive();
    client.setArchipelagoModeSelected(true);
    client.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready);
    int reports = 0;
    client.setGoalObserverForTest([&] { ++reports; });

    CHECK(ArchipelagoClient::notifyBossDefeated(41).has_value());
    CHECK_FALSE(ArchipelagoClient::notifyBossDefeated(41).has_value()); // suppressed
    CHECK(reports == 1);
    client.setGoalObserverForTest({});
}

TEST_CASE("notifyBossDefeated re-arms after a reconnect", "[archipelago][check][goal]") {
    ArchipelagoClient::resetSessionForTest();
    ArchipelagoClient client;
    client.markActive();
    client.setArchipelagoModeSelected(true);
    client.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready);
    int reports = 0;
    client.setGoalObserverForTest([&] { ++reports; });

    CHECK(ArchipelagoClient::notifyBossDefeated(41).has_value());
    ArchipelagoClient::ingestItemClearForTest(); // simulate a (re)connection
    CHECK(ArchipelagoClient::notifyBossDefeated(41).has_value());
    CHECK(reports == 2);
    client.setGoalObserverForTest({});
}
