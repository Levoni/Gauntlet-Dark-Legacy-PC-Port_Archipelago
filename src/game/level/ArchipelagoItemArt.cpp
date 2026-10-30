#include "game/world/ArchipelagoItemArt.h"

#include <algorithm>
#include <array>

namespace gdl::game {
namespace {

struct RuneArt {
    std::string_view record;
    std::string_view archive;
};

// Verified against the retail ITEMS/*/ANIM.PS2 tree names: the runestones are not in POWERUPS.
constexpr std::array<RuneArt, 13> kRuneArt{{
    {"RUNEA1", "ITEMS/LEVELA"},
    {"RUNEA2", "ITEMS/LEVELK"},
    {"RUNEA3", "ITEMS/LEVELK"},
    {"RUNEB1", "ITEMS/LEVELB"},
    {"RUNEB2", "ITEMS/LEVELI"},
    {"RUNEB3", "ITEMS/LEVELI"},
    {"RUNEC1", "ITEMS/LEVELC"},
    {"RUNEC2", "ITEMS/LEVELG"},
    {"RUNEC3", "ITEMS/LEVELG"},
    {"RUNED1", "ITEMS/LEVELD"},
    {"RUNED2", "ITEMS/LEVELJ"},
    {"RUNED3", "ITEMS/LEVELJ"},
    {"RUNEE1", "ITEMS/LEVELH"},
}};

} // namespace

std::string_view archipelagoArtArchive(std::string_view recordName) {
    const auto found = std::ranges::find(kRuneArt, recordName, &RuneArt::record);
    return found == kRuneArt.end() ? std::string_view{} : found->archive;
}

} // namespace gdl::game