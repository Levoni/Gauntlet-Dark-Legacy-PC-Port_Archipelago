#pragma once
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace gdl::archipelago::ap {

struct Version {
    int major = 0;
    int minor = 0;
    int build = 0;
};

enum class ConnectionStatus { Disconnected, Connected, Authenticated, ConnectionRefused };

/** One player (slot) in the multiworld. A slot the server never listed has only `slot` set. */
struct Player {
    int team = 0;
    int slot = -1;
    std::string name;
    std::string alias;
    std::string game;
};

/** What the server said in its RoomInfo packet. */
struct RoomInfo {
    Version version;
    Version generatorVersion;
    std::vector<std::string> tags;
    bool passwordRequired = false;
    std::map<std::string, int> permissions;
    int hintCost = 0;
    int locationCheckPoints = 0;
    std::map<std::string, std::string> datapackageChecksums;
    std::vector<std::string> games;
    std::string seedName;
    double time = 0.0;
};

/** Received: another player's item for us. Sent: our location's item for another player.
 * Own: our location's item for us. */
enum class TransferDirection { Received, Sent, Own };

/** One item moving between two players, with both ends resolved. */
struct ItemTransfer {
    int64_t itemId = 0;
    std::string itemName; // resolved in the receiver's game; empty when unknown
    int64_t locationId = 0;
    std::string locationName; // resolved in the sender's game; empty when unknown
    Player sender;            // owner of the location the item was found at
    Player receiver;          // owner of the item
    int flags = 0;            // Archipelago item classification bits
    TransferDirection direction = TransferDirection::Received;
    int index = -1; // position in the server's item list (received items); else -1
};

/** The answer to a location scout. The scout is not a transfer. */
struct ScoutedLocation {
    int64_t locationId = 0;
    int64_t itemId = 0;
    std::string itemName;     // resolved in the receiver's game
    std::string locationName; // resolved in the owner's game
    Player owner;             // owner of the location
    Player receiver;          // owner of the item placed there
    int flags = 0;
};

/** Everything the library stores about the current connection. */
struct SessionSnapshot {
    bool socketOpen = false;
    bool authenticated = false;
    bool refused = false;
    std::vector<std::string> refusalReasons;
    bool hasRoomInfo = false;
    RoomInfo roomInfo;
    int team = 0;
    int slot = -1;
    std::map<int, Player> players;
    std::set<int64_t> checkedLocations;
    std::set<int64_t> missingLocations;
    std::string slotDataJson = "{}";
    std::vector<ItemTransfer> receivedItems;
    std::map<int64_t, ScoutedLocation> scouted;
    std::vector<ItemTransfer> transfers;

    ConnectionStatus status() const {
        if (refused) {
            return ConnectionStatus::ConnectionRefused;
        }
        if (!socketOpen) {
            return ConnectionStatus::Disconnected;
        }
        return authenticated ? ConnectionStatus::Authenticated : ConnectionStatus::Connected;
    }
};

} // namespace gdl::archipelago::ap
