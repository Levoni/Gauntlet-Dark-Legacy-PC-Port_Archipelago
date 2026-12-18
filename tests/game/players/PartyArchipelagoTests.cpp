#include <cstdint>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "engine/archipelago/ArchipelagoClient.h"

#include "game/characters/CharacterSave.h"
#include "game/characters/Party.h"

namespace {

using namespace gdl;
using namespace gdl::game;
using gdl::archipelago::ArchipelagoClient;

/** An active client in Archipelago mode that records the locations it detects. */
struct Detections {
    ArchipelagoClient client;
    std::vector<int64_t> ids;
    explicit Detections(bool modeSelected = true) {
        client.markActive();
        client.setArchipelagoModeSelected(modeSelected);
        ArchipelagoClient::ingestValidLocationsForTest("[63]");
        ArchipelagoClient::setDetectionObserverForTest([this](int64_t id) { ids.push_back(id); });
    }
    ~Detections() { ArchipelagoClient::setDetectionObserverForTest({}); }
    Detections(const Detections&) = delete;
    Detections& operator=(const Detections&) = delete;
};

std::vector<PartyMember> twoMembers() {
    std::vector<PartyMember> party(2);
    party[1].player = 1;
    return party;
}

TEST_CASE("beating a level with someone standing detects its location",
          "[game][players][archipelago]") {
    Detections seen;
    auto party = twoMembers();
    party[0].fallen = true; // one is enough
    CHECK(recordLevelBeaten(party, 7, 0, 0, 0) == 1);
    CHECK(seen.ids == std::vector<int64_t>{63});
}

TEST_CASE("a party of the fallen beats nothing and detects nothing",
          "[game][players][archipelago]") {
    const Detections seen;
    auto party = twoMembers();
    party[0].fallen = true;
    party[1].fallen = true;
    CHECK(recordLevelBeaten(party, 7, 0, 0, 0) == 0);
    CHECK(seen.ids.empty());
}

TEST_CASE("levels outside the seed or the 51 detect nothing", "[game][players][archipelago]") {
    const Detections seen;
    auto party = twoMembers();
    recordLevelBeaten(party, 7, 2, 0, 0);  // the cemetery: not in this seed
    recordLevelBeaten(party, 12, 0, 0, 0); // a secret level
    recordLevelBeaten(party, 13, 0, 0, 0); // the tower
    CHECK(seen.ids.empty());
}

TEST_CASE("without Archipelago mode a beaten level detects nothing",
          "[game][players][archipelago]") {
    const Detections seen(false);
    auto party = twoMembers();
    CHECK(recordLevelBeaten(party, 7, 0, 0, 0) == 2);
    CHECK(seen.ids.empty());
}

TEST_CASE("a level beaten twice is reported twice with the same id",
          "[game][players][archipelago]") {
    Detections seen;
    auto party = twoMembers();
    recordLevelBeaten(party, 7, 0, 0, 0);
    recordLevelBeaten(party, 7, 0, 0, 0);
    CHECK(seen.ids == std::vector<int64_t>{63, 63});
}

} // namespace
