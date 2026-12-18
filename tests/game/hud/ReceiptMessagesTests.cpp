#include <catch2/catch_test_macros.hpp>

#include "engine/archipelago/ArchipelagoClient.h"
#include "engine/archipelago/ItemPriority.h"

#include "game/hud/ReceiptMessages.h"

namespace {
using namespace gdl::game;
using gdl::archipelago::ArchipelagoClient;
using gdl::archipelago::ItemPriority;
using gdl::archipelago::kFlagProgression;
using gdl::archipelago::kFlagTrap;
using gdl::archipelago::kFlagUseful;
using gdl::archipelago::LocationAssignment;
using gdl::archipelago::ap::Player;

constexpr int kOwn = 2;

PlayerRoster roster() {
    PlayerRoster players;
    players[1] = Player{0, 1, "alice-slot", "Alice", "Other"};
    players[2] = Player{0, 2, "tester", "Tester", "Gauntlet"};
    players[3] = Player{0, 3, "carol", "", "Other"};
    return players;
}
} // namespace

TEST_CASE("a player is named by alias, then slot name, then slot number", "[item-message]") {
    const PlayerRoster players = roster();
    CHECK(playerLabel(players, 1) == "Alice");
    CHECK(playerLabel(players, 3) == "carol");
    CHECK(playerLabel(players, 9) == "Player 9");
    CHECK(playerLabel({}, 4) == "Player 4");
}

TEST_CASE("a listed player with neither alias nor name is named by slot number", "[item-message]") {
    PlayerRoster players;
    players[5] = Player{0, 5, "", "", "Other"};
    CHECK(playerLabel(players, 5) == "Player 5");
}

TEST_CASE("no slot at all is another player", "[item-message]") {
    CHECK(playerLabel(roster(), -1) == "Another player");
}

TEST_CASE("collecting an item of our own world names the Gauntlet player on both ends",
          "[item-message]") {
    const auto* apple = ArchipelagoClient::getItemMapping("Apple");
    REQUIRE(apple != nullptr);
    // Flags that would say trap: the item table must win for our own items.
    const LocationAssignment assignment{"Apple", kOwn, kFlagTrap};
    const auto message = pickupMessage(assignment, kOwn, roster());
    CHECK(message.sender == "Tester");
    CHECK(message.receiver == "Tester");
    CHECK(message.item == "Apple");
    CHECK(message.priority == apple->priority);
}

TEST_CASE("collecting an item for another player names them as the receiver", "[item-message]") {
    const LocationAssignment assignment{"Sword", 1, kFlagProgression | kFlagUseful};
    const auto message = pickupMessage(assignment, kOwn, roster());
    CHECK(message.sender == "Tester");
    CHECK(message.receiver == "Alice");
    CHECK(message.item == "Sword");
    CHECK(message.priority == ItemPriority::Progression);
}

TEST_CASE("another player's item is colored from its flags", "[item-message]") {
    const PlayerRoster players = roster();
    CHECK(pickupMessage({"Sword", 1, 0}, kOwn, players).priority == ItemPriority::Filler);
    CHECK(pickupMessage({"Sword", 1, kFlagUseful}, kOwn, players).priority == ItemPriority::Useful);
    CHECK(pickupMessage({"Sword", 1, kFlagTrap | kFlagProgression}, kOwn, players).priority ==
          ItemPriority::Trap);
}

TEST_CASE("another player's item that shares a name with ours still uses its flags",
          "[item-message]") {
    // Another game can have an "Apple" too; only our own items take the item table's priority.
    const auto message = pickupMessage({"Apple", 1, kFlagTrap}, kOwn, roster());
    CHECK(message.priority == ItemPriority::Trap);
}

TEST_CASE("with no local slot, an unowned item is not treated as ours", "[item-message]") {
    // Both slots unknown: the item table must not be consulted as if the item were ours.
    const auto message = pickupMessage({"Apple", -1, kFlagTrap}, -1, roster());
    CHECK(message.priority == ItemPriority::Trap);
    CHECK(message.sender == "Another player");
}

TEST_CASE("an item of our own world that the table does not know uses its flags",
          "[item-message]") {
    const auto message = pickupMessage({"Mystery Item", kOwn, kFlagUseful}, kOwn, roster());
    CHECK(message.priority == ItemPriority::Useful);
    CHECK(message.receiver == "Tester");
}

TEST_CASE("a received item names its sender and the Gauntlet player", "[item-message]") {
    const auto message = receivedMessage(1, "Key", ItemPriority::Useful, kOwn, roster());
    CHECK(message.sender == "Alice");
    CHECK(message.receiver == "Tester");
    CHECK(message.item == "Key");
    CHECK(message.priority == ItemPriority::Useful);
}

TEST_CASE("a received item from our own world names the Gauntlet player as sender",
          "[item-message]") {
    const auto message = receivedMessage(kOwn, "Key", ItemPriority::Filler, kOwn, roster());
    CHECK(message.sender == "Tester");
    CHECK(message.receiver == "Tester");
}

TEST_CASE("a received item with no known sender says another player sent it", "[item-message]") {
    const auto message = receivedMessage(-1, "Key", ItemPriority::Filler, kOwn, roster());
    CHECK(message.sender == "Another player");
    CHECK(message.receiver == "Tester");
}

TEST_CASE("a sender missing from the player list is named by slot number", "[item-message]") {
    const auto message = receivedMessage(7, "Key", ItemPriority::Filler, kOwn, roster());
    CHECK(message.sender == "Player 7");
}
