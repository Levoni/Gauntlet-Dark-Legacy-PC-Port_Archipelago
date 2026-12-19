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
#include "game/characters/NameCheats.h"
#include "game/config/GameConfig.h"
#include "game/level/LevelCatalog.h"
#include "game/party/PartyPickups.h"
#include "game/party/PlayerPowerups.h"
#include "game/players/ItemPickup.h"
#include "game/scenes/PlayScene.h"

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
    const Detections seen;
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

/** The real LEVELG1 or LEVELG3 loaded in Archipelago mode with one floor location assigned
 * @p item. Records every location check the game sends. Skips without the game data. */
struct FloorLocation {
    ArchipelagoClient client;
    test::FakeRenderDevice device;
    LevelWorld world;
    std::vector<int64_t> sent;

    FloorLocation(std::string_view level, int64_t locationId, std::string_view item,
                  std::string_view toggleKey = {}, bool connected = true) {
        const auto root = test::assetOrSkip("LEVELS/LEVELG1/WORLDS.PS2")
                              .parent_path()
                              .parent_path()
                              .parent_path();
        ArchipelagoClient::resetSessionForTest();
        client.markActive();
        client.setArchipelagoModeSelected(true);
        client.setOwnSlotForTest(ArchipelagoClient::kTestOwnSlot);
        if (connected) {
            client.setConnectStateForTest(ArchipelagoClient::ConnectState::Ready);
        }
        if (!toggleKey.empty()) {
            ArchipelagoClient::ingestSlotOptionForTest(toggleKey, "true");
        }
        ArchipelagoClient::ingestValidLocationsForTest("[" + std::to_string(locationId) + "]");
        client.cacheAssignmentForTest(locationId, std::string(item));
        client.setSendObserverForTest([this](int64_t id) { sent.push_back(id); });
        LevelCatalog catalog;
        REQUIRE(catalog.load(root));
        REQUIRE(world.load(device, root, *catalog.byName(level)));
    }
    ~FloorLocation() { ArchipelagoClient::resetSessionForTest(); }
    FloorLocation(const FloorLocation&) = delete;
    FloorLocation& operator=(const FloorLocation&) = delete;

    /** The placed pickup standing for layout instance @p instance. */
    usize pickupOf(s32 instance) const {
        const PlacedItems& placed = world.placedItems();
        for (usize i = 0; i < placed.size(); ++i) {
            if (placed.item(i).instance == instance) {
                return i;
            }
        }
        FAIL_CHECK("no placed pickup for layout instance " << instance);
        return placed.size();
    }

    /** One character carrying @p keys keys stands on placed pickup @p item; the party collects.
     * Returns whether the pickup was taken. */
    bool collectAt(usize item, s32 keys = 0) {
        world.setPlayerCount(1); // location pickups are shown by party size
        std::array<PlayerRuntime, 1> players;
        players[0].actor.spawn(0, {}, nullptr, world.placedItems().item(item).position, 0);
        players[0].actor.save().progress().inventory.keys = keys;
        LevelFixtures fixtures;
        PartyHud hud;
        LevelSoundscape audio;
        const ClassDataSet classes;
        const PartyPickups::Services services{.world = world,
                                              .fixtures = fixtures,
                                              .hud = hud,
                                              .audio = audio,
                                              .classes = classes,
                                              .sounds = nullptr,
                                              .help = {},
                                              .openMessage = {},
                                              .challengeCoin = {}};
        PartyPickups pickups;
        pickups.collect(device, players, services);
        return world.placedItems().item(item).taken;
    }
};

constexpr s32 kFieldsRunestone = 466;
constexpr s32 kFieldsGargoyleKey = 465;
constexpr s32 kCemetaryLegend = 441;

TEST_CASE("a runestone location swapped to a Key Ring reports its check when taken",
          "[pickups][archipelago][location-check][runestone][assets]") {
    FloorLocation g1("G1", 62, "Key Ring");
    const usize item = g1.pickupOf(kFieldsRunestone);
    REQUIRE(g1.world.placedItems().item(item).name == "KEYRING");
    CHECK(g1.sent.empty()); // lying on the floor reports nothing
    CHECK(g1.collectAt(item));
    CHECK(g1.sent == std::vector<int64_t>{62});
}

TEST_CASE("a runestone location swapped to Gold reports its check when taken",
          "[pickups][archipelago][location-check][runestone][assets]") {
    FloorLocation g1("G1", 62, "Gold");
    const usize item = g1.pickupOf(kFieldsRunestone);
    REQUIRE(g1.world.placedItems().item(item).name == "TREAS_GOLD");
    CHECK(g1.collectAt(item));
    CHECK(g1.sent == std::vector<int64_t>{62});
}

TEST_CASE("a runestone location swapped to an ordinary item still reports exactly once",
          "[pickups][archipelago][location-check][runestone][assets]") {
    FloorLocation g1("G1", 62, "Red Potion"); // food is refused at full health, a potion is kept
    const usize item = g1.pickupOf(kFieldsRunestone);
    CHECK(g1.collectAt(item));
    CHECK(g1.sent == std::vector<int64_t>{62});
}

TEST_CASE("a Key Ring location that is refused reports nothing until it is taken",
          "[pickups][archipelago][location-check][runestone][assets]") {
    FloorLocation g1("G1", 62, "Key Ring");
    const usize item = g1.pickupOf(kFieldsRunestone);
    CHECK_FALSE(g1.collectAt(item, /*keys=*/9)); // a full ring of keys cannot take more
    CHECK(g1.sent.empty());
    CHECK(g1.collectAt(item, /*keys=*/0));
    CHECK(g1.sent == std::vector<int64_t>{62});
}

TEST_CASE("a Key Ring location taken while not connected still gives the item and sends nothing",
          "[pickups][archipelago][location-check][runestone][assets]") {
    FloorLocation g1("G1", 62, "Key Ring", {}, /*connected=*/false);
    const usize item = g1.pickupOf(kFieldsRunestone);
    CHECK(g1.collectAt(item));
    CHECK(g1.sent.empty());
}

TEST_CASE("a gargoyle key location swapped to a Key Ring reports its check when taken",
          "[pickups][archipelago][location-check][gargoyle][assets]") {
    FloorLocation g1("G1", 64, "Key Ring", ArchipelagoClient::kGargoyleKeyRandomizationKey);
    const usize item = g1.pickupOf(kFieldsGargoyleKey);
    REQUIRE(g1.world.placedItems().item(item).name == "KEYRING");
    CHECK(g1.collectAt(item));
    CHECK(g1.sent == std::vector<int64_t>{64});
}

TEST_CASE("a legend location swapped to a Key Ring reports its check when taken",
          "[pickups][archipelago][location-check][legend][assets]") {
    FloorLocation g3("G3", 1077, "Key Ring", ArchipelagoClient::kLegendRandomizationKey);
    const usize item = g3.pickupOf(kCemetaryLegend);
    REQUIRE(g3.world.placedItems().item(item).name == "KEYRING");
    CHECK(g3.collectAt(item));
    CHECK(g3.sent == std::vector<int64_t>{1077});
}

TEST_CASE("ordinary floor gold that is not a location reports nothing",
          "[pickups][archipelago][location-check][assets]") {
    FloorLocation g1("G1", 62, "Key Ring");
    const auto& records = g1.world.layout().itemInfos();
    const auto record = std::ranges::find_if(records, [](const ItemInfo& info) {
        return info.type == ItemInfo::kPowerup && info.name == "TREAS_GOLD";
    });
    REQUIRE(record != records.end());
    const Vec3 spot{10.7f, 10.2f, -60.5f};
    REQUIRE(g1.world.placeItemRecord(
        g1.device, static_cast<s32>(std::distance(records.begin(), record)), spot, 10));
    const usize item = g1.world.placedItems().size() - 1;
    CHECK(g1.collectAt(item));
    CHECK(g1.sent.empty());
}

} // namespace
