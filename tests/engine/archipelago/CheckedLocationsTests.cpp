#include <catch2/catch_test_macros.hpp>

#include "engine/archipelago/CheckedLocations.h"

using namespace gdl::archipelago;

TEST_CASE("CheckedLocations records and dedupes ids for a session", "[archipelago][checked]") {
    CheckedLocations checked;
    checked.bindSession("seed-abc", 3);
    REQUIRE_FALSE(checked.has(42));
    REQUIRE(checked.add(42)); // first time: newly added
    REQUIRE(checked.has(42));
    REQUIRE_FALSE(checked.add(42)); // already present: not newly added
}

TEST_CASE("CheckedLocations round-trips through JSON for the same session",
          "[archipelago][checked]") {
    CheckedLocations a;
    a.bindSession("seed-abc", 3);
    a.add(1);
    a.add(25508);
    const std::string text = a.toJson();

    CheckedLocations b;
    b.bindSession("seed-abc", 3);
    REQUIRE(b.loadJson(text));
    REQUIRE(b.has(1));
    REQUIRE(b.has(25508));
}

TEST_CASE("CheckedLocations ignores a payload from a different session", "[archipelago][checked]") {
    CheckedLocations a;
    a.bindSession("seed-abc", 3);
    a.add(1);
    const std::string text = a.toJson();

    CheckedLocations other;
    other.bindSession("seed-xyz", 3);    // different seed
    REQUIRE_FALSE(other.loadJson(text)); // rejected: not this session
    REQUIRE_FALSE(other.has(1));
}

TEST_CASE("CheckedLocations rejects unparseable text and preserves prior ids",
          "[archipelago][checked]") {
    CheckedLocations c;
    c.bindSession("seed-abc", 3);
    c.add(7);
    REQUIRE_FALSE(c.loadJson("not json"));
    REQUIRE(c.has(7)); // prior state untouched on failure
}

TEST_CASE("CheckedLocations rejects a non-object root", "[archipelago][checked]") {
    CheckedLocations c;
    c.bindSession("seed-abc", 3);
    REQUIRE_FALSE(c.loadJson("[1,2,3]"));
}

TEST_CASE("CheckedLocations rejects a malformed locations element and leaves state intact",
          "[archipelago][checked]") {
    CheckedLocations c;
    c.bindSession("seed-abc", 3);
    c.add(7);
    REQUIRE_FALSE(c.loadJson(R"({"seed":"seed-abc","slot":3,"locations":["x"]})"));
    REQUIRE(c.has(7)); // prior state untouched on failure
}

TEST_CASE("CheckedLocations rejects a payload whose slot does not match",
          "[archipelago][checked]") {
    CheckedLocations a;
    a.bindSession("seed-abc", 3);
    a.add(1);
    const std::string text = a.toJson();

    CheckedLocations other;
    other.bindSession("seed-abc", 4); // same seed, different slot
    REQUIRE_FALSE(other.loadJson(text));
    REQUIRE_FALSE(other.has(1));
}
