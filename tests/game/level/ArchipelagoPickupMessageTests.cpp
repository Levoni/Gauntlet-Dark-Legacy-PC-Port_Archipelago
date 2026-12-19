#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>

#include <catch2/catch_test_macros.hpp>

#include "engine/archipelago/ArchipelagoClient.h"

#include "../../engine/world/SampleLevel.h"
#include "FakeRenderDevice.h"
#include "game/hud/PartyHud.h"
#include "game/level/ArchipelagoLocationChecks.h"
#include "game/level/Breakables.h"
#include "game/level/Chests.h"
#include "game/party/ReceivedItemApplier.h"

// The shared message panel's pickup writer, driven by a synthetic level as in
// ArchipelagoTakenPickupTests.cpp (whose fixtures are file-local, so they are repeated here).
namespace {
using namespace gdl;
using namespace gdl::game;
using gdl::archipelago::ArchipelagoClient;
using gdl::archipelago::ItemPriority;
using gdl::archipelago::kFlagTrap;

constexpr s32 kBarrelInstance = 14; // "Town - Fields - Barrel 1", location 29 of LEVELG1
constexpr s32 kBarrelLocation = 29;
constexpr s32 kRunestoneInstance = 466; // "Town - Fields - Runestone", location 62 of LEVELG1
constexpr usize kDroppedItem = 5;
constexpr usize kOtherItem = 6;
constexpr s32 kSomeRecord = 1;
constexpr int kOtherSlot = 3;

/** A client one connection in, barrels randomized, with the Apple the seed put at the barrel's
 * location. No live session, so no player names: messages name players by slot number. */
struct Session {
    ArchipelagoClient client;
    Session() {
        ArchipelagoClient::resetSessionForTest();
        client.markActive();
        client.setArchipelagoModeSelected(true);
        client.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready);
        client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
        ArchipelagoClient::ingestItemClearForTest();
        client.bindCheckedSession("seed", 1);
        client.loadReceivedLedger("");
        ArchipelagoClient::ingestValidLocationsForTest("[29,62]");
        ArchipelagoClient::ingestSlotOptionForTest(ArchipelagoClient::kBarrelRandomizationKey,
                                                   "true");
        client.cacheAssignmentForTest(kBarrelLocation, "Apple");
    }
    ~Session() { ArchipelagoClient::resetSessionForTest(); }
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;
    Session(Session&&) = delete;
    Session& operator=(Session&&) = delete;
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
    /** The barrel's seeded item was released, ready for the player to take. */
    void releaseSeeded() {
        REQUIRE(barrels.applyArchipelagoItem(kBarrelInstance, kSomeRecord, 0));
        barrels.noteReleased(0, kDroppedItem);
    }
};
} // namespace

TEST_CASE("taking an item of our own world names the Gauntlet player on both ends",
          "[archipelago][barrel][taken-pickup][item-message]") {
    const Session s;
    OneBarrel level("pickup-message-own");
    level.releaseSeeded();
    PartyHud hud;
    logTakenPickupReceipt(hud, 1, "LEVELG1", level.chests, level.barrels, kDroppedItem, -1);
    REQUIRE(hud.messages().count() == 1);
    const auto& message = hud.messages().entry(0).message;
    CHECK(message.item == "Apple");
    CHECK(message.sender == "Player 1");
    CHECK(message.receiver == "Player 1");
    CHECK(message.priority == ArchipelagoClient::getItemMapping("Apple")->priority);
    CHECK(hud.receipts().log(1).count == 1); // the old per-player log is still written
}

TEST_CASE("taking an item that belongs to another player names them as the receiver",
          "[archipelago][barrel][taken-pickup][item-message]") {
    Session s;
    s.client.cacheAssignmentForTest(kBarrelLocation, "Sword", kOtherSlot, kFlagTrap);
    OneBarrel level("pickup-message-other");
    level.releaseSeeded();
    PartyHud hud;
    logTakenPickupReceipt(hud, 0, "LEVELG1", level.chests, level.barrels, kDroppedItem, -1);
    REQUIRE(hud.messages().count() == 1);
    const auto& message = hud.messages().entry(0).message;
    CHECK(message.item == "Sword");
    CHECK(message.sender == "Player 1");
    CHECK(message.receiver == "Player 3");
    CHECK(message.priority == ItemPriority::Trap);
}

TEST_CASE("an own-world pickup and the server's echo of it make one message",
          "[archipelago][barrel][taken-pickup][item-message]") {
    Session s;
    s.client.setSendObserverForTest([](int64_t) {});
    OneBarrel level("pickup-message-echo");
    level.releaseSeeded();
    // What PartyPickups does for a taken pickup: report the location, then log the receipt.
    checkTakenPickupLocation("LEVELG1", level.chests, level.barrels, kDroppedItem, -1);
    PartyHud hud;
    logTakenPickupReceipt(hud, 0, "LEVELG1", level.chests, level.barrels, kDroppedItem, -1);
    REQUIRE(hud.messages().count() == 1);
    // The server echoes our own Apple back; a hungry player could take it if it got through.
    ArchipelagoClient::ingestItemReceivedForTest(
        ArchipelagoClient::getItemMapping("Apple")->archipelagoId, ArchipelagoClient::kTestOwnSlot);
    s.client.pumpReceipts();
    std::array<PlayerRuntime, 1> players;
    players[0].actor.spawn(0, players[0].actor.save(), nullptr, Vec3{0.0f}, 0.0f);
    players[0].actor.save().progress().health = 10;
    const ClassDataSet classes;
    applyPendingReceipts(players, hud, classes, true);
    CHECK(hud.messages().count() == 1);
}

TEST_CASE("a vanilla session with no Archipelago client adds no pickup message",
          "[archipelago][barrel][taken-pickup][item-message]") {
    ArchipelagoClient::resetSessionForTest(); // no active client, as in a vanilla game
    OneBarrel level("pickup-message-no-client");
    level.barrels.noteReleased(0, kDroppedItem);
    PartyHud hud;
    logTakenPickupReceipt(hud, 0, "LEVELG1", level.chests, level.barrels, kDroppedItem, -1);
    CHECK(hud.messages().count() == 0);
}

TEST_CASE("a barrel that kept its vanilla contents adds no message",
          "[archipelago][barrel][taken-pickup][item-message]") {
    const Session s;
    OneBarrel level("pickup-message-vanilla"); // no applyArchipelagoItem: swapped() stays false
    level.barrels.noteReleased(0, kDroppedItem);
    PartyHud hud;
    logTakenPickupReceipt(hud, 0, "LEVELG1", level.chests, level.barrels, kDroppedItem, -1);
    CHECK(hud.messages().count() == 0);
}

TEST_CASE("a pickup whose item was not scouted yet adds no message",
          "[archipelago][barrel][taken-pickup][item-message]") {
    const Session s;
    const OneBarrel level("pickup-message-unscouted");
    // The floor runestone at instance 466 is a valid location (62) with no cached assignment.
    PartyHud hud;
    logTakenPickupReceipt(hud, 0, "LEVELG1", level.chests, level.barrels, kOtherItem,
                          kRunestoneInstance);
    CHECK(hud.messages().count() == 0);
}
