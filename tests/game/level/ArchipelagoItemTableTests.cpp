#include <algorithm>
#include <array>
#include <set>
#include <string>

#include <catch2/catch_test_macros.hpp>

#include "engine/archipelago/ArchipelagoClient.h"
#include "engine/assets/WorldLayout.h"

#include "../../TestSupport.h"
#include "game/level/ArchipelagoItemArt.h"
#include "game/level/ArchipelagoItemTable.h"

namespace {

using namespace gdl;
using namespace gdl::game;
using gdl::archipelago::ArchipelagoClient;

bool sameFields(const ItemInfo& a, const ItemInfo& b) {
    return a.type == b.type && a.subtype == b.subtype && a.name == b.name &&
           a.radius == b.radius && a.height == b.height && a.xSize == b.xSize &&
           a.zSize == b.zSize && a.collisionType == b.collisionType &&
           a.collisionFlags == b.collisionFlags && a.collisionOffset.x == b.collisionOffset.x &&
           a.collisionOffset.y == b.collisionOffset.y &&
           a.collisionOffset.z == b.collisionOffset.z && a.objectFlags == b.objectFlags &&
           a.properties == b.properties && a.value == b.value && a.armor == b.armor &&
           a.hitPoints == b.hitPoints && a.activeType == b.activeType &&
           a.activeOff == b.activeOff && a.activeOn == b.activeOn && a.choices == b.choices;
}

} // namespace

TEST_CASE("the baked table has unique names and no choice lists", "[archipelago]") {
    const auto table = archipelagoItemInfos();
    std::set<std::string> names;
    for (const ItemInfo& info : table) {
        CAPTURE(info.name);
        REQUIRE(names.insert(info.name).second);
        REQUIRE(info.choices.empty());
    }
    REQUIRE(table.size() == ArchipelagoClient::getAllItemMappings().size() + 2);
}

TEST_CASE("every mapped record is baked with its mapped type and subtype", "[archipelago]") {
    const auto table = archipelagoItemInfos();
    for (const auto& [key, mapping] : ArchipelagoClient::getAllItemMappings()) {
        CAPTURE(key, mapping.recordName);
        const s32 index = findArchipelagoItem(mapping.recordName);
        REQUIRE(index >= 0);
        REQUIRE(static_cast<usize>(index) < table.size());
        REQUIRE(table[static_cast<usize>(index)].name == mapping.recordName);
        REQUIRE(table[static_cast<usize>(index)].type == mapping.gameItemType);
        REQUIRE(table[static_cast<usize>(index)].subtype == mapping.gameItemSubId);
    }
}

TEST_CASE("the chest containers are baked", "[archipelago]") {
    const auto table = archipelagoItemInfos();
    const s32 chest = findArchipelagoItem("CHEST");
    const s32 expChest = findArchipelagoItem("CHESTEXP");
    REQUIRE(chest >= 0);
    REQUIRE(expChest >= 0);
    CHECK(table[static_cast<usize>(chest)].type == 2);
    CHECK(table[static_cast<usize>(chest)].subtype == 46);
    CHECK(table[static_cast<usize>(expChest)].type == 2);
    CHECK(table[static_cast<usize>(expChest)].subtype == 44);
}

TEST_CASE("the baked runestones carry values 0 to 12 once each", "[archipelago]") {
    std::set<s32> values;
    usize runes = 0;
    for (const ItemInfo& info : archipelagoItemInfos()) {
        if (info.name.starts_with("RUNE")) {
            ++runes;
            values.insert(info.value);
        }
    }
    REQUIRE(runes == 13);
    REQUIRE(values.size() == 13);
    CHECK(*values.begin() == 0);
    CHECK(*values.rbegin() == 12);
}

TEST_CASE("an unknown record name is not found", "[archipelago]") {
    CHECK(findArchipelagoItem("NOPE") == -1);
}

TEST_CASE("only the runestones and legend items need art beyond POWERUPS", "[archipelago]") {
    usize runes = 0;
    usize legends = 0;
    for (const ItemInfo& info : archipelagoItemInfos()) {
        CAPTURE(info.name);
        const bool rune = info.type == 1 && info.subtype == 10;
        const bool legend = info.type == 1 && info.subtype == 13;
        CHECK(archipelagoArtArchive(info.name).empty() != (rune || legend));
        runes += rune ? 1U : 0U;
        legends += legend ? 1U : 0U;
    }
    CHECK(runes == 13);
    CHECK(legends == 9);
    CHECK(archipelagoArtArchive("RUNEB1") == "ITEMS/LEVELB");
    CHECK(archipelagoArtArchive("RUNEE1") == "ITEMS/LEVELH");
    CHECK(archipelagoArtArchive("QUEST_SWORD") == "ITEMS/LEVELD");
    CHECK(archipelagoArtArchive("QUEST_JAV") == "ITEMS/LEVELB");
    CHECK(archipelagoArtArchive("APPLE").empty());
    CHECK(archipelagoArtArchive("").empty());
}

TEST_CASE("the baked table matches the first same-named records the loader reads",
          "[archipelago][assets]") {
    const auto directory = test::assetOrSkip("LEVELS/levelT2/WORLDS.PS2").parent_path();
    WorldLayout layout;
    REQUIRE(layout.load(directory));
    for (const ItemInfo& baked : archipelagoItemInfos()) {
        CAPTURE(baked.name);
        const auto& infos = layout.itemInfos();
        const auto first = std::ranges::find(infos, baked.name, &ItemInfo::name);
        REQUIRE(first != infos.end());
        CHECK(sameFields(baked, *first));
    }
}
