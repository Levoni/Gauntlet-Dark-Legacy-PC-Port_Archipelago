#include <string_view>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "engine/archipelago/ArchipelagoClient.h"
#include "engine/assets/ModelSet.h"
#include "engine/assets/TextureSet.h"
#include "engine/assets/WorldLayout.h"
#include "engine/core/Types.h"
#include "engine/world/WorldAnimator.h"
#include "engine/world/WorldCollision.h"
#include "engine/world/WorldScene.h"

#include "../../engine/world/SampleLevel.h"
#include "FakeRenderDevice.h"
#include "game/world/LevelTriggers.h"

namespace {

using namespace gdl;
using namespace gdl::game;
using gdl::archipelago::ArchipelagoClient;

constexpr f32 kStep = 1.0f / 30.0f;
constexpr int64_t kTownRealmItem = 1094; ///< Town Realm Unlock
constexpr s32 kTownGate = 1;             ///< wants 15 crystals

/** The sample level's crystal field (trigger 0, gate 1) with a wall to watch it block. */
struct FieldFixture {
    test::FakeRenderDevice device;
    ModelSet models;
    TextureSet textures;
    WorldLayout layout;
    WorldScene scene;
    WorldAnimator animator;
    WorldCollision collision;
    LevelTriggers triggers;

    FieldFixture() {
        const auto dir = test::sampleLevel("level-triggers-field-archipelago");
        REQUIRE(models.load(dir));
        REQUIRE(textures.load(dir));
        REQUIRE(layout.load(dir));
        REQUIRE(scene.build(layout, models, textures, device));
        animator.bind(layout);
        CollisionTriangle wall;
        wall.object = 6;
        wall.normal = Vec3{0.0f, 0.0f, -1.0f};
        wall.vertices = {Vec3{0.0f, 0.0f, 30.0f}, Vec3{20.0f, 0.0f, 30.0f},
                         Vec3{20.0f, 5.0f, 30.0f}};
        collision.build({wall});
        triggers.bind(layout, animator, &collision);
    }

    /** One visitor standing in the field's spot carrying `crystals` of the Town's crystals. */
    static std::vector<TriggerVisitor> party(s32 crystals) {
        TriggerVisitor visitor;
        visitor.position = Vec3{10.0f, 0.0f, 29.0f};
        visitor.crystals[kTownGate] = crystals;
        return {visitor};
    }

    void step(const std::vector<TriggerVisitor>& visitors) {
        triggers.update(kStep, visitors, animator, scene, &collision);
    }
};

TEST_CASE("with realm unlocks off a short crystal door still refuses for crystals",
          "[game][world][level-triggers][archipelago]") {
    ArchipelagoClient client;
    client.markActive();
    client.setArchipelagoModeSelected(true);
    REQUIRE(ArchipelagoClient::ingestSlotOptionForTest(ArchipelagoClient::kLevelUnlockItemsKey,
                                                       "true")); // another option, not realms

    FieldFixture f;
    f.step(FieldFixture::party(3));
    const std::vector<TriggerRefusal> refusals = f.triggers.takeRefusals();
    REQUIRE(refusals.size() == 1);
    CHECK(refusals[0].id == kTownGate);
    CHECK(refusals[0].crystals);
    CHECK_FALSE(f.triggers.trigger(0).fired);
}

TEST_CASE("with no client the crystal refusal is the vanilla one",
          "[game][world][level-triggers][archipelago]") {
    FieldFixture f;
    f.step(FieldFixture::party(3));
    CHECK(f.triggers.takeRefusals().size() == 1);
}

TEST_CASE("with realm unlocks on a short visitor is not told it needs crystals",
          "[game][world][level-triggers][archipelago]") {
    ArchipelagoClient client;
    client.markActive();
    client.setArchipelagoModeSelected(true);
    REQUIRE(ArchipelagoClient::ingestSlotOptionForTest(ArchipelagoClient::kRealmUnlockItemsKey,
                                                       "true"));

    FieldFixture f;
    const auto party = FieldFixture::party(3);
    f.step(party);
    CHECK(f.triggers.takeRefusals().empty());
    CHECK_FALSE(f.triggers.trigger(0).fired);
    // Not even once the cooldown would have run out.
    f.triggers.update(LevelTriggers::kRefusalCooldown, party, f.animator, f.scene, &f.collision);
    CHECK(f.triggers.takeRefusals().empty());
    CHECK(f.collision.solid(6));
}

TEST_CASE("with realm unlocks on enough crystals without the item neither admit nor refuse",
          "[game][world][level-triggers][archipelago]") {
    ArchipelagoClient client;
    client.markActive();
    client.setArchipelagoModeSelected(true);
    REQUIRE(ArchipelagoClient::ingestSlotOptionForTest(ArchipelagoClient::kRealmUnlockItemsKey,
                                                       "true"));

    FieldFixture f;
    const auto party = FieldFixture::party(15);
    for (s32 i = 0; i < 4; ++i) {
        f.step(party);
    }
    CHECK_FALSE(f.triggers.trigger(0).fired);
    CHECK(f.collision.solid(6));
    CHECK(f.triggers.takeOpenings().empty());
    CHECK(f.triggers.takeRefusals().empty());
}

TEST_CASE("with realm unlocks on the owned item admits the door without a refusal",
          "[game][world][level-triggers][archipelago]") {
    ArchipelagoClient client;
    client.markActive();
    client.setArchipelagoModeSelected(true);
    REQUIRE(ArchipelagoClient::ingestSlotOptionForTest(ArchipelagoClient::kRealmUnlockItemsKey,
                                                       "true"));
    ArchipelagoClient::ingestItemReceivedForTest(kTownRealmItem);

    FieldFixture f;
    f.step(FieldFixture::party(0));
    CHECK(f.triggers.trigger(0).fired);
    CHECK_FALSE(f.collision.solid(6));
    CHECK(f.triggers.takeRefusals().empty());
    CHECK(f.triggers.takeOpenings().size() == 1);
}

} // namespace
