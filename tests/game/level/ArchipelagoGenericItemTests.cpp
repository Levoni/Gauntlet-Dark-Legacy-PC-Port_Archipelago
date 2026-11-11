#include <catch2/catch_test_macros.hpp>

#include "game/level/ArchipelagoGenericItem.h"
#include "game/level/ArchipelagoItemArt.h"
#include "game/level/ArchipelagoItemTable.h"
#include "game/players/ItemPickup.h"

namespace {

using namespace gdl;
using namespace gdl::game;

TEST_CASE("the generic record is a pickup of the no-effect kind", "[archipelago][generic-item]") {
    const ItemInfo& info = genericItemInfo();
    CHECK(info.type == ItemInfo::kPowerup);
    CHECK(info.subtype == static_cast<s32>(ItemKind::NoEffect));
    CHECK(info.name == kGenericItemRecord);
    CHECK(info.choices.empty());
    CHECK(info.radius > 0.0f);
    CHECK(info.collisionType == 1);
}

TEST_CASE("the generic record stays out of the generated item table and the retail art table",
          "[archipelago][generic-item]") {
    CHECK(findArchipelagoItem(kGenericItemRecord) == -1);
    CHECK(archipelagoArtArchive(kGenericItemRecord).empty());
    for (const ItemInfo& info : archipelagoItemInfos()) {
        CAPTURE(info.name);
        const bool generic = info.type == ItemInfo::kPowerup && info.subtype == kGenericItemSubtype;
        CHECK_FALSE(generic);
    }
}

TEST_CASE("the art root is set globally and restored by the scoped helper",
          "[archipelago][generic-item]") {
    setGenericItemArtRoot("first");
    {
        const ScopedGenericItemArtRootForTest scoped("second");
        CHECK(genericItemArtRoot() == "second");
    }
    CHECK(genericItemArtRoot() == "first");
    setGenericItemArtRoot({});
    CHECK(genericItemArtRoot().empty());
}

} // namespace
