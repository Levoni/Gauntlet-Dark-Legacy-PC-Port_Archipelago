#include <catch2/catch_test_macros.hpp>

#include "game/hud/ItemMessagePanel.h"
#include "game/hud/PartyHud.h"

using namespace gdl::game;
using gdl::archipelago::ItemPriority;

namespace {
ItemMessagePanel::Message sample() {
    return {"Tester", "Alice", "Sword", ItemPriority::Trap};
}
} // namespace

TEST_CASE("the message panel ages on the receipt step and clears with the hud",
          "[game][party-hud][item-message]") {
    PartyHud hud;
    hud.messages().record(sample());
    REQUIRE(hud.messages().count() == 1);
    hud.stepReceipts(ItemMessagePanel::kLifetime - 1);
    REQUIRE(hud.messages().count() == 1);
    hud.stepReceipts(1);
    REQUIRE(hud.messages().count() == 0);

    hud.messages().record(sample());
    hud.clear();
    REQUIRE(hud.messages().count() == 0);
}

TEST_CASE("a negative or oversized step cannot wrap the message countdown",
          "[game][party-hud][item-message]") {
    PartyHud hud;
    hud.messages().record(sample());
    hud.stepReceipts(-4);
    REQUIRE(hud.messages().entry(0).ticksLeft == ItemMessagePanel::kLifetime);
    hud.stepReceipts(ItemMessagePanel::kLifetime + 1000);
    REQUIRE(hud.messages().count() == 0);
}

TEST_CASE("the old receipt log still ages beside the message panel",
          "[game][party-hud][item-message]") {
    PartyHud hud;
    hud.receipts().record(0, "Key", 1);
    hud.messages().record(sample());
    hud.stepReceipts(ItemReceiptLog::kLifetime + 1);
    REQUIRE(hud.receipts().log(0).count == 0);
    REQUIRE(hud.messages().count() == 0);
}
