#include <filesystem>
#include <memory>
#include <system_error>

#include <catch2/catch_test_macros.hpp>
#include <nlohmann/json.hpp>

#include "engine/archipelago/ApTestSupport.h"
#include "engine/archipelago/ArchipelagoClient.h"

using gdl::archipelago::ArchipelagoClient;
using gdl::archipelago::ap::testing::connectedPacket;
using gdl::archipelago::ap::testing::FakeTransport;
using gdl::archipelago::ap::testing::roomInfoPacket;

namespace {

/** Hands the next ArchipelagoClient::init() a fake transport and a private data package folder,
 * and restores the defaults after. */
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

} // namespace

TEST_CASE("the client reaches Ready through the library and reports the slot",
          "[archipelago][ap][client]") {
    const FakeServer server;
    ArchipelagoClient client;
    REQUIRE(client.init("Gauntlet", "127.0.0.1:38281", "tester", ""));
    CHECK(client.connectState() == ArchipelagoClient::ConnectState::Connecting);
    CHECK_FALSE(client.isConnected());
    REQUIRE(client.start());

    server.transport->openSocket();
    CHECK(client.isConnected());
    CHECK(client.connectState() == ArchipelagoClient::ConnectState::Connecting);
    server.transport->receive(roomInfoPacket());
    server.transport->receive(connectedPacket());

    CHECK(client.connectState() == ArchipelagoClient::ConnectState::Ready);
    CHECK(client.getPlayerId() == 2);
    CHECK(ArchipelagoClient::current() == &client);
    client.shutdown();
    CHECK(client.connectState() == ArchipelagoClient::ConnectState::Idle);
}

TEST_CASE("a refused connection is reported as Refused", "[archipelago][ap][client]") {
    const FakeServer server;
    ArchipelagoClient client;
    REQUIRE(client.init("Gauntlet", "127.0.0.1:38281", "tester", "wrong"));
    REQUIRE(client.start());
    server.transport->openSocket();
    server.transport->receive(roomInfoPacket());
    server.transport->receive(R"([{"cmd":"ConnectionRefused","errors":["InvalidPassword"]}])");
    CHECK(client.connectState() == ArchipelagoClient::ConnectState::Refused);
}

TEST_CASE("sendLocationCheck and the goal reach the server", "[archipelago][ap][client]") {
    const FakeServer server;
    ArchipelagoClient client;
    REQUIRE(client.init("Gauntlet", "127.0.0.1:38281", "tester", ""));
    REQUIRE(client.start());
    server.transport->openSocket();
    server.transport->receive(roomInfoPacket());
    server.transport->receive(connectedPacket());

    client.sendLocationCheck(100);
    CHECK(server.transport->lastSentJson()["cmd"] == "LocationChecks");
    CHECK(server.transport->lastSentJson()["locations"] == nlohmann::json::array({100}));

    client.completeStory();
    CHECK(server.transport->lastSentJson()["cmd"] == "StatusUpdate");
    CHECK(server.transport->lastSentJson()["status"] == 30);
}

TEST_CASE("scouting sends the seed's valid chest locations to the server",
          "[archipelago][ap][client]") {
    constexpr int64_t kChestId = 1; // "Town - Fields - Chest 1" in ArchipelagoLocations.inc
    const FakeServer server;
    ArchipelagoClient client;
    REQUIRE(client.init("Gauntlet", "127.0.0.1:38281", "tester", ""));
    REQUIRE(client.start());
    server.transport->openSocket();
    server.transport->receive(roomInfoPacket());
    server.transport->receive(
        R"([{"cmd":"Connected","team":0,"slot":2,"players":[{"team":0,"slot":2,"alias":"T","name":"tester"}],)"
        R"("missing_locations":[],"checked_locations":[],)"
        R"("slot_data":{"valid_locations":[1],"chest_randomization":1},)"
        R"("slot_info":{"2":{"name":"tester","game":"Gauntlet","type":1,"group_members":[]}}}])");

    client.updateDebugInfo(); // Authenticated: scouts once
    const nlohmann::json command = server.transport->lastSentJson();
    REQUIRE(command["cmd"] == "LocationScouts");
    CHECK(command["locations"] == nlohmann::json::array({kChestId}));
    CHECK(command["create_as_hint"] == 0);
}
TEST_CASE("a scout answer is stored as the item assigned to the location",
          "[archipelago][ap][client]") {
    const FakeServer server;
    ArchipelagoClient client;
    REQUIRE(client.init("Gauntlet", "127.0.0.1:38281", "tester", ""));
    REQUIRE(client.start());
    server.transport->openSocket();
    server.transport->receive(roomInfoPacket(R"({"Gauntlet":"g1","Other":"o1"})"));
    server.transport->receive(connectedPacket());
    server.transport->receive(gdl::archipelago::ap::testing::dataPackagePacket());
    server.transport->receive(
        R"([{"cmd":"LocationInfo","locations":[{"item":5000,"location":100,"player":1,"flags":2}]}])");

    CHECK(client.assignedItemName(100) == "Sword");
    const auto assignment = client.assignment(100);
    REQUIRE(assignment.has_value());
    CHECK(assignment->player == 1);
}

TEST_CASE("shutdown is safe before init and when repeated", "[archipelago][ap][client]") {
    ArchipelagoClient client;
    client.shutdown();
    client.shutdown();
    CHECK(client.connectState() == ArchipelagoClient::ConnectState::Idle);
    CHECK_FALSE(client.isConnected());
    CHECK(client.getPlayerId() == -1);
}

TEST_CASE("the client exposes the server data and item transfers", "[archipelago][ap][client]") {
    const FakeServer server;
    ArchipelagoClient client;
    CHECK_FALSE(client.serverData().has_value());
    CHECK(client.itemTransfers().empty());
    REQUIRE(client.init("Gauntlet", "127.0.0.1:38281", "tester", ""));
    REQUIRE(client.start());
    server.transport->openSocket();
    server.transport->receive(roomInfoPacket(R"({"Gauntlet":"g1","Other":"o1"})"));
    server.transport->receive(connectedPacket());
    server.transport->receive(gdl::archipelago::ap::testing::dataPackagePacket());
    server.transport->receive(
        R"([{"cmd":"ReceivedItems","index":0,"items":[{"item":1008,"location":7000,"player":1,"flags":1}]}])");

    const auto data = client.serverData();
    REQUIRE(data.has_value());
    CHECK(data->roomInfo.seedName == "SEED123");
    CHECK(data->players.at(1).name == "Alice");
    CHECK(data->missingLocations.contains(300));
    CHECK(nlohmann::json::parse(data->slotDataJson).contains("valid_locations"));

    const auto transfers = client.itemTransfers();
    REQUIRE(transfers.size() == 1);
    CHECK(transfers[0].sender.name == "Alice");
    CHECK(transfers[0].receiver.name == "tester");
    CHECK(transfers[0].itemName == "Key");
    CHECK(client.itemName("Other", 5000) == "Sword");
    CHECK(client.locationName("Gauntlet", 100) == "Chest 1");
    client.shutdown();
    CHECK_FALSE(client.serverData().has_value());
}