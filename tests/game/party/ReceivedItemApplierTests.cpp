#include <array>
#include <cstdint>

#include <catch2/catch_test_macros.hpp>

#include "engine/archipelago/ArchipelagoClient.h"
#include "engine/archipelago/ProgressionItems.h"
#include "engine/archipelago/ReceivedLedger.h"

#include "game/characters/CharacterSave.h"
#include "game/characters/ClassData.h"
#include "game/hud/ItemReceiptLog.h"
#include "game/party/ReceivedItemApplier.h"

namespace {
using namespace gdl;
using namespace gdl::game;
using gdl::archipelago::ArchipelagoClient;
using gdl::archipelago::PendingItem;

int64_t idOf(const char* name) {
    const auto* mapping = ArchipelagoClient::getItemMapping(name);
    REQUIRE(mapping != nullptr);
    return mapping->archipelagoId;
}

/** Two characters, the first standing and the second fallen unless told otherwise. */
struct Pair {
    CharacterSave a;
    CharacterSave b;
    std::array<ReceivedRecipient, 2> recipients;
    ClassDataSet classes;
    explicit Pair(bool secondStanding = false) {
        a.progress().health = 100;
        b.progress().health = 100;
        recipients = {ReceivedRecipient{&a, 0, true}, ReceivedRecipient{&b, 1, secondStanding}};
    }
    ReceivedApplication apply(int64_t itemId, bool flagOnly = false) {
        return applyReceivedItem(recipients, PendingItem{itemId, flagOnly}, classes, true);
    }
};
} // namespace

TEST_CASE("the trap item ids match the item table", "[archipelago][receipts][applier]") {
    CHECK(idOf("Time Bomb") == 1070);
    CHECK(idOf("Death") == 1071);
    CHECK(idOf("Rotten Apple") == 1016);
}

TEST_CASE("a Key goes to every recipient, standing or fallen", "[archipelago][receipts][applier]") {
    Pair pair;
    const auto done = pair.apply(idOf("Key"));
    CHECK(pair.a.progress().inventory.keys == 1);
    CHECK(pair.b.progress().inventory.keys == 1);
    CHECK(done.applied == 2);
    CHECK(done.dropped == 0);
}

TEST_CASE("food reaches only standing recipients", "[archipelago][receipts][applier]") {
    Pair pair; // the second is fallen
    const auto done = pair.apply(idOf("Apple"));
    CHECK(pair.a.progress().health == 125);
    CHECK(pair.b.progress().health == 100);
    CHECK(done.applied == 1);
    CHECK(done.dropped == 1);
}

TEST_CASE("an item that cannot be taken is dropped for that recipient",
          "[archipelago][receipts][applier]") {
    Pair pair(/*secondStanding=*/true);
    pair.a.progress().inventory.keys = 9; // a full ring of keys
    const auto done = pair.apply(idOf("Key"));
    CHECK(pair.a.progress().inventory.keys == 9);
    CHECK(pair.b.progress().inventory.keys == 1);
    CHECK(done.applied == 1);
    CHECK(done.dropped == 1);
}

TEST_CASE("a Rotten Apple hurts but never takes the last point of health",
          "[archipelago][receipts][applier]") {
    Pair pair(true);
    pair.b.progress().health = 10;
    pair.apply(idOf("Rotten Apple"));
    CHECK(pair.a.progress().health < 100);
    CHECK(pair.a.progress().health >= 1);
    CHECK(pair.b.progress().health == 1);
}

TEST_CASE("a Death or Time Bomb from another player is a Rotten Apple",
          "[archipelago][receipts][applier]") {
    for (const char* trap : {"Death", "Time Bomb"}) {
        Pair pair(true);
        pair.apply(idOf(trap));
        CHECK(pair.a.progress().health < 100);
        CHECK(pair.a.progress().health >= 1);
        CHECK(pair.b.progress().health < 100);
    }
}

TEST_CASE("a fallen recipient takes no trap damage", "[archipelago][receipts][applier]") {
    Pair pair; // the second is fallen
    pair.apply(idOf("Death"));
    CHECK(pair.b.progress().health == 100);
}

TEST_CASE("only progression items show a card", "[archipelago][receipts][applier]") {
    Pair pair(true);
    const auto rune = pair.apply(idOf("Rune D1"));
    CHECK(rune.applied == 2);
    CHECK(rune.carded.size() == 2);
    CHECK_FALSE(rune.card.empty());

    Pair legend(true);
    const auto scimitar = legend.apply(idOf("Legend Scimitar"));
    CHECK(scimitar.applied == 2);
    CHECK(scimitar.carded.empty());

    Pair plain(true);
    CHECK(plain.apply(idOf("Key")).carded.empty());
}

TEST_CASE("a flag item shows a card to everyone and changes no save",
          "[archipelago][receipts][applier]") {
    Pair pair; // the second is fallen: the card goes to both
    const auto done = pair.apply(archipelago::kShardItemBase, /*flagOnly=*/true);
    CHECK(done.carded.size() == 2);
    CHECK_FALSE(done.card.empty());
    CHECK(done.applied == 0);
    CHECK(pair.a.progress().health == 100);
    CHECK(pair.a.progress().inventory.keys == 0);
}

TEST_CASE("an unknown item id does nothing", "[archipelago][receipts][applier]") {
    Pair pair(true);
    const auto done = pair.apply(999999);
    CHECK(done.applied == 0);
    CHECK(done.carded.empty());
    CHECK(pair.a.progress().inventory.keys == 0);
}

TEST_CASE("a received item also reaches the level-start image, food excepted",
          "[archipelago][receipts][applier]") {
    Pair pair(true);
    CharacterSave entryA;
    entryA.progress().health = 100;
    pair.recipients[0].entry = &entryA;

    pair.apply(idOf("Key"));
    CHECK(pair.a.progress().inventory.keys == 1);
    CHECK(entryA.progress().inventory.keys == 1);

    pair.apply(idOf("Apple"));
    CHECK(pair.a.progress().health == 125);
    CHECK(entryA.progress().health == 100); // food is only a health change
}

TEST_CASE("pending receipts go to every member who has not departed",
          "[archipelago][receipts][applier]") {
    ArchipelagoClient::resetSessionForTest();
    ArchipelagoClient client;
    client.markActive();
    ArchipelagoClient::ingestItemClearForTest();
    client.bindCheckedSession("seed", 1);
    client.loadReceivedLedger("");
    ArchipelagoClient::ingestItemReceivedForTest(idOf("Key"));
    client.pumpReceipts();

    std::array<PlayerRuntime, 2> players;
    players[1].departed = true;
    PartyHud hud;
    const ClassDataSet classes;
    applyPendingReceipts(players, hud, classes, true);

    CHECK(players[0].actor.save().progress().inventory.keys == 1);
    CHECK(players[0].entrySave.progress().inventory.keys == 1);
    CHECK(players[1].actor.save().progress().inventory.keys == 0);
    CHECK(client.takePendingItems().empty()); // drained
    ArchipelagoClient::resetSessionForTest();
}

TEST_CASE("pending receipts stay queued while nobody can take them",
          "[archipelago][receipts][applier]") {
    ArchipelagoClient::resetSessionForTest();
    ArchipelagoClient client;
    client.markActive();
    ArchipelagoClient::ingestItemClearForTest();
    client.bindCheckedSession("seed", 1);
    client.loadReceivedLedger("");
    ArchipelagoClient::ingestItemReceivedForTest(idOf("Key"));
    client.pumpReceipts();

    std::array<PlayerRuntime, 1> players;
    players[0].departed = true;
    PartyHud hud;
    const ClassDataSet classes;
    applyPendingReceipts(players, hud, classes, true);

    CHECK(client.takePendingItems().size() == 1);
    ArchipelagoClient::resetSessionForTest();
}

TEST_CASE("an application names the item and the recipients it reached",
          "[archipelago][receipts][applier]") {
    Pair both(true);
    const auto key = both.apply(idOf("Key"));
    CHECK(key.name == "Key");
    CHECK(key.taken == std::vector<usize>{0, 1});

    Pair full(true);
    full.a.progress().inventory.keys = 9; // a full ring of keys takes no more
    const auto partial = full.apply(idOf("Key"));
    CHECK(partial.applied == 1);
    CHECK(partial.taken == std::vector<usize>{1}); // recipient 0 could not take it

    Pair none(true);
    none.a.progress().inventory.keys = 9;
    none.b.progress().inventory.keys = 9;
    const auto lost = none.apply(idOf("Key"));
    CHECK(lost.applied == 0);
    CHECK(lost.taken.empty());

    // A flag item reaches everyone, even the fallen recipient.
    Pair pair; // the second is fallen
    const auto shard = pair.apply(archipelago::kShardItemBase, /*flagOnly=*/true);
    CHECK(shard.name == "Mirror Shard - Town");
    CHECK(shard.taken == std::vector<usize>{0, 1});

    // An id the table does not know has no name and reaches nobody.
    const auto unknown = pair.apply(999999);
    CHECK(unknown.name.empty());
    CHECK(unknown.taken.empty());
}

TEST_CASE("a receipt the applier grants is written to that player's log",
          "[archipelago][receipts][applier]") {
    ArchipelagoClient::resetSessionForTest();
    ArchipelagoClient client;
    client.markActive();
    ArchipelagoClient::ingestItemClearForTest();
    client.bindCheckedSession("seed", 1);
    client.loadReceivedLedger("");
    ArchipelagoClient::ingestItemReceivedForTest(idOf("Key"));
    client.pumpReceipts();

    std::array<PlayerRuntime, 2> players;
    players[0].actor.spawn(0, players[0].actor.save(), nullptr, Vec3{0.0f}, 0.0f);
    players[1].actor.spawn(1, players[1].actor.save(), nullptr, Vec3{0.0f}, 0.0f);
    PartyHud hud;
    const ClassDataSet classes;
    applyPendingReceipts(players, hud, classes, true);

    REQUIRE(hud.receipts().log(0).count == 1);
    CHECK(hud.receipts().log(0).entries[0].name == "Key");
    CHECK(hud.receipts().log(0).entries[0].ticksLeft == ItemReceiptLog::kLifetime);
    REQUIRE(hud.receipts().log(1).count == 1); // the second member took it too
    ArchipelagoClient::resetSessionForTest();
}

TEST_CASE("a receipt nobody could take is not logged, and neither is a departed member's",
          "[archipelago][receipts][applier]") {
    ArchipelagoClient::resetSessionForTest();
    ArchipelagoClient client;
    client.markActive();
    ArchipelagoClient::ingestItemClearForTest();
    client.bindCheckedSession("seed", 1);
    client.loadReceivedLedger("");
    ArchipelagoClient::ingestItemReceivedForTest(idOf("Key"));
    client.pumpReceipts();

    std::array<PlayerRuntime, 1> players;
    players[0].departed = true; // nobody to give it to
    PartyHud hud;
    const ClassDataSet classes;
    applyPendingReceipts(players, hud, classes, true);
    CHECK(hud.receipts().log(0).count == 0);

    // Now a member who cannot take it: the key ring is full, so it is dropped and not logged.
    players[0].departed = false;
    players[0].actor.save().progress().inventory.keys = 9;
    applyPendingReceipts(players, hud, classes, true);
    CHECK(hud.receipts().log(0).count == 0);
    ArchipelagoClient::resetSessionForTest();
}
