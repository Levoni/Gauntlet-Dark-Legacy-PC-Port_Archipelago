#include <catch2/catch_test_macros.hpp>

#include "engine/archipelago/ProgressionItems.h"

using namespace gdl::archipelago;

TEST_CASE("shardLocationId maps tower order to the mirror-shard block", "[archipelago][shard]") {
    REQUIRE(shardLocationId(1) == 25508);  // Town
    REQUIRE(shardLocationId(10) == 25517); // Underworld
    REQUIRE(shardLocationId(5) == 25512);  // Forest
    REQUIRE(shardLocationId(0) == 0);      // out of range
    REQUIRE(shardLocationId(11) == 0);     // out of range
}
