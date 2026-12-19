#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "engine/archipelago/ArchipelagoClient.h"

#include "../../engine/world/SampleLevel.h"
#include "FakeRenderDevice.h"
#include "game/hud/PartyHud.h"
#include "game/level/ArchipelagoLocationChecks.h"
#include "game/level/Breakables.h"
#include "game/level/Chests.h"

// These tests need no game data: they drive the report a taken pickup makes with a synthetic
// level, so the barrel-to-location wiring stays covered where the real-level tests skip.
namespace {
using namespace gdl;
using namespace gdl::game;
using gdl::archipelago::ArchipelagoClient;

constexpr s32 kBarrelInstance = 14; // "Town - Fields - Barrel 1", location 29 of LEVELG1
constexpr s32 kBarrelLocation = 29;
constexpr s32 kRunestoneInstance = 466; // "Town - Fields - Runestone", location 62 of LEVELG1
constexpr s32 kRunestoneLocation = 62;
constexpr int64_t kAppleItem = 1010;
constexpr usize kDroppedItem = 5; // the placed item number the barrel's drop would have
constexpr usize kOtherItem = 6;
constexpr s32 kSomeRecord = 1;

/** A client one connection in, with a send observer and the Apple the seed put at the
 * barrel's location. */
struct Session {
    ArchipelagoClient client;
    std::vector<int64_t> sent;

    explicit Session(bool ready = true) {
        ArchipelagoClient::resetSessionForTest();
        client.markActive();
        client.setArchipelagoModeSelected(true);
        if (ready) {
            client.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready);
        }
        client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
        ArchipelagoClient::ingestItemClearForTest();
        client.bindCheckedSession("seed", 1);
        client.loadReceivedLedger("");
        ArchipelagoClient::ingestValidLocationsForTest("[29,62]");
        client.cacheAssignmentForTest(kBarrelLocation, "Apple");
        client.setSendObserverForTest([this](int64_t id) { sent.push_back(id); });
    }
    ~Session() { ArchipelagoClient::resetSessionForTest(); }
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;

    static void barrelsOn(std::string_view value = "true") {
        ArchipelagoClient::ingestSlotOptionForTest(ArchipelagoClient::kBarrelRandomizationKey,
                                                   std::string{value});
    }
    /** The item ids the server's echoes left pending for the player. */
    std::vector<int64_t> pending() {
        client.pumpReceipts();
        std::vector<int64_t> ids;
        for (const auto& item : client.takePendingItems()) {
            ids.push_back(item.itemId);
        }
        return ids;
    }
};

/** One item-holding barrel at ItemInstance index 14, in a level of fourteen fillers. */
struct OneBarrel {
    test::FakeRenderDevice device;
    WorldLayout layout;
    ItemArchive items;
    Breakables barrels;
    Chests chests;

    explicit OneBarrel(std::string_view name) {
        const auto directory = test::sampleLevel(name);
        std::string instances;
        for (s32 i = 0; i < kBarrelInstance; ++i) {
            instances += R"({"info":1,"position":[500,0,0],"params":[0,0,0,0,0,0,0,0,0,0,0,0]},)";
        }
        instances += R"({"info":0,"position":[0,0,0],"params":[1,0,0,0,0,0,0,0,0,0,0,0]})";
        writeTextFile(directory / "world.json",
                      R"({"objects":[{"name":"WALL","position":[0,0,0],"flags":4100}],
          "itemInfos":[
            {"type":2,"subtype":43,"name":"BARREL","radius":1,"height":3,"armor":1,"hitPoints":5},
            {"type":1,"subtype":2,"name":"KEY","radius":1,"value":1}],
          "itemInstances":[)" +
                          instances + "]}");
        writeTextFile(directory / "animations.json", R"({"trees":[
          {"name":"BARREL","nodes":[{"name":"ROOT","object":"WALL","parent":-1,"position":[0,0,0]}],
           "sequences":[{"name":"WHOLE","frames":2,"rate":30},
             {"name":"ACTIVE","frames":45,"rate":30,
              "tracks":[{"node":0,"flags":2,"frames":[0,44],"values":[0,1.3]}]},
             {"name":"DONE","frames":0}]}]})");
        REQUIRE(layout.load(directory));
        REQUIRE(items.load(directory));
        REQUIRE(barrels.bind(device, layout, AssetScope(items), nullptr));
        barrels.setPlayerCount(1);
        REQUIRE(barrels.size() == 1);
    }

    /** The barrel dropped placed item kDroppedItem and the player took it. */
    void take(usize item = kDroppedItem, int64_t placedInstance = -1) {
        checkTakenPickupLocation("LEVELG1", chests, barrels, item, placedInstance);
    }
};
} // namespace

TEST_CASE("a taken swapped barrel item reports the barrel's location and swallows the echo",
          "[archipelago][barrel][taken-pickup][receipts]") {
    Session s;
    Session::barrelsOn();
    OneBarrel level("taken-swapped");
    REQUIRE(level.barrels.applyArchipelagoItem(kBarrelInstance, kSomeRecord, 0));
    level.barrels.noteReleased(0, kDroppedItem);
    level.take();
    CHECK(s.sent == std::vector<int64_t>{kBarrelLocation});
    ArchipelagoClient::ingestItemReceivedForTest(kAppleItem); // the server's echo
    CHECK(s.pending().empty());                               // the player already has it
}

TEST_CASE("a listed barrel that kept its contents reports and leaves the echo to arrive",
          "[archipelago][barrel][taken-pickup][receipts]") {
    Session s;
    Session::barrelsOn();
    OneBarrel level("taken-vanilla");
    level.barrels.noteReleased(0, kDroppedItem); // never swapped
    level.take();
    CHECK(s.sent == std::vector<int64_t>{kBarrelLocation});
    ArchipelagoClient::ingestItemReceivedForTest(kAppleItem);
    CHECK(s.pending() == std::vector<int64_t>{kAppleItem}); // the seed's item is delivered
}

TEST_CASE("potion magic on a swapped barrel leaves the seed's item to arrive by echo",
          "[archipelago][barrel][taken-pickup][receipts]") {
    Session s;
    Session::barrelsOn();
    OneBarrel level("taken-perk");
    REQUIRE(level.barrels.applyArchipelagoItem(kBarrelInstance, kSomeRecord, 0));
    CHECK(level.barrels.swapped(kBarrelInstance));
    level.barrels.changeContents(0, kSomeRecord + 1); // the perk turns it into something else
    CHECK_FALSE(level.barrels.swapped(kBarrelInstance));
    level.barrels.noteReleased(0, kDroppedItem);
    level.take();
    CHECK(s.sent == std::vector<int64_t>{kBarrelLocation});
    ArchipelagoClient::ingestItemReceivedForTest(kAppleItem);
    CHECK(s.pending() == std::vector<int64_t>{kAppleItem});
}

TEST_CASE("a barrel location is reported once however often its item is taken",
          "[archipelago][barrel][taken-pickup]") {
    Session s;
    Session::barrelsOn();
    OneBarrel level("taken-once");
    level.barrels.noteReleased(0, kDroppedItem);
    level.take();
    level.take();
    CHECK(s.sent == std::vector<int64_t>{kBarrelLocation});
}

TEST_CASE("with barrel randomization off, absent or invalid a taken barrel item sends nothing",
          "[archipelago][barrel][taken-pickup]") {
    const Session s;
    const auto value = GENERATE(as<std::string_view>{}, "", "false", "0", "maybe", "[1]");
    if (!value.empty()) {
        Session::barrelsOn(value);
    }
    OneBarrel level("taken-off");
    level.barrels.noteReleased(0, kDroppedItem);
    level.take();
    CHECK(s.sent.empty());
}

TEST_CASE("a taken barrel item sends nothing when the location is not in the seed",
          "[archipelago][barrel][taken-pickup]") {
    const Session s;
    Session::barrelsOn();
    ArchipelagoClient::ingestValidLocationsForTest("[62]");
    OneBarrel level("taken-unlisted");
    level.barrels.noteReleased(0, kDroppedItem);
    level.take();
    CHECK(s.sent.empty());
}

TEST_CASE("a taken barrel item sends nothing before the connection is ready",
          "[archipelago][barrel][taken-pickup]") {
    const Session s(/*ready=*/false);
    Session::barrelsOn();
    OneBarrel level("taken-offline");
    level.barrels.noteReleased(0, kDroppedItem);
    level.take();
    CHECK(s.sent.empty());
}

TEST_CASE("a pickup no barrel dropped still reports the floor location it stands for",
          "[archipelago][barrel][taken-pickup]") {
    Session s;
    Session::barrelsOn();
    OneBarrel level("taken-floor");
    level.barrels.noteReleased(0, kDroppedItem);
    level.take(kOtherItem, kRunestoneInstance); // a runestone, not the barrel's drop
    CHECK(s.sent == std::vector<int64_t>{kRunestoneLocation});
}

TEST_CASE("a pickup that is no location sends nothing", "[archipelago][barrel][taken-pickup]") {
    const Session s;
    Session::barrelsOn();
    OneBarrel level("taken-none");
    level.barrels.noteReleased(0, kDroppedItem);
    level.take(kOtherItem, -1);
    CHECK(s.sent.empty());
}

TEST_CASE("a barrel that lets Death out reports its location and leaves the echo to arrive",
          "[archipelago][barrel][death-release][receipts]") {
    Session s;
    Session::barrelsOn();
    const OneBarrel level("death-reports");
    checkBarrelEnemyRelease("LEVELG1", level.barrels, 0);
    CHECK(s.sent == std::vector<int64_t>{kBarrelLocation});
    ArchipelagoClient::ingestItemReceivedForTest(kAppleItem); // the server's echo
    CHECK(s.pending() == std::vector<int64_t>{kAppleItem});   // Death was not the item: it arrives
}

TEST_CASE("a barrel that lets Death out is reported once however often it is asked",
          "[archipelago][barrel][death-release]") {
    Session s;
    Session::barrelsOn();
    const OneBarrel level("death-once");
    checkBarrelEnemyRelease("LEVELG1", level.barrels, 0);
    checkBarrelEnemyRelease("LEVELG1", level.barrels, 0);
    CHECK(s.sent == std::vector<int64_t>{kBarrelLocation});
}

TEST_CASE("a barrel that lets Death out sends nothing with barrel randomization off or invalid",
          "[archipelago][barrel][death-release]") {
    const Session s;
    const auto value = GENERATE(as<std::string_view>{}, "", "false", "0", "maybe", "[1]");
    if (!value.empty()) {
        Session::barrelsOn(value);
    }
    const OneBarrel level("death-off");
    checkBarrelEnemyRelease("LEVELG1", level.barrels, 0);
    CHECK(s.sent.empty());
}

TEST_CASE("a barrel that lets Death out sends nothing when the location is not in the seed",
          "[archipelago][barrel][death-release]") {
    const Session s;
    Session::barrelsOn();
    ArchipelagoClient::ingestValidLocationsForTest("[62]");
    const OneBarrel level("death-unlisted");
    checkBarrelEnemyRelease("LEVELG1", level.barrels, 0);
    CHECK(s.sent.empty());
}

TEST_CASE("a barrel that lets Death out sends nothing before the connection is ready",
          "[archipelago][barrel][death-release]") {
    const Session s(/*ready=*/false);
    Session::barrelsOn();
    const OneBarrel level("death-offline");
    checkBarrelEnemyRelease("LEVELG1", level.barrels, 0);
    CHECK(s.sent.empty());
}

TEST_CASE("a barrel that lets Death out and is not a location sends nothing",
          "[archipelago][barrel][death-release]") {
    const Session s;
    Session::barrelsOn();
    const OneBarrel level("death-not-a-location");
    checkBarrelEnemyRelease("LEVELX9", level.barrels, 0); // no such level in the seed
    CHECK(s.sent.empty());
}

TEST_CASE("an out-of-range barrel index reports nothing", "[archipelago][barrel][death-release]") {
    const Session s;
    Session::barrelsOn();
    const OneBarrel level("death-range");
    checkBarrelEnemyRelease("LEVELG1", level.barrels, 7);
    CHECK(s.sent.empty());
}

// The receipt log's second writer: what the party picks up in the world, named from the scout
// cache, with the same gates that stop the location check.
TEST_CASE("a taken swapped barrel item logs the seed's item to the taker's box",
          "[archipelago][barrel][taken-pickup][receipt-log]") {
    Session s;
    Session::barrelsOn();
    OneBarrel level("taken-swapped-log");
    REQUIRE(level.barrels.applyArchipelagoItem(kBarrelInstance, kSomeRecord, 0));
    level.barrels.noteReleased(0, kDroppedItem);

    PartyHud hud;
    logTakenPickupReceipt(hud, 1, "LEVELG1", level.chests, level.barrels, kDroppedItem, -1);

    REQUIRE(hud.receipts().log(1).count == 1); // the taker's box, not every box
    CHECK(hud.receipts().log(1).entries[0].name == "Apple");
    CHECK(hud.receipts().log(0).count == 0);
    CHECK(hud.receipts().log(2).count == 0);
    CHECK(s.pending().empty()); // the echo is swallowed: the applier will not log it again
}

TEST_CASE("a barrel that kept its vanilla contents logs nothing; its echo will",
          "[archipelago][barrel][taken-pickup][receipt-log]") {
    const Session s;
    Session::barrelsOn();
    OneBarrel level("taken-unswapped-log"); // no applyArchipelagoItem: swapped() stays false
    level.barrels.noteReleased(0, kDroppedItem);

    PartyHud hud;
    logTakenPickupReceipt(hud, 0, "LEVELG1", level.chests, level.barrels, kDroppedItem, -1);
    CHECK(hud.receipts().log(0).count == 0);
}

TEST_CASE("a taken pickup logs nothing when barrel randomization is off",
          "[archipelago][barrel][taken-pickup][receipt-log]") {
    const Session s;
    Session::barrelsOn("false");
    OneBarrel level("taken-toggle-off-log");
    REQUIRE(level.barrels.applyArchipelagoItem(kBarrelInstance, kSomeRecord, 0));
    level.barrels.noteReleased(0, kDroppedItem);

    PartyHud hud;
    logTakenPickupReceipt(hud, 0, "LEVELG1", level.chests, level.barrels, kDroppedItem, -1);
    CHECK(hud.receipts().log(0).count == 0);
}

TEST_CASE("a pickup at a location whose item is not scouted yet logs nothing",
          "[archipelago][barrel][taken-pickup][receipt-log]") {
    const Session s;
    const OneBarrel level("taken-unscouted-log");
    // The floor runestone at instance 466 is a valid location (62) with no cached assignment.
    PartyHud hud;
    logTakenPickupReceipt(hud, 0, "LEVELG1", level.chests, level.barrels, kOtherItem,
                          kRunestoneInstance);
    CHECK(hud.receipts().log(0).count == 0);
}

TEST_CASE("a pickup that is no location logs nothing, and no client logs nothing",
          "[archipelago][barrel][taken-pickup][receipt-log]") {
    const OneBarrel level("taken-nothing-log"); // Breakables::bind needs no client
    PartyHud hud;
    {
        const Session s;
        Session::barrelsOn();
        logTakenPickupReceipt(hud, 0, "LEVELG1", level.chests, level.barrels, kOtherItem, -1);
        CHECK(hud.receipts().log(0).count == 0); // no chest, no barrel, no floor instance
    }
    // ~Session has already called resetSessionForTest(): there is no client to ask.
    logTakenPickupReceipt(hud, 0, "LEVELG1", level.chests, level.barrels, kOtherItem,
                          kRunestoneInstance);
    CHECK(hud.receipts().log(0).count == 0); // nothing recorded, nothing thrown
}

TEST_CASE("a taken pickup that stands for a gargoyle mini-boss reports its location",
          "[archipelago][gargoyle-boss]") {
    Session session;
    ArchipelagoClient::ingestSlotOptionForTest(ArchipelagoClient::kGargoyleKeyRandomizationKey,
                                               "true");
    ArchipelagoClient::ingestValidLocationsForTest("[601]");
    session.client.cacheAssignmentForTest(601, "Apple");
    const Chests chests;
    const Breakables barrels;
    // The drop carries the gargoyle's layout instance (74 in LEVELG2) as its placed instance.
    checkTakenPickupLocation("LEVELG2", chests, barrels, kDroppedItem, 74);
    CHECK(session.sent == std::vector<int64_t>{601});
}

TEST_CASE(
    "a mini-boss location sends nothing with the toggle off, unlisted, or for another instance",
    "[archipelago][gargoyle-boss]") {
    const Chests chests;
    const Breakables barrels;
    {
        Session session; // the Gargoyle key toggle was never turned on
        ArchipelagoClient::ingestValidLocationsForTest("[601]");
        session.client.cacheAssignmentForTest(601, "Apple");
        checkTakenPickupLocation("LEVELG2", chests, barrels, kDroppedItem, 74);
        CHECK(session.sent.empty());
    }
    {
        const Session session;
        ArchipelagoClient::ingestSlotOptionForTest(ArchipelagoClient::kGargoyleKeyRandomizationKey,
                                                   "true");
        ArchipelagoClient::ingestValidLocationsForTest("[1]"); // 601 is not in the seed
        checkTakenPickupLocation("LEVELG2", chests, barrels, kDroppedItem, 74);
        CHECK(session.sent.empty());
    }
    {
        const Session session;
        ArchipelagoClient::ingestSlotOptionForTest(ArchipelagoClient::kGargoyleKeyRandomizationKey,
                                                   "true");
        ArchipelagoClient::ingestValidLocationsForTest("[601]");
        checkTakenPickupLocation("LEVELG2", chests, barrels, kDroppedItem, 75); // not a location
        checkTakenPickupLocation("LEVELG2", chests, barrels, kDroppedItem, -1); // no instance
        CHECK(session.sent.empty());
    }
}

TEST_CASE("a mini-boss location can be reported without its item, as a released Death does",
          "[archipelago][gargoyle-boss]") {
    Session session;
    ArchipelagoClient::ingestSlotOptionForTest(ArchipelagoClient::kGargoyleKeyRandomizationKey,
                                               "true");
    ArchipelagoClient::ingestValidLocationsForTest("[601]");
    session.client.cacheAssignmentForTest(601, "Apple");
    checkLevelLocation("LEVELG2", 74, /*obtained=*/false);
    CHECK(session.sent == std::vector<int64_t>{601});
}
