#include <filesystem>
#include <memory>
#include <system_error>

#include <catch2/catch_test_macros.hpp>

#include "engine/archipelago/ApTestSupport.h"
#include "engine/archipelago/ArchipelagoClient.h"

using gdl::archipelago::ArchipelagoClient;
using gdl::archipelago::ap::testing::connectedPacket;
using gdl::archipelago::ap::testing::dataPackagePacket;
using gdl::archipelago::ap::testing::FakeTransport;
using gdl::archipelago::ap::testing::roomInfoPacket;

namespace {
/** The same fake-server fixture ArchipelagoClientSessionTests.cpp uses (it is file-local there). */
struct FakeServer {
    FakeTransport* transport = nullptr;
    std::filesystem::path cacheDir = gdl::archipelago::ap::testing::makeTempDir();
    FakeServer() {
        ArchipelagoClient::resetSessionForTest();
        ArchipelagoClient::setDataPackageDirForTest(cacheDir);
        const auto fake =
            std::make_shared<std::unique_ptr<FakeTransport>>(std::make_unique<FakeTransport>());
        transport = fake->get();
        ArchipelagoClient::setTransportFactoryForTest(
            [fake] -> std::unique_ptr<gdl::archipelago::ap::Transport> {
                return std::move(*fake);
            });
    }
    FakeServer(const FakeServer&) = delete;
    FakeServer& operator=(const FakeServer&) = delete;
    FakeServer(FakeServer&&) = delete;
    FakeServer& operator=(FakeServer&&) = delete;
    // NOLINTNEXTLINE(bugprone-exception-escape): only a failed allocation throws here
    ~FakeServer() {
        ArchipelagoClient::setTransportFactoryForTest({});
        ArchipelagoClient::setDataPackageDirForTest({});
        std::error_code ec;
        std::filesystem::remove_all(cacheDir, ec);
    }
};

/** Connects a client to the fake server up to Authenticated with both data packages loaded. */
void connect(ArchipelagoClient& client, const FakeServer& server) {
    REQUIRE(client.init("Gauntlet", "127.0.0.1:38281", "tester", ""));
    REQUIRE(client.start());
    server.transport->openSocket();
    server.transport->receive(roomInfoPacket(R"({"Gauntlet":"g1","Other":"o1"})"));
    server.transport->receive(connectedPacket());
    server.transport->receive(dataPackagePacket());
}
} // namespace

TEST_CASE("a received item reaches the ledger with the slot of its sender",
          "[archipelago][ap][client][item-message]") {
    const FakeServer server;
    ArchipelagoClient client;
    connect(client, server);
    client.bindCheckedSession("seed", 2);
    client.loadReceivedLedger("");
    server.transport->receive(
        R"([{"cmd":"ReceivedItems","index":0,"items":[{"item":1008,"location":7000,"player":1,"flags":1}]}])");
    client.pumpReceipts();
    const auto pending = client.takePendingItems();
    REQUIRE(pending.size() == 1);
    CHECK(pending[0].itemId == 1008);
    CHECK(pending[0].senderSlot == 1);
}

TEST_CASE("the test hook can name a sender", "[archipelago][client][item-message]") {
    ArchipelagoClient::resetSessionForTest();
    ArchipelagoClient client;
    client.markActive();
    ArchipelagoClient::ingestItemClearForTest();
    client.bindCheckedSession("seed", 1);
    client.loadReceivedLedger("");
    ArchipelagoClient::ingestItemReceivedForTest(1010, 4);
    ArchipelagoClient::ingestItemReceivedForTest(1010);
    client.pumpReceipts();
    const auto pending = client.takePendingItems();
    REQUIRE(pending.size() == 2);
    CHECK(pending[0].senderSlot == 4);
    CHECK(pending[1].senderSlot == -1);
    ArchipelagoClient::resetSessionForTest();
}

TEST_CASE("a scout answer keeps the item's classification flags",
          "[archipelago][ap][client][item-message]") {
    const FakeServer server;
    ArchipelagoClient client;
    connect(client, server);
    server.transport->receive(
        R"([{"cmd":"LocationInfo","locations":[{"item":5000,"location":100,"player":1,"flags":2}]}])");
    const auto assignment = client.assignment(100);
    REQUIRE(assignment.has_value());
    CHECK(assignment->itemName == "Sword");
    CHECK(assignment->player == 1);
    CHECK(assignment->flags == 2);
}

TEST_CASE("the client reports the local slot and the player list",
          "[archipelago][ap][client][item-message]") {
    const FakeServer server;
    ArchipelagoClient client;
    CHECK(client.localSlot() == -1);
    CHECK(client.playerList().empty());
    connect(client, server);
    CHECK(client.localSlot() == 2);
    const auto players = client.playerList();
    REQUIRE(players.size() == 3); // slot 0 is the server itself
    CHECK(players.at(0).alias == "Archipelago");
    CHECK(players.at(1).alias == "Alice");
    CHECK(players.at(2).alias == "Tester");
    client.shutdown();
    CHECK(client.playerList().empty());
}

TEST_CASE("an item between two other players reaches neither the ledger nor the transfers",
          "[archipelago][ap][client][item-message]") {
    const FakeServer server;
    ArchipelagoClient client;
    connect(client, server);
    client.bindCheckedSession("seed", 2);
    client.loadReceivedLedger("");
    // Alice (slot 1) found an item for slot 3; the local slot is 2.
    server.transport->receive(R"([{"cmd":"PrintJSON","type":"ItemSend","data":[],"receiving":3,)"
                              R"("item":{"item":5000,"location":7000,"player":1,"flags":1}}])");
    client.pumpReceipts();
    CHECK(client.takePendingItems().empty());
    CHECK(client.itemTransfers().empty());
}

TEST_CASE("the local slot falls back to the ledger's slot while not authenticated",
          "[archipelago][client][item-message]") {
    ArchipelagoClient::resetSessionForTest();
    ArchipelagoClient client;
    CHECK(client.localSlot() == -1);
    client.bindCheckedSession("seed", 4); // a reconnect: the ledger still knows the slot
    CHECK(client.localSlot() == 4);
    client.setOwnSlotForTest(5); // the authenticated slot wins
    CHECK(client.localSlot() == 5);
    ArchipelagoClient::resetSessionForTest();
}

TEST_CASE("the local slot honors the test override", "[archipelago][client][item-message]") {
    ArchipelagoClient::resetSessionForTest();
    ArchipelagoClient client;
    client.setOwnSlotForTest(5);
    CHECK(client.localSlot() == 5);
    ArchipelagoClient::resetSessionForTest();
}

TEST_CASE("a cached test assignment can carry flags", "[archipelago][client][item-message]") {
    ArchipelagoClient::resetSessionForTest();
    ArchipelagoClient client;
    client.cacheAssignmentForTest(10, "Sword", 3, 4);
    client.cacheAssignmentForTest(11, "Apple");
    CHECK(client.assignment(10)->flags == 4);
    CHECK(client.assignment(11)->flags == 0);
    CHECK(client.assignment(11)->player == ArchipelagoClient::kTestOwnSlot);
    ArchipelagoClient::resetSessionForTest();
}
