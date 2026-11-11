#include <cstdint>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "engine/archipelago/ArchipelagoClient.h"

#include "game/level/ArchipelagoLocationChecks.h"
#include "game/level/Breakables.h"
#include "game/level/Chests.h"

// A floor location needs no game data here: the report is driven directly, with an Apple the
// seed put at "Town - Fields - Runestone" (location 62, layout instance 466 of LEVELG1).
namespace {

using namespace gdl;
using namespace gdl::game;
using gdl::archipelago::ArchipelagoClient;

constexpr int64_t kRunestoneLocation = 62;
constexpr int64_t kRunestoneInstance = 466;
constexpr int64_t kAppleItem = 1010;

struct Session {
    ArchipelagoClient client;
    std::vector<int64_t> sent;
    Chests chests;
    Breakables barrels;

    Session() {
        ArchipelagoClient::resetSessionForTest();
        client.markActive();
        client.setArchipelagoModeSelected(true);
        client.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready);
        client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
        ArchipelagoClient::ingestItemClearForTest();
        client.bindCheckedSession("seed", 1);
        client.loadReceivedLedger("");
        ArchipelagoClient::ingestValidLocationsForTest("[62]");
        client.cacheAssignmentForTest(kRunestoneLocation, "Apple");
        client.setSendObserverForTest([this](int64_t id) { sent.push_back(id); });
    }
    ~Session() { ArchipelagoClient::resetSessionForTest(); }
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;

    std::vector<int64_t> pending() {
        client.pumpReceipts();
        std::vector<int64_t> ids;
        for (const auto& item : client.takePendingItems()) {
            ids.push_back(item.itemId);
        }
        return ids;
    }
};

TEST_CASE("a floor pickup that handed over its item swallows the server's echo",
          "[archipelago][taken-pickup][no-effect][receipts]") {
    Session s;
    checkTakenPickupLocation("LEVELG1", s.chests, s.barrels, 0, kRunestoneInstance);
    CHECK(s.sent == std::vector<int64_t>{kRunestoneLocation});
    ArchipelagoClient::ingestItemReceivedForTest(kAppleItem);
    CHECK(s.pending().empty());
}

TEST_CASE("a floor pickup that granted nothing reports and leaves the echo to arrive",
          "[archipelago][taken-pickup][no-effect][receipts]") {
    Session s;
    checkTakenPickupLocation("LEVELG1", s.chests, s.barrels, 0, kRunestoneInstance,
                             /*granted=*/false);
    CHECK(s.sent == std::vector<int64_t>{kRunestoneLocation});
    ArchipelagoClient::ingestItemReceivedForTest(kAppleItem);
    CHECK(s.pending() == std::vector<int64_t>{kAppleItem});
}

TEST_CASE("an ungranted pickup is still reported only once",
          "[archipelago][taken-pickup][no-effect]") {
    Session s;
    checkTakenPickupLocation("LEVELG1", s.chests, s.barrels, 0, kRunestoneInstance, false);
    checkTakenPickupLocation("LEVELG1", s.chests, s.barrels, 0, kRunestoneInstance, false);
    CHECK(s.sent == std::vector<int64_t>{kRunestoneLocation});
}

} // namespace
