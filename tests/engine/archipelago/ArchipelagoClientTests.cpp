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
    CHECK(ArchipelagoClient::current() == nullptr);
    {
        ArchipelagoClient client;
        client.markActive();
        CHECK(ArchipelagoClient::current() == &client);
    }
    // Destruction clears the active pointer.
    CHECK(ArchipelagoClient::current() == nullptr);
}
