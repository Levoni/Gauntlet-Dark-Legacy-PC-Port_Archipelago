#include "engine/archipelago/ApPackets.h"

#include <utility>

#include <nlohmann/json.hpp>

namespace gdl::archipelago::ap {
namespace {

using nlohmann::json;

std::string wrap(json command) {
    return json::array({std::move(command)}).dump();
}

std::vector<int64_t> toVector(const std::set<int64_t>& ids) {
    return {ids.begin(), ids.end()};
}

} // namespace

std::string connectPacket(const ConnectParams& params) {
    return wrap({{"cmd", "Connect"},
                 {"game", params.game},
                 {"name", params.slotName},
                 {"password", params.password},
                 {"uuid", params.uuid},
                 {"tags", params.tags},
                 {"version",
                  {{"major", params.version.major},
                   {"minor", params.version.minor},
                   {"build", params.version.build},
                   {"class", "Version"}}},
                 {"items_handling", params.itemsHandling}});
}

std::string syncPacket() {
    return wrap({{"cmd", "Sync"}});
}

std::string getDataPackagePacket(const std::vector<std::string>& games) {
    return wrap({{"cmd", "GetDataPackage"}, {"games", games}});
}

std::string locationChecksPacket(const std::set<int64_t>& locations) {
    return wrap({{"cmd", "LocationChecks"}, {"locations", toVector(locations)}});
}

std::string locationScoutsPacket(const std::set<int64_t>& locations, bool createAsHint) {
    return wrap({{"cmd", "LocationScouts"},
                 {"locations", toVector(locations)},
                 {"create_as_hint", createAsHint ? 1 : 0}});
}

std::string statusUpdatePacket(int status) {
    return wrap({{"cmd", "StatusUpdate"}, {"status", status}});
}

} // namespace gdl::archipelago::ap
