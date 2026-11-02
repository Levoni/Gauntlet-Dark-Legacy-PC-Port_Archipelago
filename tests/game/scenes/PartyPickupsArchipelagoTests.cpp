#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <iterator>
#include <memory>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/generators/catch_generators_range.hpp>

#include "engine/archipelago/ArchipelagoClient.h"
#include "engine/audio/AudioMixer.h"
#include "engine/core/Types.h"

#include "FakeRenderDevice.h"
#include "TestSupport.h"
#include "fixtures/NativeSoundBank.h"
#include "game/config/GameConfig.h"
#include "game/players/ItemPickup.h"
#include "game/players/NameCheats.h"
#include "game/screens/PartyPickups.h"
#include "game/screens/PlayScene.h"
#include "game/screens/PlayerPowerups.h"
#include "game/world/LevelCatalog.h"

namespace {

using namespace gdl;
using namespace gdl::game;
using gdl::archipelago::ArchipelagoClient;

struct Detections {
    ArchipelagoClient client;
    std::vector<int64_t> ids;
    Detections() {
        client.markActive();
        client.setArchipelagoModeSelected(true);
        ArchipelagoClient::ingestValidLocationsForTest("[25501, 25502]");
        ArchipelagoClient::setDetectionObserverForTest([this](int64_t id) { ids.push_back(id); });
    }
    ~Detections() { ArchipelagoClient::setDetectionObserverForTest({}); }
    Detections(const Detections&) = delete;
    Detections& operator=(const Detections&) = delete;
};

TEST_CASE("a crystal gate's location is detected the first time its count is reached",
          "[game][screens][pickups][archipelago]") {
    Detections seen;
    PartyPickups::noteCrystalGate(2, /*enough=*/false, /*alreadyEnough=*/false);
    CHECK(seen.ids.empty()); // not there yet
    PartyPickups::noteCrystalGate(2, true, false);
    CHECK(seen.ids == std::vector<int64_t>{25501}); // reached with this pickup
    PartyPickups::noteCrystalGate(2, true, true);
    CHECK(seen.ids == std::vector<int64_t>{25501}); // already reached before
    PartyPickups::noteCrystalGate(3, true, false);
    CHECK(seen.ids == (std::vector<int64_t>{25501, 25502}));
}

TEST_CASE("the first crystal gate and gates outside the seed detect nothing",
          "[game][screens][pickups][archipelago]") {
    Detections seen;
    PartyPickups::noteCrystalGate(1, true, false); // the town's 15: no location
    PartyPickups::noteCrystalGate(4, true, false); // not in this seed
    CHECK(seen.ids.empty());
}

TEST_CASE("with realm unlocks on the tower does not announce a reached crystal count",
          "[pickups][tower-crystals][archipelago]") {
    ArchipelagoClient client;
    client.markActive();
    client.setArchipelagoModeSelected(true);
    LevelWorld world;
    LevelFixtures fixtures;
    PartyHud hud;
    LevelSoundscape audio;
    const ClassDataSet classes;
    std::array<PlayerRuntime, 1> players;
    std::vector<usize> pages;
    PartyPickups::Services services{.world = world,
                                    .fixtures = fixtures,
                                    .hud = hud,
                                    .audio = audio,
                                    .classes = classes,
                                    .sounds = nullptr,
                                    .help = {},
                                    .openMessage = {},
                                    .challengeCoin = {}};
    services.openMessage = [&](std::string_view, usize page) {
        pages.push_back(page);
        return true;
    };
    constexpr usize kRealm = 2;
    const s32 needed = LevelTriggers::crystalsNeeded(kRealm);
    players[0].actor.save().character = 6;
    players[0].actor.save().progress().crystals[kRealm] = needed;

    SECTION("with the option off the count is announced as before") {
        REQUIRE(PartyPickups::announceTowerUnlock(players, services));
        CHECK(pages == std::vector<usize>{kRealm});
    }
    SECTION("with the option on the realm opens through its item and stays quiet") {
        REQUIRE(ArchipelagoClient::ingestSlotOptionForTest(ArchipelagoClient::kRealmUnlockItemsKey,
                                                           "true"));
        CHECK_FALSE(PartyPickups::announceTowerUnlock(players, services));
        CHECK(pages.empty());
        CHECK(players[0].actor.save().progress().crystals[kRealm] == needed);
    }
}

TEST_CASE("every gate maps to location 25500 plus the gate, except the first",
          "[game][screens][pickups][archipelago]") {
    const auto gate = GENERATE(Catch::Generators::range(1, 9));
    Detections seen;
    ArchipelagoClient::ingestValidLocationsForTest(
        "[25501,25502,25503,25504,25505,25506,25507,25508]");
    PartyPickups::noteCrystalGate(gate, false, false);
    PartyPickups::noteCrystalGate(gate, true, true);
    CHECK(seen.ids.empty());
    PartyPickups::noteCrystalGate(gate, true, false);
    if (gate == 1) {
        CHECK(seen.ids.empty());
    } else {
        CHECK(seen.ids == std::vector<int64_t>{static_cast<int64_t>(25500 + gate - 1)});
    }
}

} // namespace
