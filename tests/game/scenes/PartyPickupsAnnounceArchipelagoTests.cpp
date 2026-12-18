#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "engine/archipelago/ArchipelagoClient.h"
#include "engine/core/Types.h"

#include "FakeRenderDevice.h"
#include "TestSupport.h"
#include "game/level/LevelCatalog.h"
#include "game/level/LevelTriggers.h"
#include "game/party/PartyPickups.h"
#include "game/players/PlayerActor.h"

// The in-level path (FR-023): the crystal that completes a gate outside the tower, with realm
// unlocks on, queues no "gate opened" scroll but still detects the gate's crystal location.

namespace {

using namespace gdl;
using namespace gdl::game;
using gdl::archipelago::ArchipelagoClient;

/** Holds the client for the test: Archipelago mode, every crystal location valid, and a log of
 * the locations detected. Created before anything reads the progression state. */
struct Seed {
    ArchipelagoClient client;
    std::vector<int64_t> detected;
    explicit Seed(bool realmOption) {
        client.markActive();
        client.setArchipelagoModeSelected(true);
        ArchipelagoClient::ingestValidLocationsForTest(
            "[25501,25502,25503,25504,25505,25506,25507,25508]");
        ArchipelagoClient::setDetectionObserverForTest(
            [this](int64_t id) { detected.push_back(id); });
        if (realmOption) {
            REQUIRE(ArchipelagoClient::ingestSlotOptionForTest(
                ArchipelagoClient::kRealmUnlockItemsKey, "true"));
        }
    }
    ~Seed() { ArchipelagoClient::setDetectionObserverForTest({}); }
    Seed(const Seed&) = delete;
    Seed& operator=(const Seed&) = delete;
};

/** A Town level (not the tower) with two characters; a GEMBLUE crystal that completes its
 * realm's gate for the first is dropped at their feet and collected. Skips without the assets. */
struct CrystalPickup {
    test::FakeRenderDevice device;
    LevelCatalog levels;
    LevelWorld world;
    LevelFixtures fixtures;
    PartyHud hud;
    LevelSoundscape audio;
    const ClassDataSet classes;
    std::array<PlayerRuntime, 2> players;
    std::vector<std::pair<std::string, usize>> messages;
    PartyPickups pickups;
    usize realm = 0;
    s32 wanted = 0;

    static std::filesystem::path root() {
        return test::assetOrSkip("LEVELS/LEVELG1/WORLDS.PS2")
            .parent_path()
            .parent_path()
            .parent_path();
    }

    CrystalPickup() {
        const std::filesystem::path assets = root();
        REQUIRE(levels.load(assets));
        REQUIRE(world.load(device, assets, *levels.byName("G1")));
        REQUIRE_FALSE(world.isTower());
        const Vec3 spot{10.7f, 10.2f, -60.5f}; // open ground
        CharacterSave second;
        second.character = 1;
        players[0].actor.spawn(0, CharacterSave{}, nullptr, spot, 0.0f);
        players[1].actor.spawn(1, second, nullptr, spot + Vec3{40.0f, 0.0f, 0.0f}, 0.0f);
        REQUIRE(world.placeItem(device, "GEMBLUE", spot));
        realm =
            static_cast<usize>(world.placedItems().item(world.placedItems().size() - 1).realm());
        REQUIRE(realm >= 2);
        REQUIRE(realm <= 8);
        wanted = LevelTriggers::crystalsNeeded(static_cast<s32>(realm));
        REQUIRE(wanted > 1);
        players[0].actor.save().progress().crystals[realm] = wanted - 1; // this one completes it
    }

    void collect() {
        const PartyPickups::Services services{.world = world,
                                              .fixtures = fixtures,
                                              .hud = hud,
                                              .audio = audio,
                                              .classes = classes,
                                              .sounds = nullptr,
                                              .help = [](s32, usize) { return true; },
                                              .openMessage =
                                                  [this](std::string_view name, usize index) {
                                                      messages.emplace_back(name, index);
                                                      return false;
                                                  },
                                              .challengeCoin = {}};
        pickups.collect(device, players, services);
    }
};

TEST_CASE("with realm unlocks off the crystal that completes a gate in a level announces it",
          "[game][screens][pickups][archipelago][assets]") {
    CrystalPickup::root(); // skips here, before the client exists
    Seed seed(false);
    CrystalPickup f;
    f.collect();
    CHECK(f.players[0].actor.save().progress().crystals[f.realm] == f.wanted);
    CHECK(f.messages == std::vector<std::pair<std::string, usize>>{{"UNLOCKLEVEL", f.realm}});
    CHECK(seed.detected == std::vector<int64_t>{static_cast<int64_t>(25500 + f.realm - 1)});
}

TEST_CASE("with realm unlocks on the crystal that completes a gate in a level stays quiet",
          "[game][screens][pickups][archipelago][assets]") {
    CrystalPickup::root();
    const Seed seed(true);
    CrystalPickup f;
    f.collect();
    // The crystal is still counted, but no "gate opened" scroll is queued and nothing is
    // recorded as announced.
    CHECK(f.players[0].actor.save().progress().crystals[f.realm] == f.wanted);
    CHECK(f.messages.empty());
    CHECK(f.players[0].actor.save().progress().unlocked == 0);
    CHECK(f.players[1].actor.save().progress().unlocked == 0);
}

TEST_CASE("with realm unlocks on the gate's crystal location is still detected",
          "[game][screens][pickups][archipelago][assets]") {
    CrystalPickup::root();
    Seed seed(true);
    CrystalPickup f;
    f.collect();
    // Suppressing the announcement must not suppress the check (FR-020).
    CHECK(seed.detected == std::vector<int64_t>{static_cast<int64_t>(25500 + f.realm - 1)});
}

} // namespace
