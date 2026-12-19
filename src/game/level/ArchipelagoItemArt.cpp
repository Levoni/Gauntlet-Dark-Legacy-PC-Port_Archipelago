#include "game/level/ArchipelagoItemArt.h"

#include <algorithm>
#include <array>
#include <map>
#include <string>

namespace gdl::game {
namespace {

struct RuneArt {
    std::string_view record;
    std::string_view archive;
};

// Verified against the retail ITEMS/*/ANIM.PS2 tree names: neither the runestones nor the
// legend items are in POWERUPS. Each legend item is in its own realm's archive (and in LEVELT).
constexpr std::array<RuneArt, 22> kRuneArt{{
    {"QUEST_SWORD", "ITEMS/LEVELD"},
    {"QUEST_ICE", "ITEMS/LEVELA"},
    {"QUEST_LAMP", "ITEMS/LEVELI"},
    {"QUEST_BELLOWS", "ITEMS/LEVELC"},
    {"QUEST_SOUL", "ITEMS/LEVELE"},
    {"QUEST_BOOK", "ITEMS/LEVELK"},
    {"QUEST_PARCH", "ITEMS/LEVELG"},
    {"QUEST_SLAMP", "ITEMS/LEVELJ"},
    {"QUEST_JAV", "ITEMS/LEVELB"},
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

std::map<std::string, std::string, std::less<>>& overrides() {
    static std::map<std::string, std::string, std::less<>> table;
    return table;
}

} // namespace

std::string_view archipelagoArtArchive(std::string_view recordName) {
    if (const auto over = overrides().find(recordName); over != overrides().end()) {
        return over->second;
    }
    // NOLINTNEXTLINE(readability-qualified-auto): an iterator, a pointer only in some libraries.
    const auto found = std::ranges::find(kRuneArt, recordName, &RuneArt::record);
    return found == kRuneArt.end() ? std::string_view{} : found->archive;
}

void setArchipelagoArtArchiveForTest(std::string_view recordName, std::string_view archive) {
    overrides()[std::string{recordName}] = std::string{archive};
}

void resetArchipelagoArtArchivesForTest() {
    overrides().clear();
}

} // namespace gdl::game
