#include "game/level/ArchipelagoGenericItem.h"

#include <string>

#include "game/players/ItemPickup.h"

namespace gdl::game {

namespace {

static_assert(kGenericItemSubtype == static_cast<s32>(ItemKind::NoEffect),
              "the generic record must be the no-effect pickup kind");

std::filesystem::path& artRoot() {
    static std::filesystem::path root;
    return root;
}

} // namespace

const ItemInfo& genericItemInfo() {
    static const ItemInfo kInfo = [] {
        ItemInfo record;
        record.type = ItemInfo::kPowerup;
        record.subtype = kGenericItemSubtype;
        record.name = std::string(kGenericItemRecord);
        record.radius = 0.5f; // like the ordinary floor pickups of the generated table
        record.height = 2.0f;
        record.collisionType = 1;
        record.armor = -1;
        record.activeType = 16;
        return record;
    }();
    return kInfo;
}

void setGenericItemArtRoot(std::filesystem::path root) {
    artRoot() = std::move(root);
}

const std::filesystem::path& genericItemArtRoot() {
    return artRoot();
}

} // namespace gdl::game
