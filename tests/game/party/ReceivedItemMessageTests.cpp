#include <array>
#include <cstdint>

#include <catch2/catch_test_macros.hpp>

#include "engine/archipelago/ArchipelagoClient.h"
#include "engine/archipelago/ProgressionItems.h"

#include "game/characters/CharacterSave.h"
#include "game/characters/ClassData.h"
#include "game/hud/ItemMessagePanel.h"
#include "game/party/ReceivedItemApplier.h"

namespace {
using namespace gdl;
using namespace gdl::game;
using gdl::archipelago::ArchipelagoClient;
using gdl::archipelago::ItemPriority;
using gdl::archipelago::PendingItem;

constexpr int kOwn = 2;

int64_t idOf(const char* name) {
    const auto* mapping = ArchipelagoClient::getItemMapping(name);
    REQUIRE(mapping != nullptr);
    return mapping->archipelagoId;
}

/** A client one connection in, holding one received item from `senderSlot`. No live session, so
 * no player names: messages name players by slot number. */
struct Session {
    ArchipelagoClient client;
    Session(const char* item, int senderSlot) {
        ArchipelagoClient::resetSessionForTest();
        client.markActive();
        client.setOwnSlotForTest(kOwn);
        ArchipelagoClient::ingestItemClearForTest();
        client.bindCheckedSession("seed", kOwn);
        client.loadReceivedLedger("");
        ArchipelagoClient::ingestItemReceivedForTest(idOf(item), senderSlot);
        client.pumpReceipts();
    }
    ~Session() { ArchipelagoClient::resetSessionForTest(); }
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;
    Session(Session&&) = delete;
    Session& operator=(Session&&) = delete;
};

template <usize N> void spawnAll(std::array<PlayerRuntime, N>& players) {
    for (usize i = 0; i < N; ++i) {
        players[i].actor.spawn(static_cast<s32>(i), players[i].actor.save(), nullptr, Vec3{0.0f},
                               0.0f);
    }
}
} // namespace

TEST_CASE("applying an item reports its priority from the item table",
          "[archipelago][receipts][applier][item-message]") {
    CharacterSave save;
    save.progress().health = 100;
    const std::array<ReceivedRecipient, 1> recipients{ReceivedRecipient{&save, 0, true}};
    const ClassDataSet classes;
    const auto key = applyReceivedItem(recipients, PendingItem{idOf("Key"), false}, classes, true);
    CHECK(key.priority == ArchipelagoClient::getItemMapping("Key")->priority);
    const auto shard = applyReceivedItem(recipients, PendingItem{archipelago::kShardItemBase, true},
                                         classes, true);
    CHECK(shard.priority == ItemPriority::Progression);
    const auto unknown = applyReceivedItem(recipients, PendingItem{999999, false}, classes, true);
    CHECK(unknown.priority == ItemPriority::Filler);
}

TEST_CASE("one message names the sender, however many members took the item",
          "[archipelago][receipts][applier][item-message]") {
    const Session s("Key", 1);
    std::array<PlayerRuntime, 2> players;
    spawnAll(players);
    PartyHud hud;
    const ClassDataSet classes;
    applyPendingReceipts(players, hud, classes, true);
    REQUIRE(hud.receipts().log(0).count == 1); // the old per-player log still gets both lines
    REQUIRE(hud.receipts().log(1).count == 1);
    REQUIRE(hud.messages().count() == 1); // the shared panel says it once
    const auto& message = hud.messages().entry(0).message;
    CHECK(message.item == "Key");
    CHECK(message.sender == "Player 1");
    CHECK(message.receiver == "Player 2");
    CHECK(message.priority == ArchipelagoClient::getItemMapping("Key")->priority);
}

TEST_CASE("a vanilla session with no Archipelago client adds no message",
          "[archipelago][receipts][applier][item-message]") {
    ArchipelagoClient::resetSessionForTest(); // no active client, as in a vanilla game
    std::array<PlayerRuntime, 1> players;
    spawnAll(players);
    PartyHud hud;
    const ClassDataSet classes;
    applyPendingReceipts(players, hud, classes, true);
    CHECK(hud.messages().count() == 0);
}

TEST_CASE("an item received while briefly unauthenticated still names the Gauntlet player",
          "[archipelago][receipts][applier][item-message]") {
    ArchipelagoClient::resetSessionForTest();
    ArchipelagoClient client; // no own-slot override: not authenticated
    client.markActive();
    ArchipelagoClient::ingestItemClearForTest();
    client.bindCheckedSession("seed", kOwn);
    client.loadReceivedLedger("");
    ArchipelagoClient::ingestItemReceivedForTest(idOf("Key"), 1);
    client.pumpReceipts();
    std::array<PlayerRuntime, 1> players;
    spawnAll(players);
    PartyHud hud;
    const ClassDataSet classes;
    applyPendingReceipts(players, hud, classes, true);
    REQUIRE(hud.messages().count() == 1);
    CHECK(hud.messages().entry(0).message.receiver == "Player 2");
    ArchipelagoClient::resetSessionForTest();
}

TEST_CASE("an item from no known sender says another player sent it",
          "[archipelago][receipts][applier][item-message]") {
    const Session s("Key", -1);
    std::array<PlayerRuntime, 1> players;
    spawnAll(players);
    PartyHud hud;
    const ClassDataSet classes;
    applyPendingReceipts(players, hud, classes, true);
    REQUIRE(hud.messages().count() == 1);
    CHECK(hud.messages().entry(0).message.sender == "Another player");
}

TEST_CASE("an item from our own world names the Gauntlet player as sender",
          "[archipelago][receipts][applier][item-message]") {
    const Session s("Key", kOwn);
    std::array<PlayerRuntime, 1> players;
    spawnAll(players);
    PartyHud hud;
    const ClassDataSet classes;
    applyPendingReceipts(players, hud, classes, true);
    REQUIRE(hud.messages().count() == 1);
    CHECK(hud.messages().entry(0).message.sender == "Player 2");
    CHECK(hud.messages().entry(0).message.receiver == "Player 2");
}

TEST_CASE("an item nobody could take adds no message, and neither does a departed party",
          "[archipelago][receipts][applier][item-message]") {
    const Session s("Key", 1);
    std::array<PlayerRuntime, 1> players;
    players[0].departed = true; // nobody to give it to: the item stays queued
    PartyHud hud;
    const ClassDataSet classes;
    applyPendingReceipts(players, hud, classes, true);
    CHECK(hud.messages().count() == 0);
    // Now a member who cannot take it: the key ring is full, so it is dropped and not announced.
    players[0].departed = false;
    players[0].actor.save().progress().inventory.keys = 9;
    applyPendingReceipts(players, hud, classes, true);
    CHECK(hud.messages().count() == 0);
}

TEST_CASE("an item the server replays after a reconnect is announced once",
          "[archipelago][receipts][applier][item-message]") {
    Session s("Key", 1);
    std::array<PlayerRuntime, 1> players;
    spawnAll(players);
    PartyHud hud;
    const ClassDataSet classes;
    applyPendingReceipts(players, hud, classes, true);
    REQUIRE(hud.messages().count() == 1);
    // The server replays the whole list from position one: the ledger already processed
    // position 1, so the replayed Key queues nothing.
    ArchipelagoClient::ingestItemClearForTest();
    s.client.bindCheckedSession("seed", kOwn);
    ArchipelagoClient::ingestItemReceivedForTest(idOf("Key"), 1);
    s.client.pumpReceipts();
    applyPendingReceipts(players, hud, classes, true);
    CHECK(hud.messages().count() == 1);
}
