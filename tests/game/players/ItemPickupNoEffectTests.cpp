#include <algorithm>

#include <catch2/catch_test_macros.hpp>

#include "engine/core/Types.h"

#include "game/characters/Progression.h"
#include "game/players/ItemPickup.h"

namespace {

using namespace gdl;
using namespace gdl::game;
using Outcome = ItemTaking::Outcome;

/** An offer whose amount, flags and strength would matter to any other kind. */
ItemOffer noEffect() {
    return ItemOffer{static_cast<s32>(ItemKind::NoEffect), 7, 3U, 2.0f};
}

TEST_CASE("a no-effect pickup is taken, silent but for one sound, and shows nothing",
          "[game][players][items][no-effect]") {
    CharacterSave save;
    const ItemTaking taking = takeItem(save, noEffect());
    CHECK(taking.outcome == Outcome::Taken);
    CHECK(taking.took());
    CHECK(taking.left == 0);
    CHECK(taking.count == 0);
    CHECK(taking.card.empty());
    CHECK(taking.sound == "S_PICKUPMAGIC");
    CHECK(taking.message == -1);
    CHECK_FALSE(taking.ate);
    CHECK_FALSE(taking.hurt);
}

TEST_CASE("a no-effect pickup grants nothing", "[game][players][items][no-effect]") {
    CharacterSave save;
    save.gold = 100;
    save.progress().inventory.keys = 2;
    const s32 health = save.health();
    const s32 goldFound = save.progress().lifetime.goldFound;
    const auto runes = save.progress().relics.runes;
    const auto pieces = save.progress().relics.gargoylePieces;

    takeItem(save, noEffect());

    CHECK(save.gold == 100);
    CHECK(save.progress().lifetime.goldFound == goldFound);
    CHECK(save.progress().inventory.keys == 2);
    CHECK(save.progress().inventory.potions.empty());
    CHECK(std::ranges::none_of(save.progress().inventory.powerups,
                               [](const PowerupSlot& slot) { return slot.held(); }));
    CHECK(save.health() == health);
    CHECK(save.progress().relics.runes == runes);
    CHECK(save.progress().relics.gargoylePieces == pieces);
}

TEST_CASE("a no-effect pickup is taken even when everything is full",
          "[game][players][items][no-effect]") {
    CharacterSave save;
    save.gold = 99999;
    save.progress().inventory.keys = Inventory::kMostKeys;
    const ItemTaking taking = takeItem(save, noEffect());
    CHECK(taking.outcome == Outcome::Taken);
    CHECK(save.gold == 99999);
    CHECK(save.progress().inventory.keys == Inventory::kMostKeys);
}

TEST_CASE("kinds past the no-effect pickup are still not carried",
          "[game][players][items][no-effect]") {
    CharacterSave save;
    CHECK(takeItem(save, ItemOffer{static_cast<s32>(ItemKind::NoEffect) + 1, 1, 0, 0.0f}).outcome ==
          Outcome::NotCarried);
}

} // namespace
