#include <catch2/catch_test_macros.hpp>

#include "engine/archipelago/ItemPriority.h"

using gdl::archipelago::ItemPriority;
using gdl::archipelago::kFlagProgression;
using gdl::archipelago::kFlagTrap;
using gdl::archipelago::kFlagUseful;
using gdl::archipelago::priorityFromFlags;

TEST_CASE("no classification flag is a filler item", "[archipelago][item-priority]") {
    CHECK(priorityFromFlags(0) == ItemPriority::Filler);
}

TEST_CASE("each single flag maps to its priority", "[archipelago][item-priority]") {
    CHECK(priorityFromFlags(kFlagProgression) == ItemPriority::Progression);
    CHECK(priorityFromFlags(kFlagUseful) == ItemPriority::Useful);
    CHECK(priorityFromFlags(kFlagTrap) == ItemPriority::Trap);
}

TEST_CASE("trap wins over progression, progression over useful", "[archipelago][item-priority]") {
    CHECK(priorityFromFlags(kFlagTrap | kFlagProgression | kFlagUseful) == ItemPriority::Trap);
    CHECK(priorityFromFlags(kFlagTrap | kFlagUseful) == ItemPriority::Trap);
    CHECK(priorityFromFlags(kFlagProgression | kFlagUseful) == ItemPriority::Progression);
}

TEST_CASE("unknown high bits do not change the priority", "[archipelago][item-priority]") {
    CHECK(priorityFromFlags(0b1000) == ItemPriority::Filler);
    CHECK(priorityFromFlags(0b1010) == ItemPriority::Useful);
}

TEST_CASE("the priority numbers match archipelago_items.json", "[archipelago][item-priority]") {
    CHECK(static_cast<int>(ItemPriority::Filler) == 0);
    CHECK(static_cast<int>(ItemPriority::Useful) == 1);
    CHECK(static_cast<int>(ItemPriority::Progression) == 2);
    CHECK(static_cast<int>(ItemPriority::Trap) == 3);
}
