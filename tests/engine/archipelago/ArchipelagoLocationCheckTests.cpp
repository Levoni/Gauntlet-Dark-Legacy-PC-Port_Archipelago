#include <optional>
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
    ArchipelagoClient::ingestValidLocationsForTest(R"([1,2,25508])");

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
    ArchipelagoClient::ingestValidLocationsForTest(R"([1])");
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
    ArchipelagoClient::ingestValidLocationsForTest(R"([1])");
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
    ArchipelagoClient::ingestValidLocationsForTest(R"([1])");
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
    ArchipelagoClient::ingestValidLocationsForTest(R"([1])");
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
    ArchipelagoClient::ingestValidLocationsForTest(R"([25501])"); // gate 2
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
    ArchipelagoClient::ingestValidLocationsForTest(
        R"([63])"); // Town - Fields beat-level id (realm 7, index 0)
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
    ArchipelagoClient::ingestValidLocationsForTest(R"([25508])"); // order 1 == Town
    ArchipelagoClient::ingestSlotOptionForTest(ArchipelagoClient::kShardRandomizationKey, "true");
    std::vector<int64_t> sent;
    client.setSendObserverForTest([&](int64_t id) { sent.push_back(id); });
    ArchipelagoClient::notifyShardEarned(1);
    REQUIRE(sent == std::vector<int64_t>{25508});
}

TEST_CASE("notifyShardEarned reports a valid mirror shard location with the option off",
          "[archipelago][check][shard]") {
    ArchipelagoClient::resetSessionForTest();
    ArchipelagoClient client;
    client.markActive();
    client.setArchipelagoModeSelected(true);
    client.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready);
    ArchipelagoClient::ingestValidLocationsForTest(R"([25508])"); // Town only
    std::vector<int64_t> sent;
    client.setSendObserverForTest([&](int64_t id) { sent.push_back(id); });
    const auto id = ArchipelagoClient::notifyShardEarned(1);
    REQUIRE(id.has_value());
    CHECK(*id == 25508);
    CHECK(sent == std::vector<int64_t>{25508});
    CHECK(ArchipelagoClient::progression().shardMask == 0); // a reported shard is not granted
}

TEST_CASE("notifyShardEarned grants the game's own shard when the seed omits the location",
          "[archipelago][check][shard]") {
    ArchipelagoClient::resetSessionForTest();
    ArchipelagoClient client;
    client.markActive();
    client.setArchipelagoModeSelected(true);
    client.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready);
    ArchipelagoClient::ingestValidLocationsForTest(R"([])"); // the seed offers no shard location
    std::vector<int64_t> sent;
    client.setSendObserverForTest([&](int64_t id) { sent.push_back(id); });
    CHECK_FALSE(ArchipelagoClient::notifyShardEarned(1).has_value());
    CHECK(sent.empty()); // nothing is reported for a shard the seed never offered
    CHECK((ArchipelagoClient::progression().shardMask & (1U << 1)) !=
          0); // the game granted its own shard
    CHECK_FALSE(ArchipelagoClient::notifyShardEarned(1).has_value()); // idempotent
    CHECK((ArchipelagoClient::progression().shardMask & (1U << 1)) != 0);
}

TEST_CASE("notifyShardEarned ignores orders with no mirror shard", "[archipelago][check][shard]") {
    ArchipelagoClient::resetSessionForTest();
    ArchipelagoClient client;
    client.markActive();
    client.setArchipelagoModeSelected(true);
    client.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready);
    ArchipelagoClient::ingestValidLocationsForTest(R"([25508])");
    std::vector<int64_t> sent;
    client.setSendObserverForTest([&](int64_t id) { sent.push_back(id); });
    CHECK_FALSE(ArchipelagoClient::notifyShardEarned(0).has_value());  // the tower
    CHECK_FALSE(ArchipelagoClient::notifyShardEarned(11).has_value()); // the battlefield
    CHECK(sent.empty());
    CHECK(ArchipelagoClient::progression().shardMask == 0);
}

TEST_CASE("grantShard is refused outside an Archipelago session", "[archipelago][check][shard]") {
    ArchipelagoClient::resetSessionForTest();
    CHECK_FALSE(ArchipelagoClient::grantShard(1)); // no session selected
    ArchipelagoClient client;
    client.markActive();
    client.setArchipelagoModeSelected(true);
    CHECK(ArchipelagoClient::grantShard(1));
    CHECK_FALSE(ArchipelagoClient::grantShard(11)); // no shard for the battlefield
    CHECK(ArchipelagoClient::progression().shardMask == (1U << 1));
}

TEST_CASE("checkLevelLocation sends a chest location when chest randomization is on",
          "[archipelago][check]") {
    ArchipelagoClient::resetSessionForTest();
    ArchipelagoClient client;
    client.markActive();
    client.setArchipelagoModeSelected(true);
    client.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready);
    ArchipelagoClient::ingestValidLocationsForTest(R"([1])"); // Town-Fields Chest 1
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
    ArchipelagoClient::ingestValidLocationsForTest(R"([1])");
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

namespace {
constexpr int64_t kAppleItem = 1010;
constexpr int64_t kBananaItem = 1012;
constexpr int64_t kDeathItem = 1071;

/** A client one connection in, as the library leaves it: item-clear seen, session bound, ledger
 * loaded. connect() repeats the start of a (re)connection. */
struct ReceiptClient {
    ArchipelagoClient client;
    ReceiptClient() {
        ArchipelagoClient::resetSessionForTest();
        client.markActive();
        client.setArchipelagoModeSelected(true);
        client.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready);
        client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
        connect();
    }
    ~ReceiptClient() { ArchipelagoClient::resetSessionForTest(); }
    ReceiptClient(const ReceiptClient&) = delete;
    ReceiptClient& operator=(const ReceiptClient&) = delete;

    void connect() {
        ArchipelagoClient::ingestItemClearForTest();
        client.bindCheckedSession("seed", 1);
        client.loadReceivedLedger(
            ""); // a first load marks the ledger loaded; later ones are no-ops
    }
    /** Pumps and returns the item ids that came out pending. */
    std::vector<int64_t> drain() {
        client.pumpReceipts();
        std::vector<int64_t> ids;
        for (const auto& item : client.takePendingItems()) {
            ids.push_back(item.itemId);
        }
        return ids;
    }
};
} // namespace

TEST_CASE("a live receipt is queued once and not again after a reconnect replay",
          "[archipelago][receipts]") {
    ReceiptClient rc;
    ArchipelagoClient::ingestItemReceivedForTest(kAppleItem);
    CHECK(rc.drain() == std::vector<int64_t>{kAppleItem});

    rc.connect(); // the server replays the whole list from the start
    ArchipelagoClient::ingestItemReceivedForTest(kAppleItem);  // position 1 again
    ArchipelagoClient::ingestItemReceivedForTest(kBananaItem); // position 2: new
    CHECK(rc.drain() == std::vector<int64_t>{kBananaItem});
}

TEST_CASE("receipts wait until the session is bound and the ledger is loaded",
          "[archipelago][receipts]") {
    ArchipelagoClient::resetSessionForTest();
    ArchipelagoClient client;
    client.markActive();
    ArchipelagoClient::ingestItemClearForTest();
    ArchipelagoClient::ingestItemReceivedForTest(kAppleItem);

    client.pumpReceipts(); // not bound yet
    CHECK(client.takePendingItems().empty());
    client.bindCheckedSession("seed", 1);
    client.pumpReceipts(); // bound, ledger not loaded
    CHECK(client.takePendingItems().empty());
    client.loadReceivedLedger("");
    client.pumpReceipts(); // the held receipt is processed now
    CHECK(client.takePendingItems().size() == 1);
    ArchipelagoClient::resetSessionForTest();
}

TEST_CASE("an own-world item obtained in-game has its echo swallowed once",
          "[archipelago][receipts]") {
    ReceiptClient rc;
    ArchipelagoClient::ingestValidLocationsForTest("[1]");
    rc.client.cacheAssignmentForTest(1, "Apple");
    rc.client.setSendObserverForTest([](int64_t) {});
    rc.client.checkLocation(1, /*obtained=*/true);

    ArchipelagoClient::ingestItemReceivedForTest(kAppleItem); // the echo
    ArchipelagoClient::ingestItemReceivedForTest(kAppleItem); // an Apple from another player
    CHECK(rc.drain() == std::vector<int64_t>{kAppleItem});
}

TEST_CASE("a check sent without obtaining the item leaves its echo to be applied",
          "[archipelago][receipts]") {
    ReceiptClient rc;
    ArchipelagoClient::ingestValidLocationsForTest("[1]");
    rc.client.cacheAssignmentForTest(1, "Apple");
    rc.client.setSendObserverForTest([](int64_t) {});
    rc.client.checkLocation(1); // a visit-style check
    ArchipelagoClient::ingestItemReceivedForTest(kAppleItem);
    CHECK(rc.drain() == std::vector<int64_t>{kAppleItem});
}

TEST_CASE("another player's item at a location does not expect an echo",
          "[archipelago][receipts]") {
    ReceiptClient rc;
    ArchipelagoClient::ingestValidLocationsForTest("[1]");
    rc.client.cacheAssignmentForTest(1, "Apple", /*player=*/2);
    rc.client.setSendObserverForTest([](int64_t) {});
    rc.client.checkLocation(1, true);
    ArchipelagoClient::ingestItemReceivedForTest(kAppleItem);
    CHECK(rc.drain() == std::vector<int64_t>{kAppleItem});
}

TEST_CASE("the echo of an own trap is swallowed and a trap from elsewhere is queued",
          "[archipelago][receipts]") {
    ReceiptClient rc;
    ArchipelagoClient::ingestValidLocationsForTest("[1]");
    rc.client.cacheAssignmentForTest(1, "Death");
    rc.client.setSendObserverForTest([](int64_t) {});
    rc.client.checkLocation(1, true);
    ArchipelagoClient::ingestItemReceivedForTest(kDeathItem); // echo of the Death that spawned
    ArchipelagoClient::ingestItemReceivedForTest(kDeathItem); // sent by another player
    CHECK(rc.drain() == std::vector<int64_t>{kDeathItem});
}

TEST_CASE("an expected echo survives a restart through the ledger file",
          "[archipelago][receipts]") {
    std::string saved;
    {
        ReceiptClient rc;
        ArchipelagoClient::ingestValidLocationsForTest("[1]");
        rc.client.cacheAssignmentForTest(1, "Apple");
        rc.client.setSendObserverForTest([](int64_t) {});
        rc.client.checkLocation(1, true);
        saved = rc.client.receivedLedgerJson();
    }
    // A fresh process: a new client binds the session and loads the saved file.
    ArchipelagoClient::resetSessionForTest();
    ArchipelagoClient client;
    client.markActive();
    ArchipelagoClient::ingestItemClearForTest();
    client.bindCheckedSession("seed", 1);
    REQUIRE(client.loadReceivedLedger(saved));
    ArchipelagoClient::ingestItemReceivedForTest(kAppleItem);
    client.pumpReceipts();
    CHECK(client.takePendingItems().empty());
    ArchipelagoClient::resetSessionForTest();
}

TEST_CASE("checkLevelLocation records an expected echo for the item it reports",
          "[archipelago][check][receipts]") {
    ReceiptClient rc;
    ArchipelagoClient::ingestSlotOptionForTest(ArchipelagoClient::kChestRandomizationKey, "true");
    ArchipelagoClient::ingestValidLocationsForTest("[1]");
    rc.client.cacheAssignmentForTest(1, "Apple");
    rc.client.setSendObserverForTest([](int64_t) {});
    gdl::game::checkLevelLocation("LEVELG1", 30); // location 1, as in the chest test above
    ArchipelagoClient::ingestItemReceivedForTest(kAppleItem);
    CHECK(rc.drain().empty());
}

TEST_CASE("findItemMappingById finds chest-content and progression items",
          "[archipelago][receipts]") {
    const ItemMapping* apple = ArchipelagoClient::findItemMappingById(kAppleItem);
    REQUIRE(apple != nullptr);
    CHECK(apple->name == "Apple");
    const ItemMapping* shard = ArchipelagoClient::findItemMappingById(kShardItemBase);
    REQUIRE(shard != nullptr);
    CHECK(shard->priority == ItemPriority::Progression);
    CHECK(ArchipelagoClient::findItemMappingById(999999) == nullptr);
}

TEST_CASE("a shard earned while the connection is down is reported when it returns",
          "[archipelago][check][shard]") {
    ArchipelagoClient::resetSessionForTest();
    ArchipelagoClient client;
    client.markActive();
    client.setArchipelagoModeSelected(true);
    client.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready);
    ArchipelagoClient::ingestValidLocationsForTest(R"([25508])");
    std::vector<int64_t> sent;
    client.setSendObserverForTest([&](int64_t id) { sent.push_back(id); });
    client.setConnectStateForTest(std::nullopt); // the socket drops; the location list survives
    CHECK_FALSE(ArchipelagoClient::notifyShardEarned(1).has_value());
    CHECK(sent.empty());
    CHECK(ArchipelagoClient::progression().shardMask == 0); // offered by the seed: not granted
    client.drainDeferredShardsForTest();
    CHECK(sent.empty()); // still offline: nothing to report yet
    client.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready);
    client.drainDeferredShardsForTest();
    CHECK(sent == std::vector<int64_t>{25508});
    client.drainDeferredShardsForTest();
    CHECK(sent == std::vector<int64_t>{25508}); // the deferred set is empty now
}

TEST_CASE("a new seed clears deferred shard checks", "[archipelago][check][shard]") {
    ArchipelagoClient::resetSessionForTest();
    ArchipelagoClient client;
    client.markActive();
    client.setArchipelagoModeSelected(true);
    client.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready);
    ArchipelagoClient::ingestValidLocationsForTest(R"([25508])");
    std::vector<int64_t> sent;
    client.setSendObserverForTest([&](int64_t id) { sent.push_back(id); });
    client.setConnectStateForTest(std::nullopt);
    CHECK_FALSE(ArchipelagoClient::notifyShardEarned(1).has_value());
    ArchipelagoClient::ingestItemClearForTest(); // the Connected packet of the new session
    client.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready);
    client.drainDeferredShardsForTest();
    CHECK(sent.empty()); // the old seed's shard is not reported into the new one
}

// The deferred set is only useful if the once-per-frame call the game makes drains it. The other
// tests in this file reach reportDeferredShards through drainDeferredShardsForTest, so this one
// goes through updateDebugInfo, the call site PlayScene makes every frame (FR-008).
TEST_CASE("updateDebugInfo drains the deferred shard checks", "[archipelago][check][shard]") {
    ArchipelagoClient::resetSessionForTest();
    ArchipelagoClient client;
    // init() only records the connection details and registers the callbacks; no socket is
    // opened because start() is never called, so the client stays offline and deterministic.
    REQUIRE(client.init("Gauntlet", "127.0.0.1:38281", "tester", ""));
    client.markActive();
    client.setArchipelagoModeSelected(true);
    client.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready);
    ArchipelagoClient::ingestValidLocationsForTest(R"([25508])");
    std::vector<int64_t> sent;
    client.setSendObserverForTest([&](int64_t id) { sent.push_back(id); });
    client.setConnectStateForTest(std::nullopt); // the socket drops; the location list survives
    CHECK_FALSE(ArchipelagoClient::notifyShardEarned(1).has_value());
    client.updateDebugInfo();
    CHECK(sent.empty()); // still offline: the frame leaves the shard queued
    client.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready);
    client.updateDebugInfo();
    CHECK(sent == std::vector<int64_t>{25508}); // the frame reported it
    client.updateDebugInfo();
    CHECK(sent == std::vector<int64_t>{25508}); // and does not repeat it
    client.shutdown();
    ArchipelagoClient::resetSessionForTest();
}
