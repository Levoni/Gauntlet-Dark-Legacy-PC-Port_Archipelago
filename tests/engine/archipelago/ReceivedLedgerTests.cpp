#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "engine/archipelago/ProgressionItems.h"
#include "engine/archipelago/ReceivedLedger.h"

using namespace gdl::archipelago;

namespace {
constexpr int64_t kApple = 1010;
constexpr int64_t kBanana = 1012;

ReceivedLedger bound() {
    ReceivedLedger ledger;
    ledger.bindSession("seed", 1);
    return ledger;
}
} // namespace

TEST_CASE("a new receipt is queued once", "[archipelago][receipts]") {
    ReceivedLedger ledger = bound();
    CHECK(ledger.process({kApple, 1}));
    const auto pending = ledger.takePending();
    REQUIRE(pending.size() == 1);
    CHECK(pending[0].itemId == kApple);
    CHECK_FALSE(pending[0].flagOnly);
    CHECK(ledger.takePending().empty());
}

TEST_CASE("a position already processed is a replay and queues nothing",
          "[archipelago][receipts]") {
    ReceivedLedger ledger = bound();
    for (int64_t position = 1; position <= 3; ++position) {
        CHECK(ledger.process({kApple, position}));
    }
    CHECK(ledger.takePending().size() == 3);
    for (int64_t position = 1; position <= 3; ++position) {
        CHECK_FALSE(ledger.process({kApple, position}));
    }
    CHECK(ledger.takePending().empty());
    CHECK(ledger.process({kBanana, 4}));
    CHECK(ledger.takePending().size() == 1);
}

TEST_CASE("a flag item queues a card-only entry", "[archipelago][receipts]") {
    ReceivedLedger ledger = bound();
    REQUIRE(ledger.process({kShardItemBase, 1}));
    const auto pending = ledger.takePending();
    REQUIRE(pending.size() == 1);
    CHECK(pending[0].flagOnly);
}

TEST_CASE("an expected echo swallows the next receipt of that item exactly once",
          "[archipelago][receipts]") {
    ReceivedLedger ledger = bound();
    ledger.noteObtained(kApple);
    CHECK(ledger.echoCount(kApple) == 1);
    CHECK_FALSE(ledger.process({kApple, 1}));
    CHECK(ledger.echoCount(kApple) == 0);
    CHECK(ledger.takePending().empty());
    CHECK(ledger.process({kApple, 2})); // a second Apple is a real one
    CHECK(ledger.takePending().size() == 1);
}

TEST_CASE("an expected echo is only for its own item", "[archipelago][receipts]") {
    ReceivedLedger ledger = bound();
    ledger.noteObtained(kApple);
    CHECK(ledger.process({kBanana, 1}));
    CHECK(ledger.echoCount(kApple) == 1);
}

TEST_CASE("the position advances even when an echo is swallowed", "[archipelago][receipts]") {
    ReceivedLedger ledger = bound();
    ledger.noteObtained(kApple);
    ledger.process({kApple, 1});
    CHECK(ledger.processed() == 1);
    CHECK_FALSE(ledger.process({kApple, 1}));
}

TEST_CASE("a flag item records no expected echo", "[archipelago][receipts]") {
    ReceivedLedger ledger = bound();
    ledger.noteObtained(kShardItemBase);
    CHECK(ledger.echoCount(kShardItemBase) == 0);
}

TEST_CASE("the ledger round-trips through json", "[archipelago][receipts]") {
    ReceivedLedger saved = bound();
    saved.process({kApple, 1});
    saved.process({kShardItemBase, 2});
    saved.noteObtained(kBanana);

    ReceivedLedger loaded = bound();
    REQUIRE(loaded.loadJson(saved.toJson()));
    CHECK(loaded.processed() == 2);
    CHECK(loaded.echoCount(kBanana) == 1);
    const auto pending = loaded.takePending();
    REQUIRE(pending.size() == 2);
    CHECK(pending[0].itemId == kApple);
    CHECK(pending[1].flagOnly);
    CHECK_FALSE(loaded.process({kApple, 1})); // still a replay after the reload
}

TEST_CASE("a payload from another seed or slot is rejected", "[archipelago][receipts]") {
    ReceivedLedger saved = bound();
    saved.process({kApple, 1});

    ReceivedLedger otherSeed;
    otherSeed.bindSession("other", 1);
    CHECK_FALSE(otherSeed.loadJson(saved.toJson()));
    CHECK(otherSeed.processed() == 0);

    ReceivedLedger otherSlot;
    otherSlot.bindSession("seed", 2);
    CHECK_FALSE(otherSlot.loadJson(saved.toJson()));
}

TEST_CASE("binding a different session clears the ledger", "[archipelago][receipts]") {
    ReceivedLedger ledger = bound();
    ledger.process({kApple, 1});
    ledger.noteObtained(kBanana);
    ledger.bindSession("seed", 1); // same identity: kept
    CHECK(ledger.processed() == 1);
    ledger.bindSession("other", 1);
    CHECK(ledger.processed() == 0);
    CHECK(ledger.echoCount(kBanana) == 0);
    CHECK(ledger.takePending().empty());
}

TEST_CASE("an unparseable payload leaves the ledger untouched", "[archipelago][receipts]") {
    ReceivedLedger ledger = bound();
    ledger.process({kApple, 1});
    CHECK_FALSE(ledger.loadJson("not json"));
    CHECK_FALSE(ledger.loadJson(R"({"seed":"seed","slot":1,"processed":"x"})"));
    CHECK(ledger.processed() == 1);
}
