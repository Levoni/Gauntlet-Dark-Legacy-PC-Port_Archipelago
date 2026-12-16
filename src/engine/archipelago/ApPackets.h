#pragma once
#include <cstdint>
#include <set>
#include <string>
#include <vector>

#include "engine/archipelago/ApTypes.h"

namespace gdl::archipelago::ap {

/** Archipelago's CLIENT_GOAL status. */
inline constexpr int kClientGoal = 30;

/** The client version and item handling the game has always announced. */
inline constexpr Version kClientVersion{0, 5, 1};
inline constexpr int kItemsHandlingFullRemote = 7;

struct ConnectParams {
    std::string game;
    std::string slotName;
    std::string password;
    std::string uuid;
    Version version = kClientVersion;
    std::vector<std::string> tags;
    int itemsHandling = kItemsHandlingFullRemote;
};

/** Each function returns the packet as JSON text: an array holding one command object. */
std::string connectPacket(const ConnectParams& params);
std::string syncPacket();
std::string getDataPackagePacket(const std::vector<std::string>& games);
std::string locationChecksPacket(const std::set<int64_t>& locations);
std::string locationScoutsPacket(const std::set<int64_t>& locations, bool createAsHint);
std::string statusUpdatePacket(int status);

} // namespace gdl::archipelago::ap
