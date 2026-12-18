#include <catch2/catch_test_macros.hpp>

#include "engine/archipelago/ProgressionItems.h"
#include "engine/archipelago/ReceivedLedger.h"

using namespace gdl::archipelago;

namespace {
constexpr int64_t kApple = 1010;

ReceivedLedger bound() {
    ReceivedLedger ledger;
    ledger.bindSession("seed", 1);
    return ledger;
}
} // namespace

TEST_CASE("a pending item keeps the slot of the player who sent it",
          "[archipelago][receipts][item-message]") {
    ReceivedLedger ledger = bound();
    REQUIRE(ledger.process({kApple, 1, 3}));
    const auto pending = ledger.takePending();
    REQUIRE(pending.size() == 1);
    CHECK(pending[0].senderSlot == 3);
}

TEST_CASE("a receipt without a sender has sender slot -1",
          "[archipelago][receipts][item-message]") {
    ReceivedLedger ledger = bound();
    REQUIRE(ledger.process({kApple, 1}));
    CHECK(ledger.takePending()[0].senderSlot == -1);
}

TEST_CASE("a flag item keeps its sender too", "[archipelago][receipts][item-message]") {
    ReceivedLedger ledger = bound();
    REQUIRE(ledger.process({kShardItemBase, 1, 2}));
    const auto pending = ledger.takePending();
    REQUIRE(pending.size() == 1);
    CHECK(pending[0].flagOnly);
    CHECK(pending[0].senderSlot == 2);
}

TEST_CASE("the sender slot survives saving and loading", "[archipelago][receipts][item-message]") {
    ReceivedLedger saved = bound();
    REQUIRE(saved.process({kApple, 1, 3}));
    ReceivedLedger loaded = bound();
    REQUIRE(loaded.loadJson(saved.toJson()));
    const auto pending = loaded.takePending();
    REQUIRE(pending.size() == 1);
    CHECK(pending[0].itemId == kApple);
    CHECK(pending[0].senderSlot == 3);
}

TEST_CASE("a malformed sender reads as unknown and keeps the rest of the ledger",
          "[archipelago][receipts][item-message]") {
    ReceivedLedger loaded = bound();
    REQUIRE(loaded.loadJson(R"({"seed":"seed","slot":1,"processed":2,"echoes":[],"pending":[)"
                            R"({"item":1010,"flagOnly":false,"sender":null},)"
                            R"({"item":1012,"flagOnly":false,"sender":"Alice"}]})"));
    const auto pending = loaded.takePending();
    REQUIRE(pending.size() == 2);
    CHECK(pending[0].senderSlot == -1);
    CHECK(pending[1].itemId == 1012);
    CHECK(pending[1].senderSlot == -1);
    CHECK(loaded.processed() == 2);
}

TEST_CASE("the ledger reports the slot it is bound to", "[archipelago][receipts][item-message]") {
    ReceivedLedger ledger;
    CHECK(ledger.slot() == -1);
    ledger.bindSession("seed", 3);
    CHECK(ledger.slot() == 3);
}

TEST_CASE("a ledger saved before senders were kept still loads",
          "[archipelago][receipts][item-message]") {
    ReceivedLedger loaded = bound();
    REQUIRE(loaded.loadJson(R"({"seed":"seed","slot":1,"processed":1,"echoes":[],)"
                            R"("pending":[{"item":1010,"flagOnly":false}]})"));
    const auto pending = loaded.takePending();
    REQUIRE(pending.size() == 1);
    CHECK(pending[0].itemId == kApple);
    CHECK(pending[0].senderSlot == -1);
}
