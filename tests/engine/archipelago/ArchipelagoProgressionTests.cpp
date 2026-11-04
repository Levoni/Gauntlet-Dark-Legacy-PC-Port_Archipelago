#include <cstdint>
#include <set>
#include <string>
#include <string_view>

#include <catch2/catch_test_macros.hpp>

#include "engine/archipelago/ArchipelagoClient.h"

using gdl::archipelago::ArchipelagoClient;
using gdl::archipelago::ProgressionAccess;

namespace {

/** An active client, in Archipelago mode unless told otherwise. */
struct ModeClient {
    ArchipelagoClient client;
    explicit ModeClient(bool selected = true) {
        client.markActive();
        client.setArchipelagoModeSelected(selected);
    }
};

bool allOff(const ProgressionAccess& access) {
    return !access.levelUnlocks && !access.realmUnlocks && !access.shards &&
           access.realmMask == 0 && access.shardMask == 0 && access.levelMask == 0;
}

void option(std::string_view key, const std::string& json) {
    REQUIRE(ArchipelagoClient::ingestSlotOptionForTest(key, json));
}

} // namespace

TEST_CASE("progression toggles read booleans and 0/1 integers", "[archipelago][progression]") {
    ModeClient mode;
    CHECK(allOff(ArchipelagoClient::progression()));
    option(ArchipelagoClient::kLevelUnlockItemsKey, "true");
    CHECK(ArchipelagoClient::progression().levelUnlocks);
    option(ArchipelagoClient::kRealmUnlockItemsKey, "1");
    CHECK(ArchipelagoClient::progression().realmUnlocks);
    option(ArchipelagoClient::kShardRandomizationKey, "2"); // any non-zero integer is on
    CHECK(ArchipelagoClient::progression().shards);
    option(ArchipelagoClient::kShardRandomizationKey, "0");
    CHECK_FALSE(ArchipelagoClient::progression().shards);
    option(ArchipelagoClient::kLevelUnlockItemsKey, "false");
    CHECK_FALSE(ArchipelagoClient::progression().levelUnlocks);
}

TEST_CASE("malformed toggle values are treated as off", "[archipelago][progression]") {
    ModeClient mode;
    for (const char* bad : {"\"yes\"", "not json", "1.5", "[]", "null", ""}) {
        option(ArchipelagoClient::kLevelUnlockItemsKey, "true");
        option(ArchipelagoClient::kLevelUnlockItemsKey, bad);
        INFO("value " << bad);
        CHECK_FALSE(ArchipelagoClient::progression().levelUnlocks);
    }
}

TEST_CASE("everything is off unless Archipelago mode is selected", "[archipelago][progression]") {
    ModeClient mode(false);
    option(ArchipelagoClient::kLevelUnlockItemsKey, "true");
    option(ArchipelagoClient::kRealmUnlockItemsKey, "true");
    option(ArchipelagoClient::kShardRandomizationKey, "true");
    ArchipelagoClient::ingestItemReceivedForTest(1102);
    CHECK(allOff(ArchipelagoClient::progression()));
    mode.client.setArchipelagoModeSelected(true);
    CHECK(ArchipelagoClient::progression().levelOwned(7, 0));
    CHECK(ArchipelagoClient::progression().levelUnlocks); // it was recorded, just hidden
}

TEST_CASE("with no active client everything is off", "[archipelago][progression]") {
    ArchipelagoClient::resetSessionForTest();
    REQUIRE(ArchipelagoClient::current() == nullptr);
    CHECK(ArchipelagoClient::progression() == ProgressionAccess{});
    CHECK_FALSE(ArchipelagoClient::notifyLevelBeaten(7, 0).has_value());
    CHECK_FALSE(ArchipelagoClient::notifyCrystalTypeComplete(2).has_value());
}

TEST_CASE("received unlock items are owned until the next connection clears them",
          "[archipelago][progression]") {
    ModeClient mode;
    const auto before = ArchipelagoClient::progression().revision;
    ArchipelagoClient::ingestItemReceivedForTest(1102);   // Town - Fields Unlock
    ArchipelagoClient::ingestItemReceivedForTest(1094);   // Town Realm Unlock
    ArchipelagoClient::ingestItemReceivedForTest(1085);   // Mirror Shard - Mountain
    ArchipelagoClient::ingestItemReceivedForTest(999999); // not ours
    ProgressionAccess access = ArchipelagoClient::progression();
    CHECK(access.levelOwned(7, 0));
    CHECK_FALSE(access.levelOwned(7, 1));
    CHECK(access.realmOwned(1));
    CHECK(access.shardMask == (1U << 2));
    CHECK(access.revision > before);

    option(ArchipelagoClient::kLevelUnlockItemsKey, "true");
    ArchipelagoClient::ingestItemClearForTest(); // the start of the next connection
    access = ArchipelagoClient::progression();
    CHECK(allOff(access));
}

TEST_CASE("shutdown forgets options and items", "[archipelago][progression]") {
    ModeClient mode;
    option(ArchipelagoClient::kRealmUnlockItemsKey, "true");
    ArchipelagoClient::ingestItemReceivedForTest(1096);
    mode.client.shutdown();
    CHECK(allOff(ArchipelagoClient::progression()));
}

TEST_CASE("progression items resolve by name but stay out of the chest item table",
          "[archipelago][progression]") {
    const auto* shard = ArchipelagoClient::getItemMapping("Mirror Shard - Town");
    REQUIRE(shard != nullptr);
    CHECK(shard->archipelagoId == 1084);
    CHECK(shard->recordName == "APPLE");
    CHECK(shard->gameItemType == 1);  // a power-up
    CHECK(shard->gameItemSubId == 3); // food, like the Apple it stands in for
    CHECK(shard->priority == gdl::archipelago::ItemPriority::Progression);
    CHECK(ArchipelagoClient::getItemMapping("Battlefield - Citadel Unlock")->archipelagoId == 1152);
    CHECK(ArchipelagoClient::getAllItemMappings().count("Mirror Shard - Town") == 0);
    CHECK(ArchipelagoClient::getItemMapping("Apple")->archipelagoId == 1010);

    const auto& progression = ArchipelagoClient::getProgressionItemMappings();
    CHECK(progression.size() == 69);
    std::set<int64_t> ids;
    for (const auto& [name, mapping] : progression) {
        CHECK(name == mapping.name);
        ids.insert(mapping.archipelagoId);
    }
    CHECK(*ids.begin() == 1084);
    CHECK(*ids.rbegin() == 1152);
    CHECK(ids.size() == 69);
}

TEST_CASE("location lookup by id finds the new kinds and no test levels",
          "[archipelago][progression]") {
    const auto* beat = ArchipelagoClient::findLocationById(63);
    REQUIRE(beat != nullptr);
    CHECK(beat->name == "Town - Fields - Beat Level");
    CHECK(beat->type == gdl::archipelago::kLocationTypeBeatLevel);
    CHECK(beat->level == "LEVELG1");
    CHECK(beat->localGameInstanceId == -1);
    const auto* crystals = ArchipelagoClient::findLocationById(25507);
    REQUIRE(crystals != nullptr);
    CHECK(crystals->name == "Dream - Crystal Complete"); // gate 8 opens the Dream
    CHECK(crystals->realm == "ICE");
    CHECK(crystals->type == gdl::archipelago::kLocationTypeCrystalType);
    CHECK(ArchipelagoClient::findLocationById(1)->name == "Town - Fields - Chest 1");
    CHECK(ArchipelagoClient::findLocationById(31001) == nullptr); // the test levels
    CHECK(ArchipelagoClient::findLocationById(31501) == nullptr);
    CHECK(ArchipelagoClient::findLocationById(25518) == nullptr); // past the mirror shard block
}

TEST_CASE("finishing a level is detected when the seed has its location",
          "[archipelago][progression]") {
    ModeClient mode;
    ArchipelagoClient::ingestValidLocationsForTest("[63]");
    CHECK(ArchipelagoClient::notifyLevelBeaten(7, 0) == 63);
    CHECK(ArchipelagoClient::notifyLevelBeaten(7, 0) == 63);              // repeats are harmless
    CHECK_FALSE(ArchipelagoClient::notifyLevelBeaten(7, 1).has_value());  // not in the seed
    CHECK_FALSE(ArchipelagoClient::notifyLevelBeaten(12, 0).has_value()); // secret
    CHECK_FALSE(ArchipelagoClient::notifyLevelBeaten(13, 0).has_value()); // tower
    CHECK_FALSE(ArchipelagoClient::notifyLevelBeaten(7, 9).has_value());
}

TEST_CASE("gargoyle keys are locations that follow their level's beat level",
          "[archipelago][progression]") {
    const auto* fields = ArchipelagoClient::findLocationById(64); // beat level 63 + 1
    REQUIRE(fields != nullptr);
    CHECK(fields->name == "Town - Fields - Gargoyle Key 1");
    CHECK(fields->type == gdl::archipelago::kLocationTypeGargoyleKey);
    CHECK(fields->level == "LEVELG1");
    CHECK(fields->localGameInstanceId >= 0); // a real world.json instance
    CHECK(ArchipelagoClient::findLocation("LEVELG1", fields->localGameInstanceId) == fields);
    // Dream - Illusion places two lion keys after its beat level (20567).
    CHECK(ArchipelagoClient::findLocationById(20568)->name == "Dream - Illusion - Gargoyle Key 1");
    CHECK(ArchipelagoClient::findLocationById(20569)->name == "Dream - Illusion - Gargoyle Key 2");
    // Adding them moved no earlier location.
    CHECK(ArchipelagoClient::findLocationById(63)->name == "Town - Fields - Beat Level");
    CHECK(ArchipelagoClient::findLocationById(62)->type !=
          gdl::archipelago::kLocationTypeGargoyleKey);
}

TEST_CASE("detection works with every item option off", "[archipelago][progression]") {
    ModeClient mode;
    REQUIRE(allOff(ArchipelagoClient::progression()));
    ArchipelagoClient::ingestValidLocationsForTest("[2001, 25501]");
    CHECK(ArchipelagoClient::notifyLevelBeaten(7, 4) == 2001); // the boss level has no chests
    CHECK(ArchipelagoClient::notifyCrystalTypeComplete(2) == 25501);
}

TEST_CASE("nothing is detected outside Archipelago mode", "[archipelago][progression]") {
    ModeClient mode(false);
    ArchipelagoClient::ingestValidLocationsForTest("[63, 25501]");
    CHECK_FALSE(ArchipelagoClient::notifyLevelBeaten(7, 0).has_value());
    CHECK_FALSE(ArchipelagoClient::notifyCrystalTypeComplete(2).has_value());
}

TEST_CASE("a crystal type completes its own location, and the first type has none",
          "[archipelago][progression]") {
    ModeClient mode;
    ArchipelagoClient::ingestValidLocationsForTest("[25501, 25507]");
    CHECK(ArchipelagoClient::notifyCrystalTypeComplete(2) == 25501);
    CHECK(ArchipelagoClient::notifyCrystalTypeComplete(8) == 25507);
    CHECK_FALSE(ArchipelagoClient::notifyCrystalTypeComplete(3).has_value()); // not in the seed
    CHECK_FALSE(ArchipelagoClient::notifyCrystalTypeComplete(1).has_value()); // no location
    CHECK_FALSE(ArchipelagoClient::notifyCrystalTypeComplete(0).has_value());
    CHECK_FALSE(ArchipelagoClient::notifyCrystalTypeComplete(9).has_value());
}

TEST_CASE("the gargoyle key toggle reads booleans and 0/1 integers", "[archipelago][gargoyle]") {
    ModeClient mode;
    CHECK_FALSE(mode.client.gargoyleKeyRandomization()); // default off
    option(ArchipelagoClient::kGargoyleKeyRandomizationKey, "true");
    CHECK(mode.client.gargoyleKeyRandomization());
    option(ArchipelagoClient::kGargoyleKeyRandomizationKey, "0");
    CHECK_FALSE(mode.client.gargoyleKeyRandomization());
    option(ArchipelagoClient::kGargoyleKeyRandomizationKey, "2"); // any non-zero is on
    CHECK(mode.client.gargoyleKeyRandomization());
}

TEST_CASE("a malformed gargoyle key toggle is treated as off", "[archipelago][gargoyle]") {
    ModeClient mode;
    option(ArchipelagoClient::kGargoyleKeyRandomizationKey, "true");
    for (const char* bad : {"\"yes\"", "not json", "1.5", "[]", "null", ""}) {
        option(ArchipelagoClient::kGargoyleKeyRandomizationKey, bad);
        INFO("value " << bad);
        CHECK_FALSE(mode.client.gargoyleKeyRandomization());
    }
}

TEST_CASE("a reconnect clears the gargoyle key toggle", "[archipelago][gargoyle]") {
    ModeClient mode;
    option(ArchipelagoClient::kGargoyleKeyRandomizationKey, "true");
    CHECK(mode.client.gargoyleKeyRandomization());
    ArchipelagoClient::ingestItemClearForTest(); // the start of the next connection
    CHECK_FALSE(mode.client.gargoyleKeyRandomization());
}
TEST_CASE("gargoyle key locations are scouted only when the toggle is on",
          "[archipelago][gargoyle]") {
    ModeClient mode;
    ArchipelagoClient::ingestValidLocationsForTest("[1, 64]");
    // Chests are now gated too, so enable chest randomization to use chest 1 as the control.
    option(ArchipelagoClient::kChestRandomizationKey, "true");
    const auto chestOnly = mode.client.scoutableLocationIds();
    CHECK(chestOnly.contains(1));        // chest included once chest randomization is on
    CHECK_FALSE(chestOnly.contains(64)); // gargoyle key excluded while its toggle is off

    option(ArchipelagoClient::kGargoyleKeyRandomizationKey, "true");
    const auto withKeys = mode.client.scoutableLocationIds();
    CHECK(withKeys.contains(1));
    CHECK(withKeys.contains(64)); // now included
}
