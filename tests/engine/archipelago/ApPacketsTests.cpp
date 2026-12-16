#include <catch2/catch_test_macros.hpp>
#include <nlohmann/json.hpp>

#include "engine/archipelago/ApPackets.h"

using nlohmann::json;
namespace ap = gdl::archipelago::ap;

TEST_CASE("connectPacket carries the established connect values", "[archipelago][ap][packets]") {
    ap::ConnectParams params;
    params.game = "Gauntlet";
    params.slotName = "tester";
    params.password = "pw";
    params.uuid = "12345";
    const json packet = json::parse(ap::connectPacket(params));
    REQUIRE(packet.is_array());
    REQUIRE(packet.size() == 1);
    const json& connect = packet[0];
    CHECK(connect["cmd"] == "Connect");
    CHECK(connect["game"] == "Gauntlet");
    CHECK(connect["name"] == "tester");
    CHECK(connect["password"] == "pw");
    CHECK(connect["uuid"] == "12345");
    CHECK(connect["items_handling"] == 7);
    CHECK(connect["tags"].is_array());
    CHECK(connect["tags"].empty());
    CHECK(connect["version"] ==
          json({{"major", 0}, {"minor", 5}, {"build", 1}, {"class", "Version"}}));
}

TEST_CASE("simple packets use the protocol command names", "[archipelago][ap][packets]") {
    CHECK(json::parse(ap::syncPacket())[0] == json({{"cmd", "Sync"}}));
    const json games = json::parse(ap::getDataPackagePacket({"A", "B"}))[0];
    CHECK(games["cmd"] == "GetDataPackage");
    CHECK(games["games"] == json::array({"A", "B"}));
}

TEST_CASE("location packets list the ids in ascending order", "[archipelago][ap][packets]") {
    const json checks = json::parse(ap::locationChecksPacket({7, 3}))[0];
    CHECK(checks["cmd"] == "LocationChecks");
    CHECK(checks["locations"] == json::array({3, 7}));

    const json scouts = json::parse(ap::locationScoutsPacket({5}, false))[0];
    CHECK(scouts["cmd"] == "LocationScouts");
    CHECK(scouts["locations"] == json::array({5}));
    CHECK(scouts["create_as_hint"] == 0);
    CHECK(json::parse(ap::locationScoutsPacket({5}, true))[0]["create_as_hint"] == 1);
}

TEST_CASE("the goal status update uses status 30", "[archipelago][ap][packets]") {
    const json update = json::parse(ap::statusUpdatePacket(ap::kClientGoal))[0];
    CHECK(update["cmd"] == "StatusUpdate");
    CHECK(update["status"] == 30);
}
