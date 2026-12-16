#include <filesystem>
#include <fstream>

#include <catch2/catch_test_macros.hpp>
#include <nlohmann/json.hpp>

#include "engine/archipelago/ApDataPackage.h"
#include "engine/archipelago/ApTestSupport.h"

using gdl::archipelago::ap::DataPackage;
using gdl::archipelago::ap::testing::makeTempDir;
using nlohmann::json;
namespace fs = std::filesystem;

namespace {
const char* const kGame =
    R"({"checksum":"abc","item_name_to_id":{"Apple":1010},"location_name_to_id":{"Chest 1":100}})";
}

TEST_CASE("DataPackage resolves names per game", "[archipelago][ap][datapackage]") {
    const fs::path dir = makeTempDir();
    DataPackage package(dir);
    package.ingest("My Game", json::parse(kGame), false);
    CHECK(package.itemName("My Game", 1010) == "Apple");
    CHECK(package.locationName("My Game", 100) == "Chest 1");
    CHECK(package.itemName("My Game", 5).empty());
    CHECK(package.itemName("Other Game", 1010).empty());
    CHECK_FALSE(fs::exists(dir)); // writeCache=false writes nothing
}

TEST_CASE("DataPackage writes and reloads the cache file", "[archipelago][ap][datapackage]") {
    const fs::path dir = makeTempDir();
    {
        DataPackage package(dir);
        package.ingest("My Game!", json::parse(kGame), true);
        // The file name keeps only letters and digits of the game and checksum (the cache layout).
        CHECK(fs::exists(dir / "MyGame-abc.json"));
    }
    DataPackage fresh(dir);
    CHECK(fresh.loadFromCache("My Game!", "abc"));
    CHECK(fresh.itemName("My Game!", 1010) == "Apple");
    CHECK_FALSE(fresh.loadFromCache("My Game!", "different"));
    CHECK_FALSE(fresh.loadFromCache("Missing", "abc"));
    fs::remove_all(dir);
}

TEST_CASE("DataPackage ignores a corrupt cache file", "[archipelago][ap][datapackage]") {
    const fs::path dir = makeTempDir();
    fs::create_directories(dir);
    std::ofstream(dir / "Bad-1.json") << "{not json";
    DataPackage package(dir);
    CHECK_FALSE(package.loadFromCache("Bad", "1"));
    fs::remove_all(dir);
}

TEST_CASE("DataPackage clear forgets every game", "[archipelago][ap][datapackage]") {
    DataPackage package(makeTempDir());
    package.ingest("My Game", json::parse(kGame), false);
    package.clear();
    CHECK(package.itemName("My Game", 1010).empty());
}
