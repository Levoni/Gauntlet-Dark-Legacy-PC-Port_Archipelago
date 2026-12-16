#include <catch2/catch_test_macros.hpp>

#include "engine/archipelago/ApEndpoint.h"

using gdl::archipelago::ap::endpointUrl;
using gdl::archipelago::ap::parseEndpoint;

TEST_CASE("an empty address means the public server", "[archipelago][ap][endpoint]") {
    const auto endpoint = parseEndpoint("");
    CHECK(endpoint.hostPort == "archipelago.gg:38281");
    CHECK_FALSE(endpoint.secure.has_value());
}

TEST_CASE("an address without a port gets the default port", "[archipelago][ap][endpoint]") {
    CHECK(parseEndpoint("example.org").hostPort == "example.org:38281");
}

TEST_CASE("an address with a port is kept and tries wss first", "[archipelago][ap][endpoint]") {
    const auto endpoint = parseEndpoint("127.0.0.1:12345");
    CHECK(endpoint.hostPort == "127.0.0.1:12345");
    CHECK_FALSE(endpoint.secure.has_value());
}

TEST_CASE("an explicit scheme is honored and removed", "[archipelago][ap][endpoint]") {
    const auto plain = parseEndpoint("ws://example.org:1000");
    CHECK(plain.hostPort == "example.org:1000");
    REQUIRE(plain.secure.has_value());
    CHECK_FALSE(*plain.secure);

    const auto secure = parseEndpoint("wss://example.org");
    CHECK(secure.hostPort == "example.org:38281");
    REQUIRE(secure.secure.has_value());
    CHECK(*secure.secure);
}

TEST_CASE("endpointUrl builds the URL for the chosen scheme", "[archipelago][ap][endpoint]") {
    const auto endpoint = parseEndpoint("example.org:5");
    CHECK(endpointUrl(endpoint, true) == "wss://example.org:5");
    CHECK(endpointUrl(endpoint, false) == "ws://example.org:5");
}
