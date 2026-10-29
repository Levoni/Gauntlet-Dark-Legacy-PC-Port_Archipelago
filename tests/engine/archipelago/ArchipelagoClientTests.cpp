#include <catch2/catch_test_macros.hpp>

#include "engine/archipelago/ArchipelagoClient.h"

using gdl::archipelago::ArchipelagoClient;

TEST_CASE("startup archipelago flag defaults false and is settable", "[archipelago]") {
    ArchipelagoClient client;
    CHECK_FALSE(client.archipelagoModeSelected());
    client.setArchipelagoModeSelected(true);
    CHECK(client.archipelagoModeSelected());
}

TEST_CASE("current() returns the active client or null", "[archipelago]") {
    auto* const before = ArchipelagoClient::current();
    {
        ArchipelagoClient client;
        client.markActive();
        CHECK(ArchipelagoClient::current() == &client);
    }
    // Destruction clears the active pointer.
    CHECK(ArchipelagoClient::current() == nullptr);
    (void)before;
}

TEST_CASE("destroying a non-active client leaves current() unchanged", "[archipelago]") {
    ArchipelagoClient active;
    active.markActive();
    {
        ArchipelagoClient other;
    }
    CHECK(ArchipelagoClient::current() == &active);
}

TEST_CASE("markActive() on another client replaces the first", "[archipelago]") {
    ArchipelagoClient second;
    {
        ArchipelagoClient first;
        first.markActive();
        second.markActive();
        CHECK(ArchipelagoClient::current() == &second);
    }
    // Destroying the no-longer-active first client must not clear the pointer.
    CHECK(ArchipelagoClient::current() == &second);
}

TEST_CASE("item mapping exposes a model record name for the visual swap", "[archipelago]") {
    const auto* gold = ArchipelagoClient::getItemMapping("Gold");
    REQUIRE(gold != nullptr);
    CHECK(gold->gameItemType == 1);  // kPowerup
    CHECK(gold->gameItemSubId == 1); // kGold
    CHECK_FALSE(gold->recordName.empty());
}

TEST_CASE("every mapped item has a non-empty record name", "[archipelago]") {
    for (const auto& [name, mapping] : ArchipelagoClient::getAllItemMappings()) {
        INFO("item " << name);
        CHECK_FALSE(mapping.recordName.empty());
    }
}
