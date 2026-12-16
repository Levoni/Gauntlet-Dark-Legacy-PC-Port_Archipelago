# Custom Archipelago Library (APCpp Replacement) Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Replace the APCpp submodule with an in-house Archipelago protocol library in `src/engine/archipelago/` that stores everything the server sends, records the sender and receiver of every item transfer, and sits behind `ArchipelagoClient`.

**Architecture:** A game-agnostic `ap::Session` (namespace `gdl::archipelago::ap`) owns the handshake, packet parsing, stored session data, data package names and item-transfer records. It talks to the network through an abstract `ap::Transport`. The production transport wraps IXWebSocket from vcpkg, and tests use a fake transport that replays packets. `ArchipelagoClient` keeps all game logic and calls `Session` instead of the `AP_*` functions.

**Tech Stack:** C++ (project standard), CMake + vcpkg, `nlohmann_json` (already used), IXWebSocket (new vcpkg dependency, transport only), Catch2.

**Source documents:** `intent.md` and `Spec.md` in this folder. Requirement IDs (FR-nnn, AC-n) refer to `Spec.md`.

**Status (2026-12-15):** Tasks 1 to 12 are done on branch `feat/custom-archipelago-library`. Task 13 is in progress: docs, formatting and lint are done, and the manual real-server check, QA review, PR and Plane update remain. Execution notes: slot data is delivered in JSON key order (alphabetical), not registration order; `completeStory()` guards against a missing session; Windows needs `bcrypt` linked for the vcpkg mbedTLS backend.

---

## Ground rules for the engineer

- Work on a feature branch in a Git worktree off the default branch (`git worktree add ../gdl-ap-library -b feat/custom-archipelago-library`). Do not work on `feat/archipelago` directly.
- **Existing tests are the API contract.** The developer replied "I UNDERSTAND � this is a breaking change." for the specific edits listed in Task 10 Step 3 (replacing `AP_NetworkItem` with `ap::ScoutedLocation` and updating comments). Make only those edits. For any other existing test that fails, do not change it: stop and ask the developer, because only that exact reply authorizes a change.
- Build and test from a Visual Studio developer shell (`python scripts/configure.py` sets one up). Commands below use the `windows-ninja-debug` preset:
  - Configure: `cmake --preset windows-ninja-debug`
  - Build tests: `cmake --build build/windows-ninja-debug --target tests`
  - Run a tag: `build\windows-ninja-debug\bin\tests.exe "[ap]"`
- New library tests carry the tag `[ap]` (plus `[archipelago]`). Existing tests carry `[archipelago]`.
- Commit after each task: `feat(archipelago): <summary>` with the body line `Plane: GAUNTLETDA-12`. The developer chose Plane over Jira for this work, so the trailer names Plane. Before the PR, squash to one conventional commit.
- Format every new or edited C++ file with `clang-format -i <file>` (the repo has a `.clang-format`).
- Never log the password or slot name credentials beyond the existing log lines.

## APCpp behavior being reproduced (read from `external/APCpp/Archipelago.cpp`)

| Behavior | APCpp today | Spec |
|-|-|-|
| Address | empty ? `archipelago.gg:38281`; no `:` ? append `:38281`; always starts `wss://`, falls back to `ws://` after 3 failed attempts unless a `wss://` connection already authenticated | FR-005 |
| Transport options | per-message deflate on, ping every 45 s, automatic reconnect | FR-011, FR-012 |
| Connect packet | `game`, `name`, `password`, `uuid`, `tags: []`, `version 0.5.1` with `class: "Version"`, `items_handling: 7` | FR-006 |
| On `Connected` | set slot/team, call item-clear, call checked-location callback per id, read players (`slot_info[slot].game`), call slot-data callback per registered key, load data packages from `.datapkg-cache` (`<alnum game>-<alnum checksum>.json`), request missing ones (up to 3 games per request), then send `Sync` and become Authenticated | FR-016, FR-019, FR-025 |
| `ReceivedItems` | callback per item; notify is false when the packet starts at index 0 | FR-017 |
| `RoomUpdate` | checked-location callback per id, player alias updates | FR-018 |
| `LocationInfo` | scouted items, item name resolved in the receiving player's game, location name in our game | FR-023 |
| `ConnectionRefused` | status ConnectionRefused | FR-008 |
| `PrintJSON` `ItemSend` | received-by-us announcements are ignored (they duplicate `ReceivedItems`) | FR-032 |
| Status | refused ? ConnectionRefused; socket open ? Authenticated or Connected; otherwise Disconnected | FR-007 |

## File structure

All paths are under `src/engine/archipelago/` unless noted.

| File | Responsibility |
|-|-|
| `ApTypes.h` | Plain data types: `Version`, `ConnectionStatus`, `Player`, `RoomInfo`, `TransferDirection`, `ItemTransfer`, `ScoutedLocation`, `SessionSnapshot` |
| `ApEndpoint.h/.cpp` | Parse the user's address into host:port and optional scheme; build the URL |
| `ApPackets.h/.cpp` | Build outgoing packets as JSON text |
| `ApSessionData.h` | Mutex-guarded holder of one `SessionSnapshot` |
| `ApDataPackage.h/.cpp` | Item and location names per game, with the on-disk cache |
| `ApTransport.h` | Abstract transport interface |
| `ApIxTransport.h/.cpp` | IXWebSocket implementation of `Transport` |
| `ApSession.h/.cpp` | The protocol engine: handshake, handlers, stored data, sends |
| `ArchipelagoClient.h/.cpp` (modify) | Replace every `AP_*` call with `ap::Session` calls; location-info hooks take `ap::ScoutedLocation` |
| `tests/engine/archipelago/ArchipelagoClientTests.cpp` (modify, authorized) | Swap `AP_NetworkItem` for `ap::ScoutedLocation`; comment updates |
| `tests/engine/archipelago/ApTestSupport.h` | `FakeTransport`, packet helpers, `Harness` |
| `tests/engine/archipelago/Ap*Tests.cpp`, `ArchipelagoClientSessionTests.cpp` | New tests |

---

## Test case derivation (done before code, per repo rule)

| Criterion | Strategy | Type | Task |
|-|-|-|-|
| AC-1 no APCpp in build | Build + `git grep` | Automated | 12 |
| AC-2 handshake order, Authenticated after data packages | `ApSessionTests` | Automated | 6, 7 |
| AC-3 refused with reasons | `ApSessionTests` | Automated | 6 |
| AC-4 drop, reconnect, reset, replay | `ApSessionTests` | Automated | 6, 8 |
| AC-5 stored data readable | `ApSessionTests` + client test | Automated | 6, 11 |
| AC-6 received item attribution | `ApSessionTests` | Automated | 8 |
| AC-7 sent item attribution | `ApSessionTests` | Automated | 8 |
| AC-8 own item attribution | `ApSessionTests` | Automated | 8 |
| AC-9 unknown slot or name | `ApSessionTests` | Automated | 8 |
| AC-10 malformed packets | `ApSessionTests` | Automated | 8 |
| AC-11 shutdown/start safety | `ApSessionTests`, client test | Automated | 6, 11 |
| AC-12 outgoing packet forms | `ApPacketsTests`, `ApSessionTests` | Automated | 3, 8 |
| AC-13 existing tests unchanged | Full `[archipelago]` run | Automated | 10, 12 |
| AC-14 real server (`ws://`, `wss://`) | Manual | Manual | 13 |
| AC-15 separation and location | Review + QA | Manual | 13 |
| AC-16 Plane ticket | Manual | Manual | 13 |

Happy path, negative (refused, malformed), edge (unknown slot, replay, gap, 4-game batch, cache hit), and regression (existing tests) cases are all covered above.

---

### Task 1: Add the IXWebSocket dependency

**Files:**
- Modify: `vcpkg.json`
- Modify: `src/engine/CMakeLists.txt` (near line 10 and the `target_link_libraries(engine ...)` block)

- [x] **Step 1: Add the vcpkg dependency**

In `vcpkg.json`, add `"ixwebsocket",` after `"glm",` (keep the list alphabetical):

```json
    "glm",
    "ixwebsocket",
    "lz4",
```

- [x] **Step 2: Find and link the package**

In `src/engine/CMakeLists.txt`, after `find_package(nlohmann_json CONFIG REQUIRED)` add:

```cmake
find_package(ixwebsocket CONFIG REQUIRED)
```

In the `target_link_libraries(engine ... PRIVATE ...)` block, add `ixwebsocket::ixwebsocket` on the line before `APCpp` (APCpp is removed in Task 12):

```cmake
        Threads::Threads
        ixwebsocket::ixwebsocket
        APCpp
```

- [x] **Step 3: Verify it configures and builds**

Run: `cmake --preset windows-ninja-debug`
Expected: vcpkg installs `ixwebsocket` (with `mbedtls` and `zlib` on Windows) and configuration ends with `-- Build files have been written to: .../build/windows-ninja-debug`.

Run: `cmake --build build/windows-ninja-debug --target engine`
Expected: build succeeds (no code uses the new package yet).

If the `ixwebsocket::ixwebsocket` target is not found, run `Get-ChildItem build/windows-ninja-debug/vcpkg_installed -Recurse -Filter "ixwebsocket-config.cmake"` and use the target name that file exports.

- [x] **Step 4: Commit**

```bash
git add vcpkg.json src/engine/CMakeLists.txt
git commit -m "chore(archipelago): add ixwebsocket transport dependency" -m "Plane: GAUNTLETDA-12"
```

---

### Task 2: Endpoint parsing (FR-005)

**Files:**
- Create: `src/engine/archipelago/ApEndpoint.h`
- Create: `src/engine/archipelago/ApEndpoint.cpp`
- Create: `tests/engine/archipelago/ApEndpointTests.cpp`
- Modify: `src/engine/CMakeLists.txt` (add sources after `archipelago/ReceivedLedger.cpp`)
- Modify: `tests/CMakeLists.txt` (add test after `engine/archipelago/ReceivedLedgerTests.cpp`)

- [x] **Step 1: Write the failing test**

`tests/engine/archipelago/ApEndpointTests.cpp`:

```cpp
#include <catch2/catch_test_macros.hpp>

#include "engine/archipelago/ApEndpoint.h"

using gdl::archipelago::ap::endpointUrl;
using gdl::archipelago::ap::parseEndpoint;

TEST_CASE("an empty address means the public server", "[archipelago][ap][endpoint]") {
    const auto endpoint = parseEndpoint("");
    CHECK(endpoint.hostPort == "archipelago.gg:38281");
    CHECK_FALSE(endpoint.secure.has_value());
}

TEST_CASE("an address without a port gets the default port", "[archipelago][ap][endpoint]") {
    CHECK(parseEndpoint("example.org").hostPort == "example.org:38281");
}

TEST_CASE("an address with a port is kept and tries wss first", "[archipelago][ap][endpoint]") {
    const auto endpoint = parseEndpoint("127.0.0.1:12345");
    CHECK(endpoint.hostPort == "127.0.0.1:12345");
    CHECK_FALSE(endpoint.secure.has_value());
}

TEST_CASE("an explicit scheme is honored and removed", "[archipelago][ap][endpoint]") {
    const auto plain = parseEndpoint("ws://example.org:1000");
    CHECK(plain.hostPort == "example.org:1000");
    REQUIRE(plain.secure.has_value());
    CHECK_FALSE(*plain.secure);

    const auto secure = parseEndpoint("wss://example.org");
    CHECK(secure.hostPort == "example.org:38281");
    REQUIRE(secure.secure.has_value());
    CHECK(*secure.secure);
}

TEST_CASE("endpointUrl builds the URL for the chosen scheme", "[archipelago][ap][endpoint]") {
    const auto endpoint = parseEndpoint("example.org:5");
    CHECK(endpointUrl(endpoint, true) == "wss://example.org:5");
    CHECK(endpointUrl(endpoint, false) == "ws://example.org:5");
}
```

Add `engine/archipelago/ApEndpointTests.cpp` to the `tests` source list in `tests/CMakeLists.txt` directly after `engine/archipelago/ReceivedLedgerTests.cpp`.

- [x] **Step 2: Run to verify it fails**

Run: `cmake --build build/windows-ninja-debug --target tests`
Expected: FAIL, `cannot open include file: 'engine/archipelago/ApEndpoint.h'`.

- [x] **Step 3: Write the implementation**

`src/engine/archipelago/ApEndpoint.h`:

```cpp
#pragma once
#include <optional>
#include <string>
#include <string_view>

namespace gdl::archipelago::ap {

inline constexpr std::string_view kDefaultHost = "archipelago.gg";
inline constexpr int kDefaultPort = 38281;

/**
 * Where to connect. `secure` is empty when the user gave no scheme: the library then tries wss
 * first and falls back to ws. A given `ws://` or `wss://` fixes the scheme.
 */
struct Endpoint {
    std::string hostPort;
    std::optional<bool> secure;
};

/** Parses the address the user typed. An empty address means the public server. */
Endpoint parseEndpoint(std::string_view input);

/** The WebSocket URL for the endpoint with the given scheme. */
std::string endpointUrl(const Endpoint& endpoint, bool secure);

} // namespace gdl::archipelago::ap
```

`src/engine/archipelago/ApEndpoint.cpp`:

```cpp
#include "engine/archipelago/ApEndpoint.h"

#include <format>

namespace gdl::archipelago::ap {

Endpoint parseEndpoint(std::string_view input) {
    Endpoint endpoint;
    if (input.empty()) {
        endpoint.hostPort = std::format("{}:{}", kDefaultHost, kDefaultPort);
        return endpoint;
    }
    if (input.starts_with("wss://")) {
        endpoint.secure = true;
        input.remove_prefix(6);
    } else if (input.starts_with("ws://")) {
        endpoint.secure = false;
        input.remove_prefix(5);
    }
    endpoint.hostPort = std::string(input);
    if (endpoint.hostPort.find(':') == std::string::npos) {
        endpoint.hostPort += std::format(":{}", kDefaultPort);
    }
    return endpoint;
}

std::string endpointUrl(const Endpoint& endpoint, bool secure) {
    return (secure ? "wss://" : "ws://") + endpoint.hostPort;
}

} // namespace gdl::archipelago::ap
```

In `src/engine/CMakeLists.txt`, add after `archipelago/ReceivedLedger.cpp`:

```cmake
    archipelago/ApEndpoint.h
    archipelago/ApEndpoint.cpp
```

- [x] **Step 4: Run to verify it passes**

Run: `cmake --build build/windows-ninja-debug --target tests` then `build\windows-ninja-debug\bin\tests.exe "[endpoint]"`
Expected: `All tests passed` (5 test cases).

- [x] **Step 5: Commit**

```bash
git add src/engine/archipelago/ApEndpoint.* src/engine/CMakeLists.txt tests/engine/archipelago/ApEndpointTests.cpp tests/CMakeLists.txt
git commit -m "feat(archipelago): add server address parsing" -m "Plane: GAUNTLETDA-12"
```

---

### Task 3: Shared types and outgoing packets (FR-006, FR-013 to FR-015)

**Files:**
- Create: `src/engine/archipelago/ApTypes.h`
- Create: `src/engine/archipelago/ApPackets.h`
- Create: `src/engine/archipelago/ApPackets.cpp`
- Create: `tests/engine/archipelago/ApPacketsTests.cpp`
- Modify: `src/engine/CMakeLists.txt`, `tests/CMakeLists.txt`

- [x] **Step 1: Write the failing test**

`tests/engine/archipelago/ApPacketsTests.cpp`:

```cpp
#include <catch2/catch_test_macros.hpp>

#include <nlohmann/json.hpp>

#include "engine/archipelago/ApPackets.h"

using nlohmann::json;
namespace ap = gdl::archipelago::ap;

TEST_CASE("connectPacket carries the APCpp connect values", "[archipelago][ap][packets]") {
    ap::ConnectParams params;
    params.game = "Gauntlet";
    params.slotName = "tester";
    params.password = "pw";
    params.uuid = "12345";
    const json packet = json::parse(ap::connectPacket(params));
    REQUIRE(packet.is_array());
    REQUIRE(packet.size() == 1);
    const json& connect = packet[0];
    CHECK(connect["cmd"] == "Connect");
    CHECK(connect["game"] == "Gauntlet");
    CHECK(connect["name"] == "tester");
    CHECK(connect["password"] == "pw");
    CHECK(connect["uuid"] == "12345");
    CHECK(connect["items_handling"] == 7);
    CHECK(connect["tags"].is_array());
    CHECK(connect["tags"].empty());
    CHECK(connect["version"] ==
          json({{"major", 0}, {"minor", 5}, {"build", 1}, {"class", "Version"}}));
}

TEST_CASE("simple packets use the protocol command names", "[archipelago][ap][packets]") {
    CHECK(json::parse(ap::syncPacket())[0] == json({{"cmd", "Sync"}}));
    const json games = json::parse(ap::getDataPackagePacket({"A", "B"}))[0];
    CHECK(games["cmd"] == "GetDataPackage");
    CHECK(games["games"] == json::array({"A", "B"}));
}

TEST_CASE("location packets list the ids in ascending order", "[archipelago][ap][packets]") {
    const json checks = json::parse(ap::locationChecksPacket({7, 3}))[0];
    CHECK(checks["cmd"] == "LocationChecks");
    CHECK(checks["locations"] == json::array({3, 7}));

    const json scouts = json::parse(ap::locationScoutsPacket({5}, false))[0];
    CHECK(scouts["cmd"] == "LocationScouts");
    CHECK(scouts["locations"] == json::array({5}));
    CHECK(scouts["create_as_hint"] == 0);
    CHECK(json::parse(ap::locationScoutsPacket({5}, true))[0]["create_as_hint"] == 1);
}

TEST_CASE("the goal status update uses status 30", "[archipelago][ap][packets]") {
    const json update = json::parse(ap::statusUpdatePacket(ap::kClientGoal))[0];
    CHECK(update["cmd"] == "StatusUpdate");
    CHECK(update["status"] == 30);
}
```

Add `engine/archipelago/ApPacketsTests.cpp` to `tests/CMakeLists.txt` after `ApEndpointTests.cpp`.

- [x] **Step 2: Run to verify it fails**

Run: `cmake --build build/windows-ninja-debug --target tests`
Expected: FAIL, `cannot open include file: 'engine/archipelago/ApPackets.h'`.

- [x] **Step 3: Write the implementation**

`src/engine/archipelago/ApTypes.h`:

```cpp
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
    std::string itemName;       // resolved in the receiver's game; empty when unknown
    int64_t locationId = 0;
    std::string locationName;   // resolved in the sender's game; empty when unknown
    Player sender;              // owner of the location the item was found at
    Player receiver;            // owner of the item
    int flags = 0;              // Archipelago item classification bits
    TransferDirection direction = TransferDirection::Received;
    int index = -1;             // position in the server's item list (received items); else -1
};

/** The answer to a location scout. The scout is not a transfer. */
struct ScoutedLocation {
    int64_t locationId = 0;
    int64_t itemId = 0;
    std::string itemName;       // resolved in the receiver's game
    std::string locationName;   // resolved in the owner's game
    Player owner;               // owner of the location
    Player receiver;            // owner of the item placed there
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
```

`src/engine/archipelago/ApPackets.h`:

```cpp
#pragma once
#include <cstdint>
#include <set>
#include <string>
#include <vector>

#include "engine/archipelago/ApTypes.h"

namespace gdl::archipelago::ap {

/** Archipelago's CLIENT_GOAL status. */
inline constexpr int kClientGoal = 30;

/** The client version and item handling APCpp announces today. */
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
```

`src/engine/archipelago/ApPackets.cpp`:

```cpp
#include "engine/archipelago/ApPackets.h"

#include <nlohmann/json.hpp>
#include <utility>

namespace gdl::archipelago::ap {
namespace {

using json = nlohmann::json;

std::string wrap(json command) {
    return json::array({std::move(command)}).dump();
}

std::vector<int64_t> toVector(const std::set<int64_t>& ids) {
    return std::vector<int64_t>(ids.begin(), ids.end());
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
```

In `src/engine/CMakeLists.txt`, add after the `ApEndpoint` lines:

```cmake
    archipelago/ApTypes.h
    archipelago/ApPackets.h
    archipelago/ApPackets.cpp
```

- [x] **Step 4: Run to verify it passes**

Run: `cmake --build build/windows-ninja-debug --target tests` then `build\windows-ninja-debug\bin\tests.exe "[packets]"`
Expected: `All tests passed`.

If the compiler cannot find `<nlohmann/json.hpp>` from the test target, add `target_link_libraries(tests PRIVATE nlohmann_json::nlohmann_json)` to `tests/CMakeLists.txt` next to the other `tests` link line.

- [x] **Step 5: Commit**

```bash
git add src/engine/archipelago/ApTypes.h src/engine/archipelago/ApPackets.* src/engine/CMakeLists.txt tests/engine/archipelago/ApPacketsTests.cpp tests/CMakeLists.txt
git commit -m "feat(archipelago): add library types and outgoing packets" -m "Plane: GAUNTLETDA-12"
```

---

### Task 4: Data package names with disk cache (FR-025, FR-026)

**Files:**
- Create: `src/engine/archipelago/ApDataPackage.h`
- Create: `src/engine/archipelago/ApDataPackage.cpp`
- Create: `tests/engine/archipelago/ApTestSupport.h` (only `makeTempDir` for now; extended in Task 5)
- Create: `tests/engine/archipelago/ApDataPackageTests.cpp`
- Modify: `src/engine/CMakeLists.txt`, `tests/CMakeLists.txt`

- [x] **Step 1: Write the failing test**

`tests/engine/archipelago/ApTestSupport.h` (first version):

```cpp
#pragma once
#include <atomic>
#include <chrono>
#include <filesystem>
#include <string>

namespace gdl::archipelago::ap::testing {

/** A fresh, unique directory under the system temp directory. The caller removes it. */
inline std::filesystem::path makeTempDir() {
    static std::atomic<int> counter{0};
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    return std::filesystem::temp_directory_path() /
           ("gdl-ap-" + std::to_string(++counter) + "-" + std::to_string(stamp));
}

} // namespace gdl::archipelago::ap::testing
```

`tests/engine/archipelago/ApDataPackageTests.cpp`:

```cpp
#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>

#include "engine/archipelago/ApDataPackage.h"
#include "engine/archipelago/ApTestSupport.h"

using nlohmann::json;
using gdl::archipelago::ap::DataPackage;
using gdl::archipelago::ap::testing::makeTempDir;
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
        // The file name keeps only letters and digits of the game and checksum (APCpp layout).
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
```

Add `engine/archipelago/ApDataPackageTests.cpp` to `tests/CMakeLists.txt` after `ApPacketsTests.cpp`.

- [x] **Step 2: Run to verify it fails**

Run: `cmake --build build/windows-ninja-debug --target tests`
Expected: FAIL, `cannot open include file: 'engine/archipelago/ApDataPackage.h'`.

- [x] **Step 3: Write the implementation**

`src/engine/archipelago/ApDataPackage.h`:

```cpp
#pragma once
#include <cstdint>
#include <filesystem>
#include <map>
#include <mutex>
#include <string>
#include <unordered_map>

#include <nlohmann/json_fwd.hpp>

namespace gdl::archipelago::ap {

/**
 * Item and location names per game. A game's package is cached on disk as
 * `<letters+digits of game>-<letters+digits of checksum>.json` (the layout APCpp used, so existing
 * cache files stay valid). Thread-safe.
 */
class DataPackage {
public:
    explicit DataPackage(std::filesystem::path cacheDir);

    std::filesystem::path cachePath(const std::string& game, const std::string& checksum) const;

    /** Loads the cached package for this exact checksum. False when missing or unreadable. */
    bool loadFromCache(const std::string& game, const std::string& checksum);

    /** Stores a package received from the server, optionally writing the cache file. */
    void ingest(const std::string& game, const nlohmann::json& package, bool writeCache);

    /** The name, or an empty string when the game or id is unknown. */
    std::string itemName(const std::string& game, int64_t id) const;
    std::string locationName(const std::string& game, int64_t id) const;

    void clear();

private:
    struct Names {
        std::string checksum;
        std::unordered_map<int64_t, std::string> items;
        std::unordered_map<int64_t, std::string> locations;
    };

    void store(const std::string& game, const nlohmann::json& package);

    std::filesystem::path m_cacheDir;
    mutable std::mutex m_mutex;
    std::map<std::string, Names> m_games;
};

} // namespace gdl::archipelago::ap
```

`src/engine/archipelago/ApDataPackage.cpp`:

```cpp
#include "engine/archipelago/ApDataPackage.h"

#include <algorithm>
#include <fstream>
#include <nlohmann/json.hpp>
#include <system_error>
#include <utility>

namespace gdl::archipelago::ap {
namespace {

using json = nlohmann::json;

std::string lettersAndDigits(const std::string& text) {
    std::string out;
    std::copy_if(text.begin(), text.end(), std::back_inserter(out), [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
    });
    return out;
}

std::unordered_map<int64_t, std::string> invert(const json& package, const char* key) {
    std::unordered_map<int64_t, std::string> byId;
    const auto it = package.find(key);
    if (it == package.end() || !it->is_object()) {
        return byId;
    }
    for (const auto& [name, id] : it->items()) {
        if (id.is_number_integer()) {
            byId[id.get<int64_t>()] = name;
        }
    }
    return byId;
}

} // namespace

DataPackage::DataPackage(std::filesystem::path cacheDir) : m_cacheDir(std::move(cacheDir)) {}

std::filesystem::path DataPackage::cachePath(const std::string& game,
                                             const std::string& checksum) const {
    return m_cacheDir / (lettersAndDigits(game) + "-" + lettersAndDigits(checksum) + ".json");
}

bool DataPackage::loadFromCache(const std::string& game, const std::string& checksum) {
    {
        const std::scoped_lock lock(m_mutex);
        const auto it = m_games.find(game);
        if (it != m_games.end() && !checksum.empty() && it->second.checksum == checksum) {
            return true; // already loaded this version in this process
        }
    }
    std::ifstream file(cachePath(game, checksum));
    if (!file.is_open()) {
        return false;
    }
    const json package = json::parse(file, nullptr, false);
    if (package.is_discarded() || !package.is_object()) {
        return false;
    }
    store(game, package);
    return true;
}

void DataPackage::ingest(const std::string& game, const json& package, bool writeCache) {
    store(game, package);
    const std::string checksum = package.value("checksum", std::string{});
    if (!writeCache || checksum.empty()) {
        return;
    }
    std::error_code ec;
    std::filesystem::create_directories(m_cacheDir, ec);
    std::ofstream out(cachePath(game, checksum));
    if (out.is_open()) {
        out << package.dump();
    }
}

std::string DataPackage::itemName(const std::string& game, int64_t id) const {
    const std::scoped_lock lock(m_mutex);
    const auto games = m_games.find(game);
    if (games == m_games.end()) {
        return {};
    }
    const auto name = games->second.items.find(id);
    return name == games->second.items.end() ? std::string{} : name->second;
}

std::string DataPackage::locationName(const std::string& game, int64_t id) const {
    const std::scoped_lock lock(m_mutex);
    const auto games = m_games.find(game);
    if (games == m_games.end()) {
        return {};
    }
    const auto name = games->second.locations.find(id);
    return name == games->second.locations.end() ? std::string{} : name->second;
}

void DataPackage::clear() {
    const std::scoped_lock lock(m_mutex);
    m_games.clear();
}

void DataPackage::store(const std::string& game, const json& package) {
    Names names;
    names.checksum = package.value("checksum", std::string{});
    names.items = invert(package, "item_name_to_id");
    names.locations = invert(package, "location_name_to_id");
    const std::scoped_lock lock(m_mutex);
    m_games[game] = std::move(names);
}

} // namespace gdl::archipelago::ap
```

In `src/engine/CMakeLists.txt` add `archipelago/ApDataPackage.h` and `archipelago/ApDataPackage.cpp` to the archipelago group.

- [x] **Step 4: Run to verify it passes**

Run: `cmake --build build/windows-ninja-debug --target tests` then `build\windows-ninja-debug\bin\tests.exe "[datapackage]"`
Expected: `All tests passed`.

- [x] **Step 5: Commit**

```bash
git add src/engine/archipelago/ApDataPackage.* src/engine/CMakeLists.txt tests/engine/archipelago/ApTestSupport.h tests/engine/archipelago/ApDataPackageTests.cpp tests/CMakeLists.txt
git commit -m "feat(archipelago): add data package names with disk cache" -m "Plane: GAUNTLETDA-12"
```

---

### Task 5: Transport interface, session data holder, and test support

**Files:**
- Create: `src/engine/archipelago/ApTransport.h`
- Create: `src/engine/archipelago/ApSessionData.h`
- Modify: `tests/engine/archipelago/ApTestSupport.h` (add `FakeTransport` and packet helpers)

These have no behavior of their own. They compile as part of Task 6's tests.

- [x] **Step 1: Write the transport interface**

`src/engine/archipelago/ApTransport.h`:

```cpp
#pragma once
#include <functional>
#include <string>

namespace gdl::archipelago::ap {

/**
 * The network connection under a Session: a WebSocket that reconnects on its own. Handlers run
 * on the transport's thread. stop() blocks until that thread has finished, so no handler runs
 * after it returns.
 */
class Transport {
public:
    struct Handlers {
        std::function<void()> onOpen;
        std::function<void(const std::string& text)> onMessage;
        std::function<void()> onClosed; // a failed attempt or a closed connection
    };

    virtual ~Transport() = default;

    virtual void setHandlers(Handlers handlers) = 0;
    virtual void setUrl(const std::string& url) = 0;
    virtual void start() = 0;
    virtual void stop() = 0;
    /** Sends a text frame. False when the socket is not open. */
    virtual bool send(const std::string& text) = 0;
    virtual bool isOpen() const = 0;
};

} // namespace gdl::archipelago::ap
```

`src/engine/archipelago/ApSessionData.h`:

```cpp
#pragma once
#include <mutex>
#include <utility>

#include "engine/archipelago/ApTypes.h"

namespace gdl::archipelago::ap {

/** One SessionSnapshot behind a mutex. The network thread writes; any thread reads copies. */
class SessionData {
public:
    SessionSnapshot snapshot() const {
        const std::scoped_lock lock(m_mutex);
        return m_data;
    }

    /** Runs fn(const SessionSnapshot&) under the lock and returns its result. */
    template <typename Fn> auto read(Fn&& fn) const {
        const std::scoped_lock lock(m_mutex);
        return fn(m_data);
    }

    /** Runs fn(SessionSnapshot&) under the lock and returns its result. fn must not call back
     * into this object. */
    template <typename Fn> auto update(Fn&& fn) {
        const std::scoped_lock lock(m_mutex);
        return fn(m_data);
    }

    void reset() {
        const std::scoped_lock lock(m_mutex);
        m_data = SessionSnapshot{};
    }

private:
    mutable std::mutex m_mutex;
    SessionSnapshot m_data;
};

} // namespace gdl::archipelago::ap
```

- [x] **Step 2: Extend the test support**

Replace the contents of `tests/engine/archipelago/ApTestSupport.h` with:

```cpp
#pragma once
#include <atomic>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "engine/archipelago/ApSession.h"
#include "engine/archipelago/ApTransport.h"

namespace gdl::archipelago::ap::testing {

/** A fresh, unique directory under the system temp directory. The caller removes it. */
inline std::filesystem::path makeTempDir() {
    static std::atomic<int> counter{0};
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    return std::filesystem::temp_directory_path() /
           ("gdl-ap-" + std::to_string(++counter) + "-" + std::to_string(stamp));
}

/** A transport that records what is sent and lets a test push events in. */
class FakeTransport final : public Transport {
public:
    void setHandlers(Handlers handlers) override { m_handlers = std::move(handlers); }
    void setUrl(const std::string& url) override { urls.push_back(url); }
    void start() override { ++startCount; }
    void stop() override {
        ++stopCount;
        open = false;
    }
    bool send(const std::string& text) override {
        if (!open) {
            return false;
        }
        sent.push_back(text);
        return true;
    }
    bool isOpen() const override { return open; }

    /** The socket connects. */
    void openSocket() {
        open = true;
        if (m_handlers.onOpen) {
            m_handlers.onOpen();
        }
    }
    /** The server sends a packet array. */
    void receive(const std::string& text) {
        if (m_handlers.onMessage) {
            m_handlers.onMessage(text);
        }
    }
    /** The connection drops, or an attempt to connect fails. */
    void drop() {
        open = false;
        if (m_handlers.onClosed) {
            m_handlers.onClosed();
        }
    }
    nlohmann::json sentJson(size_t index) const { return nlohmann::json::parse(sent.at(index))[0]; }
    nlohmann::json lastSentJson() const { return sentJson(sent.size() - 1); }

    bool open = false;
    int startCount = 0;
    int stopCount = 0;
    std::vector<std::string> urls;
    std::vector<std::string> sent;

private:
    Handlers m_handlers;
};

/** RoomInfo for a room with games "Gauntlet" and "Other". */
inline std::string roomInfoPacket(const std::string& checksumsJson = "{}") {
    return R"([{"cmd":"RoomInfo","version":{"major":0,"minor":5,"build":1,"class":"Version"},)"
           R"("generator_version":{"major":0,"minor":5,"build":1,"class":"Version"},)"
           R"("tags":["AP"],"password":false,"permissions":{"release":6,"collect":6,"remaining":0},)"
           R"("hint_cost":10,"location_check_points":1,"games":["Gauntlet","Other"],)"
           R"("datapackage_checksums":)" +
           checksumsJson + R"(,"seed_name":"SEED123","time":1700000000.5}])";
}

/** Connected for slot 2 ("tester", game Gauntlet) with slot 1 ("Alice", game Other). */
inline std::string connectedPacket() {
    return R"([{"cmd":"Connected","team":0,"slot":2,)"
           R"("players":[{"team":0,"slot":1,"alias":"Alice","name":"Alice"},)"
           R"({"team":0,"slot":2,"alias":"Tester","name":"tester"}],)"
           R"("missing_locations":[300,301],"checked_locations":[100],)"
           R"("slot_data":{"valid_locations":[100,101],"chest_randomization":1,"unused":5},)"
           R"("slot_info":{"1":{"name":"Alice","game":"Other","type":1,"group_members":[]},)"
           R"("2":{"name":"tester","game":"Gauntlet","type":1,"group_members":[]}},)"
           R"("hint_points":0}])";
}

/** The data packages for both games. Checksums g1 and o1 match handshakeWithPackages(). */
inline std::string dataPackagePacket() {
    return R"([{"cmd":"DataPackage","data":{"games":{)"
           R"("Gauntlet":{"checksum":"g1","item_name_to_id":{"Apple":1010,"Key":1008},)"
           R"("location_name_to_id":{"Chest 1":100,"Chest 2":101}},)"
           R"("Other":{"checksum":"o1","item_name_to_id":{"Sword":5000},)"
           R"("location_name_to_id":{"Cave":7000}}}}}])";
}

} // namespace gdl::archipelago::ap::testing
```

- [x] **Step 3: Commit**

```bash
git add src/engine/archipelago/ApTransport.h src/engine/archipelago/ApSessionData.h tests/engine/archipelago/ApTestSupport.h
git commit -m "feat(archipelago): add transport interface and session data holder" -m "Plane: GAUNTLETDA-12"
```

(The build is exercised in Task 6, because `ApTestSupport.h` includes `ApSession.h`, created there.)

---

### Task 6: Session handshake, connection status, stored room data (FR-006 to FR-012, FR-016 to FR-021, FR-027 to FR-029)

**Files:**
- Create: `src/engine/archipelago/ApSession.h`
- Create: `src/engine/archipelago/ApSession.cpp`
- Create: `tests/engine/archipelago/ApSessionTests.cpp`
- Modify: `src/engine/CMakeLists.txt`, `tests/CMakeLists.txt`

- [x] **Step 1: Write the failing tests**

Create `tests/engine/archipelago/ApSessionTests.cpp` with the harness and the handshake tests. Later tasks append more tests to this file.

```cpp
#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <map>
#include <memory>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "engine/archipelago/ApSession.h"
#include "engine/archipelago/ApTestSupport.h"

using nlohmann::json;
namespace ap = gdl::archipelago::ap;
using ap::testing::FakeTransport;
using ap::testing::connectedPacket;
using ap::testing::dataPackagePacket;
using ap::testing::roomInfoPacket;
namespace fs = std::filesystem;

namespace {

constexpr const char* kChecksums = R"({"Gauntlet":"g1","Other":"o1"})";

/** A Session on a FakeTransport, with every callback recorded in order. */
struct Harness {
    FakeTransport* transport = nullptr;
    fs::path cacheDir;
    bool ownsCacheDir = false;
    std::unique_ptr<ap::Session> session;
    std::vector<std::string> events;
    std::vector<ap::ItemTransfer> items;
    std::vector<bool> notifies;
    std::vector<ap::ScoutedLocation> scouts;
    std::vector<std::string> logs;
    std::map<std::string, std::string> slotValues;

    explicit Harness(const std::string& address = "127.0.0.1:38281", fs::path dir = {}) {
        ownsCacheDir = dir.empty();
        cacheDir = ownsCacheDir ? ap::testing::makeTempDir() : std::move(dir);
        auto fake = std::make_unique<FakeTransport>();
        transport = fake.get();
        session = std::make_unique<ap::Session>(std::move(fake), cacheDir);

        ap::Callbacks callbacks;
        callbacks.onItemsCleared = [this] { events.push_back("clear"); };
        callbacks.onItemReceived = [this](const ap::ItemTransfer& transfer, bool notify) {
            items.push_back(transfer);
            notifies.push_back(notify);
            events.push_back("item:" + std::to_string(transfer.itemId));
        };
        callbacks.onLocationChecked = [this](int64_t id) {
            events.push_back("checked:" + std::to_string(id));
        };
        callbacks.onLocationInfo = [this](const std::vector<ap::ScoutedLocation>& found) {
            scouts.insert(scouts.end(), found.begin(), found.end());
        };
        callbacks.onLog = [this](const std::string& message) { logs.push_back(message); };
        session->configure({address, "Gauntlet", "tester", ""}, std::move(callbacks));
        for (const std::string key : {"valid_locations", "chest_randomization"}) {
            session->registerSlotData(key, [this, key](const std::string& value) {
                events.push_back("slot:" + key);
                slotValues[key] = value;
            });
        }
        session->start();
    }

    ~Harness() {
        session.reset();
        if (ownsCacheDir) {
            std::error_code ec;
            fs::remove_all(cacheDir, ec);
        }
    }

    /** Connects with no data packages to fetch, so Authenticated follows Connected at once. */
    void handshakeWithoutPackages() {
        transport->openSocket();
        transport->receive(roomInfoPacket());
        transport->receive(connectedPacket());
    }

    /** Connects and loads both data packages from the (empty) cache via the server. */
    void handshakeWithPackages() {
        transport->openSocket();
        transport->receive(roomInfoPacket(kChecksums));
        transport->receive(connectedPacket());
        transport->receive(dataPackagePacket());
    }
};

} // namespace

TEST_CASE("RoomInfo makes the library send the Connect packet", "[archipelago][ap][session]") {
    Harness h;
    CHECK(h.session->status() == ap::ConnectionStatus::Disconnected);
    h.transport->openSocket();
    CHECK(h.session->status() == ap::ConnectionStatus::Connected);
    h.transport->receive(roomInfoPacket());
    REQUIRE(h.transport->sent.size() == 1);
    const json connect = h.transport->sentJson(0);
    CHECK(connect["cmd"] == "Connect");
    CHECK(connect["game"] == "Gauntlet");
    CHECK(connect["name"] == "tester");
    CHECK(connect["password"] == "");
    CHECK(connect["items_handling"] == 7);
    CHECK(connect["tags"].empty());
    CHECK(connect["uuid"].is_string());
    CHECK(connect["version"] ==
          json({{"major", 0}, {"minor", 5}, {"build", 1}, {"class", "Version"}}));
}

TEST_CASE("Connected delivers clear, checked locations, then slot data, then Sync",
          "[archipelago][ap][session]") {
    Harness h;
    h.handshakeWithoutPackages();
    // Slot data keys arrive in the JSON object's key order (alphabetical).
    CHECK(h.events == std::vector<std::string>{"clear", "checked:100", "slot:chest_randomization",
                                               "slot:valid_locations"});
    CHECK(h.slotValues["valid_locations"] == "[100,101]");
    CHECK(h.slotValues["chest_randomization"] == "1");
    REQUIRE(h.transport->sent.size() == 2);
    CHECK(h.transport->sentJson(1)["cmd"] == "Sync");
    CHECK(h.session->status() == ap::ConnectionStatus::Authenticated);
    CHECK(h.session->slot() == 2);
}

TEST_CASE("an unmapped slot data key is logged and skipped", "[archipelago][ap][session]") {
    Harness h;
    h.handshakeWithoutPackages();
    bool logged = false;
    for (const std::string& line : h.logs) {
        logged = logged || line.find("Unmapped slot data key 'unused'") != std::string::npos;
    }
    CHECK(logged);
}

TEST_CASE("Authenticated waits for the data packages", "[archipelago][ap][session]") {
    Harness h;
    h.transport->openSocket();
    h.transport->receive(roomInfoPacket(kChecksums));
    h.transport->receive(connectedPacket());
    CHECK(h.session->status() == ap::ConnectionStatus::Connected);
    REQUIRE(h.transport->sent.size() == 2);
    const json request = h.transport->sentJson(1);
    CHECK(request["cmd"] == "GetDataPackage");
    CHECK(request["games"] == json::array({"Gauntlet", "Other"}));

    h.transport->receive(dataPackagePacket());
    CHECK(h.session->status() == ap::ConnectionStatus::Authenticated);
    CHECK(h.transport->lastSentJson()["cmd"] == "Sync");
    CHECK(h.session->itemName("Gauntlet", 1010) == "Apple");
    CHECK(h.session->locationName("Other", 7000) == "Cave");
    CHECK(fs::exists(h.cacheDir / "Gauntlet-g1.json"));
    CHECK(fs::exists(h.cacheDir / "Other-o1.json"));
}

TEST_CASE("cached data packages are not requested again", "[archipelago][ap][session]") {
    Harness first;
    first.handshakeWithPackages();
    Harness second("127.0.0.1:38281", first.cacheDir);
    second.transport->openSocket();
    second.transport->receive(roomInfoPacket(kChecksums));
    second.transport->receive(connectedPacket());
    CHECK(second.transport->sentJson(1)["cmd"] == "Sync");
    CHECK(second.session->status() == ap::ConnectionStatus::Authenticated);
    CHECK(second.session->itemName("Gauntlet", 1010) == "Apple");
}

TEST_CASE("data packages are requested at most three games at a time", "[archipelago][ap][session]") {
    Harness h;
    h.transport->openSocket();
    h.transport->receive(roomInfoPacket(R"({"A":"1","B":"2","C":"3","D":"4"})"));
    h.transport->receive(connectedPacket());
    CHECK(h.transport->sentJson(1)["games"] == json::array({"A", "B", "C"}));

    const auto game = [](const char* checksum) {
        return json{{"checksum", checksum},
                    {"item_name_to_id", json::object()},
                    {"location_name_to_id", json::object()}};
    };
    json first = {{"cmd", "DataPackage"},
                  {"data", {{"games", {{"A", game("1")}, {"B", game("2")}, {"C", game("3")}}}}}};
    h.transport->receive(json::array({first}).dump());
    CHECK(h.transport->lastSentJson()["games"] == json::array({"D"}));
    CHECK(h.session->status() == ap::ConnectionStatus::Connected);

    json second = {{"cmd", "DataPackage"}, {"data", {{"games", {{"D", game("4")}}}}}};
    h.transport->receive(json::array({second}).dump());
    CHECK(h.transport->lastSentJson()["cmd"] == "Sync");
    CHECK(h.session->status() == ap::ConnectionStatus::Authenticated);
}

TEST_CASE("a refused connection stores the reasons", "[archipelago][ap][session]") {
    Harness h;
    h.transport->openSocket();
    h.transport->receive(roomInfoPacket());
    h.transport->receive(R"([{"cmd":"ConnectionRefused","errors":["InvalidPassword"]}])");
    CHECK(h.session->status() == ap::ConnectionStatus::ConnectionRefused);
    CHECK(h.session->refusalReasons() == std::vector<std::string>{"InvalidPassword"});
}

TEST_CASE("room info, players, location lists and slot data are stored",
          "[archipelago][ap][session]") {
    Harness h;
    h.handshakeWithPackages();
    const auto room = h.session->roomInfo();
    REQUIRE(room.has_value());
    CHECK(room->seedName == "SEED123");
    CHECK(room->hintCost == 10);
    CHECK(room->locationCheckPoints == 1);
    CHECK(room->version.minor == 5);
    CHECK(room->passwordRequired == false);
    CHECK(room->permissions.at("release") == 6);
    CHECK(room->games == std::vector<std::string>{"Gauntlet", "Other"});
    CHECK(room->datapackageChecksums.at("Gauntlet") == "g1");

    const ap::SessionSnapshot data = h.session->snapshot();
    CHECK(data.slot == 2);
    CHECK(data.team == 0);
    CHECK(data.players.size() == 3); // the server (slot 0) plus two players
    CHECK(data.players.at(1).name == "Alice");
    CHECK(data.players.at(1).game == "Other");
    CHECK(data.players.at(2).alias == "Tester");
    CHECK(data.checkedLocations == std::set<int64_t>{100});
    CHECK(data.missingLocations == std::set<int64_t>{300, 301});
    CHECK(json::parse(data.slotDataJson)["valid_locations"] == json::array({100, 101}));
}

TEST_CASE("a socket drop disconnects, and the next Connected resets the stored data",
          "[archipelago][ap][session]") {
    Harness h;
    h.handshakeWithPackages();
    h.transport->receive(
        R"([{"cmd":"ReceivedItems","index":0,"items":[{"item":1010,"location":100,"player":2,"flags":0}]}])");
    REQUIRE(h.session->snapshot().receivedItems.size() == 1);

    h.transport->drop();
    CHECK(h.session->status() == ap::ConnectionStatus::Disconnected);

    h.events.clear();
    h.transport->openSocket();
    h.transport->receive(roomInfoPacket(kChecksums));
    CHECK(h.transport->lastSentJson()["cmd"] == "Connect");
    h.transport->receive(connectedPacket());
    CHECK(h.events.front() == "clear");
    CHECK(h.session->snapshot().receivedItems.empty());
    CHECK(h.session->status() == ap::ConnectionStatus::Authenticated);
}

TEST_CASE("an address without a scheme falls back from wss to ws after three failures",
          "[archipelago][ap][session]") {
    Harness h("example.org");
    CHECK(h.transport->urls.back() == "wss://example.org:38281");
    h.transport->drop();
    h.transport->drop();
    CHECK(h.transport->urls.back() == "wss://example.org:38281");
    h.transport->drop();
    CHECK(h.transport->urls.back() == "ws://example.org:38281");
}

TEST_CASE("an explicit scheme never falls back", "[archipelago][ap][session]") {
    Harness h("wss://example.org:1");
    for (int i = 0; i < 6; ++i) {
        h.transport->drop();
    }
    CHECK(h.transport->urls.size() == 1);
    CHECK(h.transport->urls.back() == "wss://example.org:1");
}

TEST_CASE("a wss connection that authenticated is not downgraded", "[archipelago][ap][session]") {
    Harness h("example.org");
    h.handshakeWithoutPackages();
    for (int i = 0; i < 4; ++i) {
        h.transport->drop();
    }
    CHECK(h.transport->urls.back() == "wss://example.org:38281");
}

TEST_CASE("shutdown stops the transport, clears the data, and is safe to repeat",
          "[archipelago][ap][session]") {
    Harness h;
    h.handshakeWithoutPackages();
    h.session->shutdown();
    CHECK(h.transport->stopCount == 1);
    CHECK(h.session->status() == ap::ConnectionStatus::Disconnected);
    CHECK(h.session->slot() == -1);
    h.events.clear();
    h.transport->receive(connectedPacket()); // a late packet is ignored
    CHECK(h.events.empty());
    h.session->shutdown();
    CHECK(h.transport->stopCount == 1);
}

TEST_CASE("a session that was never configured can be shut down", "[archipelago][ap][session]") {
    ap::Session session(std::make_unique<FakeTransport>(), ap::testing::makeTempDir());
    session.shutdown();
    session.shutdown();
    CHECK(session.status() == ap::ConnectionStatus::Disconnected);
    CHECK(session.slot() == -1);
}
```

Add `engine/archipelago/ApSessionTests.cpp` to `tests/CMakeLists.txt` after `ApDataPackageTests.cpp`.

- [x] **Step 2: Run to verify it fails**

Run: `cmake --build build/windows-ninja-debug --target tests`
Expected: FAIL, `cannot open include file: 'engine/archipelago/ApSession.h'`.

- [x] **Step 3: Write the session header**

`src/engine/archipelago/ApSession.h`:

```cpp
#pragma once
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "engine/archipelago/ApTransport.h"
#include "engine/archipelago/ApTypes.h"

namespace gdl::archipelago::ap {

struct ConnectionInfo {
    std::string address;  // as typed; see parseEndpoint
    std::string game;
    std::string slotName;
    std::string password;
};

/** Handlers the library calls on the network thread. Any may be empty. */
struct Callbacks {
    /** Start of every (re)connection, before checked locations and slot data. */
    std::function<void()> onItemsCleared;
    /** One owned item, in the server's order. notify is false for the initial replay. */
    std::function<void(const ItemTransfer&, bool notify)> onItemReceived;
    std::function<void(int64_t locationId)> onLocationChecked;
    std::function<void(const std::vector<ScoutedLocation>&)> onLocationInfo;
    std::function<void(const std::string&)> onLog;
};

/**
 * The Archipelago protocol for one connection: handshake, packet handling, everything the server
 * sends stored in a SessionSnapshot, and sends. Knows nothing about the game.
 *
 * Reads (status(), snapshot(), ...) are safe from any thread. configure(), registerSlotData(),
 * start() and shutdown() are called from one thread (the game thread).
 */
class Session {
public:
    Session(std::unique_ptr<Transport> transport, std::filesystem::path dataPackageDir);
    ~Session();
    Session(const Session&) = delete;
    Session& operator=(const Session&) = delete;

    /** Prepares a connection and resets stored data. Call before start(). */
    void configure(const ConnectionInfo& info, Callbacks callbacks);
    /** Calls handler with the raw JSON text of slot data `key` on every Connected packet. */
    void registerSlotData(std::string key, std::function<void(const std::string&)> handler);
    /** Begins connecting without blocking. No-op unless configured. */
    void start();
    /** Stops the network thread, clears stored data, callbacks and slot handlers. Idempotent and
     * safe when never configured. */
    void shutdown();
    bool isConfigured() const;

    ConnectionStatus status() const;
    /** The local player's slot, or -1 before the Connected packet. */
    int slot() const;
    SessionSnapshot snapshot() const;
    /** Empty until the server's RoomInfo arrives. */
    std::optional<RoomInfo> roomInfo() const;
    std::vector<std::string> refusalReasons() const;
    /** Every item transfer of this connection, in arrival order. */
    std::vector<ItemTransfer> transfers() const;
    std::vector<ItemTransfer> transfers(TransferDirection direction) const;
    /** Empty when the game or id is unknown. */
    std::string itemName(const std::string& game, int64_t id) const;
    std::string locationName(const std::string& game, int64_t id) const;

    /** Each returns false (and logs) when the socket is not open. */
    bool sendLocationChecks(const std::set<int64_t>& locations);
    bool sendLocationScouts(const std::set<int64_t>& locations, bool createAsHint);
    bool sendStoryComplete();

    /** Transport entry points. Public so tests can drive a session without a socket. */
    void handleOpen();
    void handleClosed();
    void handleMessage(const std::string& text);

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace gdl::archipelago::ap
```

- [x] **Step 4: Write the session implementation (handshake part)**

`src/engine/archipelago/ApSession.cpp`. This task writes everything except `onReceivedItems`, `onLocationInfo`, `onRoomUpdate`, `onPrintJson` bodies (Task 8 fills them; they are declared and stubbed as empty here so the dispatch table compiles).

```cpp
#include "engine/archipelago/ApSession.h"

#include <algorithm>
#include <atomic>
#include <map>
#include <nlohmann/json.hpp>
#include <random>
#include <utility>

#include "engine/archipelago/ApDataPackage.h"
#include "engine/archipelago/ApEndpoint.h"
#include "engine/archipelago/ApPackets.h"
#include "engine/archipelago/ApSessionData.h"

namespace gdl::archipelago::ap {
namespace {

using json = nlohmann::json;

constexpr int kFallbackAfterFailures = 3;
constexpr size_t kMaxGamesPerRequest = 3;
constexpr int kServerSlot = 0;

Version parseVersion(const json& value) {
    return Version{value.value("major", 0), value.value("minor", 0), value.value("build", 0)};
}

/** The slot-0 "Archipelago" server player plus every player the Connected packet lists. */
std::map<int, Player> parsePlayers(const json& connected) {
    std::map<int, Player> players;
    Player server;
    server.team = -1;
    server.slot = kServerSlot;
    server.name = "Archipelago";
    server.alias = "Archipelago";
    server.game = "__Server";
    players[kServerSlot] = server;

    const json slotInfo = connected.value("slot_info", json::object());
    for (const json& entry : connected.value("players", json::array())) {
        Player player;
        player.team = entry.value("team", 0);
        player.slot = entry.value("slot", -1);
        player.name = entry.value("name", std::string{});
        player.alias = entry.value("alias", std::string{});
        const auto info = slotInfo.find(std::to_string(player.slot));
        if (info != slotInfo.end() && info->is_object()) {
            player.game = info->value("game", std::string{});
        }
        players[player.slot] = player;
    }
    return players;
}

Player playerIn(const SessionSnapshot& snapshot, int slot) {
    const auto found = snapshot.players.find(slot);
    if (found != snapshot.players.end()) {
        return found->second;
    }
    Player unknown;
    unknown.slot = slot;
    return unknown;
}

} // namespace

struct Session::Impl {
    std::unique_ptr<Transport> transport;
    DataPackage dataPackage;
    SessionData data;
    Callbacks callbacks;
    std::map<std::string, std::function<void(const std::string&)>> slotHandlers;
    ConnectionInfo info;
    Endpoint endpoint;
    bool configured = false;
    bool secure = true;           // the scheme currently in use
    bool secureSucceeded = false; // a wss connection authenticated in this session
    bool handshaking = false;     // between Connected and Authenticated
    int failedAttempts = 0;
    std::vector<std::string> pendingGames;
    std::vector<std::string> lastBatch;
    std::atomic<bool> stopping{false};

    Impl(std::unique_ptr<Transport> t, std::filesystem::path dir)
        : transport(std::move(t)), dataPackage(std::move(dir)) {}

    void log(const std::string& message) const {
        if (callbacks.onLog) {
            callbacks.onLog(message);
        }
    }

    bool send(const std::string& packet) {
        if (transport->send(packet)) {
            return true;
        }
        log("Not connected. Send will fail.");
        return false;
    }

    void dispatch(const json& packet);
    void onRoomInfo(const json& packet);
    void onConnected(const json& packet);
    void onConnectionRefused(const json& packet);
    void onDataPackage(const json& packet);
    void onReceivedItems(const json& packet);
    void onLocationInfo(const json& packet);
    void onRoomUpdate(const json& packet);
    void onPrintJson(const json& packet);

    void deliverSlotData(const json& slotData);
    void beginDataPackages();
    void advanceHandshake();
    void finishHandshake();
};

void Session::Impl::dispatch(const json& packet) {
    using Handler = void (Session::Impl::*)(const json&);
    static const std::map<std::string, Handler> handlers = {
        {"RoomInfo", &Session::Impl::onRoomInfo},
        {"Connected", &Session::Impl::onConnected},
        {"ConnectionRefused", &Session::Impl::onConnectionRefused},
        {"DataPackage", &Session::Impl::onDataPackage},
        {"ReceivedItems", &Session::Impl::onReceivedItems},
        {"LocationInfo", &Session::Impl::onLocationInfo},
        {"RoomUpdate", &Session::Impl::onRoomUpdate},
        {"PrintJSON", &Session::Impl::onPrintJson},
    };
    const auto handler = handlers.find(packet.at("cmd").get<std::string>());
    if (handler != handlers.end()) {
        (this->*(handler->second))(packet);
    }
}

void Session::Impl::onRoomInfo(const json& packet) {
    RoomInfo room;
    room.version = parseVersion(packet.value("version", json::object()));
    room.generatorVersion = parseVersion(packet.value("generator_version", json::object()));
    room.tags = packet.value("tags", std::vector<std::string>{});
    room.passwordRequired = packet.value("password", false);
    room.permissions = packet.value("permissions", std::map<std::string, int>{});
    room.hintCost = packet.value("hint_cost", 0);
    room.locationCheckPoints = packet.value("location_check_points", 0);
    room.datapackageChecksums =
        packet.value("datapackage_checksums", std::map<std::string, std::string>{});
    room.games = packet.value("games", std::vector<std::string>{});
    if (room.games.empty()) {
        for (const auto& [game, checksum] : room.datapackageChecksums) {
            room.games.push_back(game);
        }
    }
    room.seedName = packet.value("seed_name", std::string{});
    room.time = packet.value("time", 0.0);

    const bool authenticated = data.update([&](SessionSnapshot& s) {
        s.roomInfo = room;
        s.hasRoomInfo = true;
        return s.authenticated;
    });
    if (authenticated) {
        return; // already connected on this socket
    }

    std::mt19937_64 random{std::random_device{}()};
    ConnectParams params;
    params.game = info.game;
    params.slotName = info.slotName;
    params.password = info.password;
    params.uuid = std::to_string(random());
    send(connectPacket(params));
}

void Session::Impl::onConnected(const json& packet) {
    const int slot = packet.at("slot").get<int>();
    const auto checked = packet.value("checked_locations", std::vector<int64_t>{});
    const auto missing = packet.value("missing_locations", std::vector<int64_t>{});
    std::map<int, Player> players = parsePlayers(packet);
    const auto self = players.find(slot);
    if (self != players.end() && self->second.game.empty()) {
        self->second.game = info.game;
    }
    json slotData = packet.value("slot_data", json::object());
    if (!slotData.is_object()) {
        slotData = json::object();
    }

    // Everything from the previous connection goes; the slot is set before the item-clear
    // callback runs so the client can read it from there.
    data.update([&](SessionSnapshot& s) {
        s.authenticated = false;
        s.slot = slot;
        s.team = packet.value("team", 0);
        s.players = std::move(players);
        s.checkedLocations = std::set<int64_t>(checked.begin(), checked.end());
        s.missingLocations = std::set<int64_t>(missing.begin(), missing.end());
        s.slotDataJson = slotData.dump();
        s.receivedItems.clear();
        s.transfers.clear();
        s.scouted.clear();
    });

    if (callbacks.onItemsCleared) {
        callbacks.onItemsCleared();
    }
    if (callbacks.onLocationChecked) {
        for (const int64_t id : checked) {
            callbacks.onLocationChecked(id);
        }
    }
    deliverSlotData(slotData);
    handshaking = true;
    beginDataPackages();
}

void Session::Impl::deliverSlotData(const json& slotData) {
    for (const auto& [key, value] : slotData.items()) {
        const auto handler = slotHandlers.find(key);
        if (handler != slotHandlers.end()) {
            handler->second(value.dump());
        } else {
            log("Unmapped slot data key '" + key + "'");
        }
    }
}

void Session::Impl::beginDataPackages() {
    pendingGames.clear();
    lastBatch.clear();
    const auto checksums = data.read(
        [](const SessionSnapshot& s) { return s.roomInfo.datapackageChecksums; });
    for (const auto& [game, checksum] : checksums) {
        if (!dataPackage.loadFromCache(game, checksum)) {
            pendingGames.push_back(game);
        }
    }
    advanceHandshake();
}

void Session::Impl::advanceHandshake() {
    if (pendingGames.empty()) {
        finishHandshake();
        return;
    }
    const size_t count = std::min(kMaxGamesPerRequest, pendingGames.size());
    lastBatch.assign(pendingGames.begin(), pendingGames.begin() + static_cast<long>(count));
    send(getDataPackagePacket(lastBatch));
}

void Session::Impl::finishHandshake() {
    handshaking = false;
    send(syncPacket());
    data.update([](SessionSnapshot& s) {
        s.authenticated = true;
        s.refused = false;
        s.refusalReasons.clear();
    });
    if (secure) {
        secureSucceeded = true;
    }
    log("Authenticated");
}

void Session::Impl::onDataPackage(const json& packet) {
    if (!handshaking) {
        return;
    }
    for (const auto& [game, package] : packet.at("data").at("games").items()) {
        dataPackage.ingest(game, package, true);
        log("Game cache updated for " + game);
        std::erase(pendingGames, game);
    }
    for (const std::string& game : lastBatch) {
        std::erase(pendingGames, game); // asked for but not returned: names stay empty
    }
    lastBatch.clear();
    advanceHandshake();
}

void Session::Impl::onConnectionRefused(const json& packet) {
    const auto errors = packet.value("errors", std::vector<std::string>{});
    handshaking = false;
    data.update([&](SessionSnapshot& s) {
        s.authenticated = false;
        s.refused = true;
        s.refusalReasons = errors;
    });
    log("Archipelago server refused the connection. Check password, name and address.");
}

// Filled in by the next task.
void Session::Impl::onReceivedItems(const json&) {}
void Session::Impl::onLocationInfo(const json&) {}
void Session::Impl::onRoomUpdate(const json&) {}
void Session::Impl::onPrintJson(const json&) {}

Session::Session(std::unique_ptr<Transport> transport, std::filesystem::path dataPackageDir)
    : m_impl(std::make_unique<Impl>(std::move(transport), std::move(dataPackageDir))) {
    Transport::Handlers handlers;
    handlers.onOpen = [this] { handleOpen(); };
    handlers.onMessage = [this](const std::string& text) { handleMessage(text); };
    handlers.onClosed = [this] { handleClosed(); };
    m_impl->transport->setHandlers(std::move(handlers));
}

Session::~Session() {
    shutdown();
}

void Session::configure(const ConnectionInfo& info, Callbacks callbacks) {
    m_impl->info = info;
    m_impl->callbacks = std::move(callbacks);
    m_impl->endpoint = parseEndpoint(info.address);
    m_impl->secure = m_impl->endpoint.secure.value_or(true);
    m_impl->secureSucceeded = false;
    m_impl->handshaking = false;
    m_impl->failedAttempts = 0;
    m_impl->pendingGames.clear();
    m_impl->lastBatch.clear();
    m_impl->data.reset();
    m_impl->dataPackage.clear();
    m_impl->stopping = false;
    m_impl->transport->setUrl(endpointUrl(m_impl->endpoint, m_impl->secure));
    m_impl->configured = true;
    m_impl->log("Using server address: '" + m_impl->endpoint.hostPort + "'");
}

void Session::registerSlotData(std::string key, std::function<void(const std::string&)> handler) {
    m_impl->slotHandlers[std::move(key)] = std::move(handler);
}

void Session::start() {
    if (!m_impl->configured) {
        return;
    }
    m_impl->transport->start();
}

void Session::shutdown() {
    if (!m_impl->configured) {
        return;
    }
    m_impl->stopping = true;
    m_impl->transport->stop(); // joins the network thread: no handler runs after this
    m_impl->data.reset();
    m_impl->dataPackage.clear();
    m_impl->pendingGames.clear();
    m_impl->lastBatch.clear();
    m_impl->slotHandlers.clear();
    m_impl->callbacks = Callbacks{};
    m_impl->handshaking = false;
    m_impl->configured = false;
}

bool Session::isConfigured() const {
    return m_impl->configured;
}

ConnectionStatus Session::status() const {
    return m_impl->data.read([](const SessionSnapshot& s) { return s.status(); });
}

int Session::slot() const {
    return m_impl->data.read([](const SessionSnapshot& s) { return s.slot; });
}

SessionSnapshot Session::snapshot() const {
    return m_impl->data.snapshot();
}

std::optional<RoomInfo> Session::roomInfo() const {
    return m_impl->data.read([](const SessionSnapshot& s) -> std::optional<RoomInfo> {
        if (!s.hasRoomInfo) {
            return std::nullopt;
        }
        return s.roomInfo;
    });
}

std::vector<std::string> Session::refusalReasons() const {
    return m_impl->data.read([](const SessionSnapshot& s) { return s.refusalReasons; });
}

std::vector<ItemTransfer> Session::transfers() const {
    return m_impl->data.read([](const SessionSnapshot& s) { return s.transfers; });
}

std::vector<ItemTransfer> Session::transfers(TransferDirection direction) const {
    return m_impl->data.read([direction](const SessionSnapshot& s) {
        std::vector<ItemTransfer> matching;
        std::ranges::copy_if(s.transfers, std::back_inserter(matching),
                             [direction](const ItemTransfer& t) { return t.direction == direction; });
        return matching;
    });
}

std::string Session::itemName(const std::string& game, int64_t id) const {
    return m_impl->dataPackage.itemName(game, id);
}

std::string Session::locationName(const std::string& game, int64_t id) const {
    return m_impl->dataPackage.locationName(game, id);
}

bool Session::sendLocationChecks(const std::set<int64_t>& locations) {
    return m_impl->send(locationChecksPacket(locations));
}

bool Session::sendLocationScouts(const std::set<int64_t>& locations, bool createAsHint) {
    return m_impl->send(locationScoutsPacket(locations, createAsHint));
}

bool Session::sendStoryComplete() {
    return m_impl->send(statusUpdatePacket(kClientGoal));
}

void Session::handleOpen() {
    if (m_impl->stopping) {
        return;
    }
    m_impl->failedAttempts = 0;
    m_impl->data.update([](SessionSnapshot& s) { s.socketOpen = true; });
    m_impl->log("Connected to Archipelago");
}

void Session::handleClosed() {
    if (m_impl->stopping) {
        return;
    }
    m_impl->handshaking = false;
    m_impl->data.update([](SessionSnapshot& s) {
        s.socketOpen = false;
        s.authenticated = false;
    });
    ++m_impl->failedAttempts;
    m_impl->log("Error connecting to Archipelago. Failed attempts: " +
                std::to_string(m_impl->failedAttempts));
    const bool mayFallBack = !m_impl->endpoint.secure.has_value() && m_impl->secure &&
                             !m_impl->secureSucceeded &&
                             m_impl->failedAttempts >= kFallbackAfterFailures;
    if (mayFallBack) {
        m_impl->secure = false;
        m_impl->transport->setUrl(endpointUrl(m_impl->endpoint, false));
        m_impl->log("SSL connection failed. Attempting unencrypted...");
    }
}

void Session::handleMessage(const std::string& text) {
    if (m_impl->stopping) {
        return;
    }
    const json packets = json::parse(text, nullptr, false);
    if (packets.is_discarded() || !packets.is_array()) {
        m_impl->log("Ignoring a packet that is not a JSON array");
        return;
    }
    for (const json& packet : packets) {
        try {
            m_impl->dispatch(packet);
        } catch (const std::exception& e) {
            m_impl->log(std::string("Skipped a malformed packet: ") + e.what());
        }
    }
}

} // namespace gdl::archipelago::ap
```

In `src/engine/CMakeLists.txt` add `archipelago/ApTransport.h`, `archipelago/ApSessionData.h`, `archipelago/ApSession.h`, `archipelago/ApSession.cpp` to the archipelago group.

- [x] **Step 5: Run to verify it passes**

Run: `cmake --build build/windows-ninja-debug --target tests` then `build\windows-ninja-debug\bin\tests.exe "[session]"`
Expected: `All tests passed`.

- [x] **Step 6: Commit**

```bash
git add src/engine/archipelago/ApSession.* src/engine/archipelago/ApTransport.h src/engine/CMakeLists.txt tests/engine/archipelago/ApSessionTests.cpp tests/CMakeLists.txt
git commit -m "feat(archipelago): add session handshake and stored room data" -m "Plane: GAUNTLETDA-12"
```

---

### Task 7: Sends (FR-013 to FR-015)

**Files:**
- Modify: `tests/engine/archipelago/ApSessionTests.cpp` (append)

The send methods were written in Task 6. This task proves the wire form and the closed-socket behavior.

- [x] **Step 1: Write the tests**

Append to `tests/engine/archipelago/ApSessionTests.cpp`:

```cpp
TEST_CASE("location checks, scouts and the goal reach the server in protocol form",
          "[archipelago][ap][session]") {
    Harness h;
    h.handshakeWithoutPackages();

    CHECK(h.session->sendLocationChecks({101, 100}));
    json packet = h.transport->lastSentJson();
    CHECK(packet["cmd"] == "LocationChecks");
    CHECK(packet["locations"] == json::array({100, 101}));

    CHECK(h.session->sendLocationScouts({100}, false));
    packet = h.transport->lastSentJson();
    CHECK(packet["cmd"] == "LocationScouts");
    CHECK(packet["create_as_hint"] == 0);

    CHECK(h.session->sendStoryComplete());
    packet = h.transport->lastSentJson();
    CHECK(packet["cmd"] == "StatusUpdate");
    CHECK(packet["status"] == 30);
}

TEST_CASE("sends fail and log while the socket is closed", "[archipelago][ap][session]") {
    Harness h;
    h.handshakeWithoutPackages();
    h.transport->drop();
    const size_t sentBefore = h.transport->sent.size();
    CHECK_FALSE(h.session->sendLocationChecks({100}));
    CHECK_FALSE(h.session->sendLocationScouts({100}, false));
    CHECK_FALSE(h.session->sendStoryComplete());
    CHECK(h.transport->sent.size() == sentBefore);
    CHECK(h.logs.back() == "Not connected. Send will fail.");
}
```

- [x] **Step 2: Run to verify they pass**

Run: `cmake --build build/windows-ninja-debug --target tests` then `build\windows-ninja-debug\bin\tests.exe "[session]"`
Expected: `All tests passed`.

- [x] **Step 3: Commit**

```bash
git add tests/engine/archipelago/ApSessionTests.cpp
git commit -m "test(archipelago): cover outgoing packets through the session" -m "Plane: GAUNTLETDA-12"
```

---

### Task 8: Items, scouts, room updates, and sender/receiver records (FR-017, FR-018, FR-022, FR-023, FR-030 to FR-038)

**Files:**
- Modify: `tests/engine/archipelago/ApSessionTests.cpp` (append tests)
- Modify: `src/engine/archipelago/ApSession.cpp` (replace the four stub handlers; add `makeTransfer`)

- [x] **Step 1: Write the failing tests**

Append to `tests/engine/archipelago/ApSessionTests.cpp`:

```cpp
namespace {

constexpr const char* kReceivedFirst =
    R"([{"cmd":"ReceivedItems","index":0,"items":[)"
    R"({"item":1010,"location":100,"player":2,"flags":0},)"
    R"({"item":1008,"location":7000,"player":1,"flags":1}]}])";

} // namespace

TEST_CASE("received items name their sender and receiver", "[archipelago][ap][session]") {
    Harness h;
    h.handshakeWithPackages();
    h.events.clear();
    h.transport->receive(kReceivedFirst);

    REQUIRE(h.items.size() == 2);
    CHECK(h.events == std::vector<std::string>{"item:1010", "item:1008"});
    CHECK(h.notifies == std::vector<bool>{false, false}); // the initial replay

    const ap::ItemTransfer& own = h.items[0];
    CHECK(own.direction == ap::TransferDirection::Own);
    CHECK(own.itemName == "Apple");
    CHECK(own.locationName == "Chest 1");
    CHECK(own.sender.slot == 2);
    CHECK(own.sender.name == "tester");
    CHECK(own.receiver.slot == 2);
    CHECK(own.index == 0);

    const ap::ItemTransfer& fromAlice = h.items[1];
    CHECK(fromAlice.direction == ap::TransferDirection::Received);
    CHECK(fromAlice.itemName == "Key");        // named in our game (the receiver's)
    CHECK(fromAlice.locationName == "Cave");   // named in Alice's game (the sender's)
    CHECK(fromAlice.sender.slot == 1);
    CHECK(fromAlice.sender.name == "Alice");
    CHECK(fromAlice.sender.game == "Other");
    CHECK(fromAlice.receiver.name == "tester");
    CHECK(fromAlice.flags == 1);
    CHECK(fromAlice.index == 1);

    CHECK(h.session->snapshot().receivedItems.size() == 2);
    CHECK(h.session->transfers(ap::TransferDirection::Own).size() == 1);
    CHECK(h.session->transfers(ap::TransferDirection::Received).size() == 1);
}

TEST_CASE("a replayed item list is not delivered twice", "[archipelago][ap][session]") {
    Harness h;
    h.handshakeWithPackages();
    h.transport->receive(kReceivedFirst);
    h.transport->receive(kReceivedFirst); // the reply to Sync repeats the list
    CHECK(h.items.size() == 2);

    h.transport->receive(
        R"([{"cmd":"ReceivedItems","index":2,"items":[{"item":1010,"location":101,"player":1,"flags":0}]}])");
    REQUIRE(h.items.size() == 3);
    CHECK(h.notifies.back()); // a live item
    CHECK(h.items.back().index == 2);
}

TEST_CASE("a gap in the item list asks the server to sync again", "[archipelago][ap][session]") {
    Harness h;
    h.handshakeWithPackages();
    h.transport->receive(kReceivedFirst);
    h.transport->receive(
        R"([{"cmd":"ReceivedItems","index":9,"items":[{"item":1010,"location":101,"player":1,"flags":0}]}])");
    CHECK(h.items.size() == 2);
    CHECK(h.transport->lastSentJson()["cmd"] == "Sync");
}

TEST_CASE("after a reconnect the item list is delivered again", "[archipelago][ap][session]") {
    Harness h;
    h.handshakeWithPackages();
    h.transport->receive(kReceivedFirst);
    h.transport->drop();
    h.transport->openSocket();
    h.transport->receive(roomInfoPacket(kChecksums));
    h.transport->receive(connectedPacket());
    h.transport->receive(kReceivedFirst);
    CHECK(h.items.size() == 4);
}

TEST_CASE("an unknown sender slot or item id leaves names empty", "[archipelago][ap][session]") {
    Harness h;
    h.handshakeWithPackages();
    h.transport->receive(
        R"([{"cmd":"ReceivedItems","index":0,"items":[{"item":9999,"location":55,"player":9,"flags":0}]}])");
    REQUIRE(h.items.size() == 1);
    CHECK(h.items[0].sender.slot == 9);
    CHECK(h.items[0].sender.name.empty());
    CHECK(h.items[0].itemName.empty());
    CHECK(h.items[0].locationName.empty());
    CHECK(h.items[0].itemId == 9999);
    CHECK(h.items[0].direction == ap::TransferDirection::Received);
}

TEST_CASE("an item we send to another player is recorded with both ends",
          "[archipelago][ap][session]") {
    Harness h;
    h.handshakeWithPackages();
    h.transport->receive(
        R"([{"cmd":"PrintJSON","type":"ItemSend","data":[],"receiving":1,)"
        R"("item":{"item":5000,"location":101,"player":2,"flags":1}}])");

    const auto sent = h.session->transfers(ap::TransferDirection::Sent);
    REQUIRE(sent.size() == 1);
    CHECK(sent[0].itemName == "Sword");        // named in the receiver's game
    CHECK(sent[0].locationName == "Chest 2");  // named in the sender's (our) game
    CHECK(sent[0].sender.slot == 2);
    CHECK(sent[0].sender.name == "tester");
    CHECK(sent[0].receiver.slot == 1);
    CHECK(sent[0].receiver.name == "Alice");
    CHECK(sent[0].receiver.game == "Other");
    CHECK(sent[0].flags == 1);
    CHECK(h.items.empty()); // not an item for us
}

TEST_CASE("item announcements that are not ours to record are ignored",
          "[archipelago][ap][session]") {
    Harness h;
    h.handshakeWithPackages();
    // Alice finds an item for us: it arrives through ReceivedItems, so the print is skipped.
    h.transport->receive(
        R"([{"cmd":"PrintJSON","type":"ItemSend","data":[],"receiving":2,)"
        R"("item":{"item":1008,"location":7000,"player":1,"flags":0}}])");
    // Alice finds an item for herself.
    h.transport->receive(
        R"([{"cmd":"PrintJSON","type":"ItemSend","data":[],"receiving":1,)"
        R"("item":{"item":5000,"location":7000,"player":1,"flags":0}}])");
    // Chat is not an item announcement.
    h.transport->receive(R"([{"cmd":"PrintJSON","type":"Chat","data":[],"message":"hi","slot":1}])");
    CHECK(h.session->transfers().empty());
}

TEST_CASE("scouted locations name the receiving player and the owner", "[archipelago][ap][session]") {
    Harness h;
    h.handshakeWithPackages();
    h.transport->receive(
        R"([{"cmd":"LocationInfo","locations":[)"
        R"({"item":5000,"location":100,"player":1,"flags":2},)"
        R"({"item":1010,"location":101,"player":2,"flags":0}]}])");

    REQUIRE(h.scouts.size() == 2);
    CHECK(h.scouts[0].itemName == "Sword");
    CHECK(h.scouts[0].locationName == "Chest 1");
    CHECK(h.scouts[0].receiver.name == "Alice");
    CHECK(h.scouts[0].owner.slot == 2);
    CHECK(h.scouts[0].flags == 2);
    CHECK(h.scouts[1].itemName == "Apple");
    CHECK(h.scouts[1].receiver.slot == 2);
    CHECK(h.session->snapshot().scouted.size() == 2);
    CHECK(h.session->transfers().empty()); // a scout is not a transfer
}

TEST_CASE("RoomUpdate reports newly checked locations and alias changes",
          "[archipelago][ap][session]") {
    Harness h;
    h.handshakeWithPackages();
    h.events.clear();
    h.transport->receive(
        R"([{"cmd":"RoomUpdate","checked_locations":[102,103],)"
        R"("players":[{"team":0,"slot":1,"alias":"Al","name":"Alice"}]}])");
    CHECK(h.events == std::vector<std::string>{"checked:102", "checked:103"});
    const ap::SessionSnapshot data = h.session->snapshot();
    CHECK(data.checkedLocations.contains(102));
    CHECK(data.checkedLocations.contains(103));
    CHECK(data.players.at(1).alias == "Al");
    CHECK(data.players.at(1).name == "Alice");
}

TEST_CASE("malformed packets are skipped and the session keeps working",
          "[archipelago][ap][session]") {
    Harness h;
    h.handshakeWithPackages();
    h.transport->receive("this is not json");
    h.transport->receive(R"({"cmd":"Connected"})");        // not an array
    h.transport->receive(R"([{"cmd":5}])");                 // wrong type
    h.transport->receive(R"([{"cmd":"ReceivedItems"}])");   // missing fields
    h.transport->receive(R"([{"cmd":"SomethingNew"}])");    // unknown command
    h.transport->receive(R"([42])");                        // not an object
    CHECK(h.session->status() == ap::ConnectionStatus::Authenticated);
    CHECK(h.items.empty());

    h.transport->receive(kReceivedFirst);
    CHECK(h.items.size() == 2);
}
```

- [x] **Step 2: Run to verify they fail**

Run: `cmake --build build/windows-ninja-debug --target tests` then `build\windows-ninja-debug\bin\tests.exe "[session]"`
Expected: the new item, scout, RoomUpdate and sent tests FAIL (the handlers are still empty stubs); the malformed-packet test may already pass up to its last check.

- [x] **Step 3: Implement the handlers**

In `src/engine/archipelago/ApSession.cpp`:

1. Add this declaration to `struct Session::Impl` (after `finishHandshake();`):

```cpp
    ItemTransfer makeTransfer(const SessionSnapshot& snapshot, int64_t itemId, int64_t locationId,
                              int senderSlot, int receiverSlot, int flags) const;
```

2. Replace the four stub definitions (`// Filled in by the next task.` through `onPrintJson`) with:

```cpp
ItemTransfer Session::Impl::makeTransfer(const SessionSnapshot& snapshot, int64_t itemId,
                                         int64_t locationId, int senderSlot, int receiverSlot,
                                         int flags) const {
    ItemTransfer transfer;
    transfer.itemId = itemId;
    transfer.locationId = locationId;
    transfer.flags = flags;
    transfer.sender = playerIn(snapshot, senderSlot);
    transfer.receiver = playerIn(snapshot, receiverSlot);
    // An item belongs to the receiver's game; a location belongs to the sender's game.
    transfer.itemName = dataPackage.itemName(transfer.receiver.game, itemId);
    transfer.locationName = dataPackage.locationName(transfer.sender.game, locationId);
    if (senderSlot != snapshot.slot) {
        transfer.direction = TransferDirection::Received;
    } else {
        transfer.direction =
            receiverSlot == snapshot.slot ? TransferDirection::Own : TransferDirection::Sent;
    }
    return transfer;
}

void Session::Impl::onReceivedItems(const json& packet) {
    const int index = packet.at("index").get<int>();
    const json& items = packet.at("items");
    if (index < 0) {
        log("Ignoring ReceivedItems with a negative index");
        return;
    }
    const bool notify = index != 0;

    std::vector<ItemTransfer> delivered;
    bool gap = false;
    data.update([&](SessionSnapshot& s) {
        for (size_t offset = 0; offset < items.size(); ++offset) {
            const size_t position = static_cast<size_t>(index) + offset;
            if (position < s.receivedItems.size()) {
                continue; // already delivered on this connection
            }
            if (position > s.receivedItems.size()) {
                gap = true;
                return;
            }
            const json& item = items[offset];
            ItemTransfer transfer =
                makeTransfer(s, item.at("item").get<int64_t>(), item.at("location").get<int64_t>(),
                             item.at("player").get<int>(), s.slot, item.value("flags", 0));
            transfer.index = static_cast<int>(position);
            s.receivedItems.push_back(transfer);
            s.transfers.push_back(transfer);
            delivered.push_back(std::move(transfer));
        }
    });

    if (gap) {
        log("ReceivedItems skipped ahead of the item list; asking the server to sync");
        send(syncPacket());
    }
    if (callbacks.onItemReceived) {
        for (const ItemTransfer& transfer : delivered) {
            callbacks.onItemReceived(transfer, notify);
        }
    }
}

void Session::Impl::onLocationInfo(const json& packet) {
    std::vector<ScoutedLocation> found;
    data.update([&](SessionSnapshot& s) {
        for (const json& entry : packet.at("locations")) {
            ScoutedLocation location;
            location.locationId = entry.at("location").get<int64_t>();
            location.itemId = entry.at("item").get<int64_t>();
            location.flags = entry.value("flags", 0);
            location.receiver = playerIn(s, entry.at("player").get<int>());
            location.owner = playerIn(s, s.slot);
            location.itemName = dataPackage.itemName(location.receiver.game, location.itemId);
            location.locationName =
                dataPackage.locationName(location.owner.game, location.locationId);
            s.scouted[location.locationId] = location;
            found.push_back(std::move(location));
        }
    });
    if (callbacks.onLocationInfo) {
        callbacks.onLocationInfo(found);
    } else {
        log("Received LocationInfo but no handler registered!");
    }
}

void Session::Impl::onRoomUpdate(const json& packet) {
    const auto checked = packet.value("checked_locations", std::vector<int64_t>{});
    data.update([&](SessionSnapshot& s) {
        s.checkedLocations.insert(checked.begin(), checked.end());
        for (const json& entry : packet.value("players", json::array())) {
            const auto player = s.players.find(entry.value("slot", -1));
            if (player != s.players.end()) {
                player->second.alias = entry.value("alias", player->second.alias);
            }
        }
    });
    if (callbacks.onLocationChecked) {
        for (const int64_t id : checked) {
            callbacks.onLocationChecked(id);
        }
    }
}

void Session::Impl::onPrintJson(const json& packet) {
    const std::string type = packet.value("type", std::string{});
    if (type != "ItemSend" && type != "ItemCheat") {
        return;
    }
    const json& item = packet.at("item");
    const int receiving = packet.at("receiving").get<int>();
    const int sender = item.at("player").get<int>();
    data.update([&](SessionSnapshot& s) {
        // Items for us arrive through ReceivedItems; items between other players are not ours.
        if (receiving == s.slot || sender != s.slot) {
            return;
        }
        s.transfers.push_back(makeTransfer(s, item.at("item").get<int64_t>(),
                                           item.at("location").get<int64_t>(), sender, receiving,
                                           item.value("flags", 0)));
    });
}
```

- [x] **Step 4: Run to verify they pass**

Run: `cmake --build build/windows-ninja-debug --target tests` then `build\windows-ninja-debug\bin\tests.exe "[ap]"`
Expected: `All tests passed` for every `[ap]` test case.

- [x] **Step 5: Commit**

```bash
git add src/engine/archipelago/ApSession.cpp tests/engine/archipelago/ApSessionTests.cpp
git commit -m "feat(archipelago): store items, scouts and sender/receiver records" -m "Plane: GAUNTLETDA-12"
```

---

### Task 9: IXWebSocket transport (FR-009 to FR-012)

**Files:**
- Create: `src/engine/archipelago/ApIxTransport.h`
- Create: `src/engine/archipelago/ApIxTransport.cpp`
- Modify: `src/engine/CMakeLists.txt`

The socket cannot be unit tested without a server, so this task is verified by compiling and by the real-server check in Task 13. The transport holds no logic beyond forwarding IXWebSocket events.

- [x] **Step 1: Write the header**

`src/engine/archipelago/ApIxTransport.h`:

```cpp
#pragma once
#include <memory>

#include "engine/archipelago/ApTransport.h"

namespace gdl::archipelago::ap {

/** A Transport over IXWebSocket: per-message deflate, 45 s ping, automatic reconnect. */
class IxTransport final : public Transport {
public:
    IxTransport();
    ~IxTransport() override;
    IxTransport(const IxTransport&) = delete;
    IxTransport& operator=(const IxTransport&) = delete;

    void setHandlers(Handlers handlers) override;
    void setUrl(const std::string& url) override;
    void start() override;
    void stop() override;
    bool send(const std::string& text) override;
    bool isOpen() const override;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace gdl::archipelago::ap
```

- [x] **Step 2: Write the implementation**

`src/engine/archipelago/ApIxTransport.cpp`:

```cpp
#include "engine/archipelago/ApIxTransport.h"

#include <ixwebsocket/IXNetSystem.h>
#include <ixwebsocket/IXWebSocket.h>
#include <utility>

namespace gdl::archipelago::ap {

namespace {
constexpr int kPingIntervalSeconds = 45;
}

struct IxTransport::Impl {
    ix::WebSocket socket;
    Handlers handlers;
};

IxTransport::IxTransport() : m_impl(std::make_unique<Impl>()) {
    ix::initNetSystem();
    m_impl->socket.enablePerMessageDeflate();
    m_impl->socket.setPingInterval(kPingIntervalSeconds);
}

IxTransport::~IxTransport() {
    m_impl->socket.stop();
    ix::uninitNetSystem();
}

void IxTransport::setHandlers(Handlers handlers) {
    m_impl->handlers = std::move(handlers);
    Impl* const impl = m_impl.get();
    m_impl->socket.setOnMessageCallback([impl](const ix::WebSocketMessagePtr& message) {
        switch (message->type) {
        case ix::WebSocketMessageType::Open:
            if (impl->handlers.onOpen) {
                impl->handlers.onOpen();
            }
            break;
        case ix::WebSocketMessageType::Message:
            if (impl->handlers.onMessage) {
                impl->handlers.onMessage(message->str);
            }
            break;
        case ix::WebSocketMessageType::Close:
        case ix::WebSocketMessageType::Error:
            if (impl->handlers.onClosed) {
                impl->handlers.onClosed();
            }
            break;
        default:
            break; // Ping, Pong, Fragment
        }
    });
}

void IxTransport::setUrl(const std::string& url) {
    m_impl->socket.setUrl(url);
}

void IxTransport::start() {
    m_impl->socket.start();
}

void IxTransport::stop() {
    m_impl->socket.stop();
}

bool IxTransport::send(const std::string& text) {
    return m_impl->socket.send(text).success;
}

bool IxTransport::isOpen() const {
    return m_impl->socket.getReadyState() == ix::ReadyState::Open;
}

} // namespace gdl::archipelago::ap
```

In `src/engine/CMakeLists.txt` add `archipelago/ApIxTransport.h` and `archipelago/ApIxTransport.cpp` to the archipelago group.

- [x] **Step 3: Verify it compiles**

Run: `cmake --build build/windows-ninja-debug --target engine`
Expected: build succeeds. If `ixwebsocket/IXNetSystem.h` is not found, check the include path from the `ixwebsocket::ixwebsocket` target (Task 1, Step 3).

- [x] **Step 4: Commit**

```bash
git add src/engine/archipelago/ApIxTransport.* src/engine/CMakeLists.txt
git commit -m "feat(archipelago): add IXWebSocket transport" -m "Plane: GAUNTLETDA-12"
```

---

### Task 10: Rewire ArchipelagoClient to the library and update the existing tests (FR-001 to FR-004, FR-039, FR-040)

**Files:**
- Modify: `src/engine/archipelago/ArchipelagoClient.h`
- Modify: `src/engine/archipelago/ArchipelagoClient.cpp`
- Modify (authorized): `tests/engine/archipelago/ArchipelagoClientTests.cpp`
- Modify (authorized, comment only): `tests/engine/archipelago/ArchipelagoLocationCheckTests.cpp`

APCpp stays linked until Task 12. After this task nothing in `ArchipelagoClient` calls it.

**Authorization:** the developer replied "I UNDERSTAND � this is a breaking change." for changing the existing tests. Touch only the tests listed in this task, and only the lines listed. The break is that `AP_NetworkItem` (APCpp's type) is replaced by `ap::ScoutedLocation` in the client's location-info test hooks. Flag it in the PR description.

- [x] **Step 1: Edit the client header**

In `src/engine/archipelago/ArchipelagoClient.h`:

1. Add `#include <filesystem>` after `#include <cstdint>` and `#include <memory>` after `#include <map>` (keep the includes alphabetical), and after the existing `#include "engine/archipelago/CheckedLocations.h"` line add:

```cpp
#include "engine/archipelago/ApSession.h"
```

2. Delete the forward declaration `struct AP_NetworkItem;` (line 22).

3. Change the three signatures that took `std::vector<AP_NetworkItem>` to take `std::vector<ap::ScoutedLocation>`:

```cpp
    static void ingestLocationInfoForTest(const std::vector<ap::ScoutedLocation>& items);
```
```cpp
    void storeAssignments(const std::vector<ap::ScoutedLocation>& items);
```
```cpp
    static void onLocationInfo(const std::vector<ap::ScoutedLocation>& items);
```

4. Replace the class comment `Wrapper for the APCpp Archipelago client library.` with `Game-side Archipelago client: owns the game logic and drives an ap::Session.`.

5. Replace, in the doc comment for `shutdown()`, the phrase `APCpp is only touched when initialized` with `the library is only touched when initialized`, and in the `connectState()` doc comment replace `(APCpp applies slot data before that)` with `(the library applies slot data before that)`.

6. Add these test hooks after `static void resetSessionForTest();`:

```cpp
    /**
     * TEST ONLY: the transport init() hands to the library. An empty function restores the
     * default (a real WebSocket). Game thread only.
     */
    static void setTransportFactoryForTest(std::function<std::unique_ptr<ap::Transport>()> factory);
    /** TEST ONLY: the folder init() gives the library for its data package cache. An empty path
     * restores the default (`.datapkg-cache` in the working directory). Game thread only. */
    static void setDataPackageDirForTest(std::filesystem::path dir);
```

7. Add this private member next to `bool m_initialized = false;`:

```cpp
    std::unique_ptr<ap::Session> m_session; // set while initialized; game thread only
```

8. Reword every remaining comment that names APCpp or an `AP_*` function: run `git grep -n -E "APCpp|AP_[A-Za-z]+" -- src/engine/archipelago/ArchipelagoClient.h` and change each hit to refer to "the library" (for example `AP_SendLocationScouts with create_as_hint = 0` becomes `a location scout with create_as_hint off`).

- [x] **Step 2: Edit the client implementation**

In `src/engine/archipelago/ArchipelagoClient.cpp`:

1. Replace `#include <Archipelago.h>` with `#include "engine/archipelago/ApIxTransport.h"`. Also add `#include <filesystem>`, `#include <memory>` and `#include <system_error>` to the standard includes at the top.

2. In the anonymous namespace (after `std::atomic<ArchipelagoClient*> g_instance{nullptr};` and its neighbours), add:

```cpp
std::function<std::unique_ptr<ap::Transport>()> g_transportFactory; // TEST ONLY, game thread
std::filesystem::path g_dataPackageDirOverride;                     // TEST ONLY, game thread

std::unique_ptr<ap::Transport> makeTransport() {
    if (g_transportFactory) {
        return g_transportFactory();
    }
    return std::make_unique<ap::IxTransport>();
}

// Where data packages are cached: the same folder APCpp used, so existing files stay valid.
std::filesystem::path dataPackageDir() {
    if (!g_dataPackageDirOverride.empty()) {
        return g_dataPackageDirOverride;
    }
    std::error_code ec;
    return std::filesystem::current_path(ec) / ".datapkg-cache";
}
```

3. In `ArchipelagoClient::init`, replace this block:

```cpp
        // Initialize APCpp with server connection details
        // Parameter order: server URL, game name, player name, password
        AP_Init(serverUrl.c_str(), gameName.c_str(), playerName.c_str(), password.c_str());

        // Note: AP_IsInit() only returns true after AP_Start() is called,
        // so we can't use it to check if AP_Init() succeeded. If we got here
        // without an exception, initialization succeeded.

        // Register required callbacks
        AP_SetItemClearCallback(ArchipelagoClient::onItemClear);
        AP_SetItemRecvCallback(ArchipelagoClient::onItemReceived);
        AP_SetLocationCheckedCallback(ArchipelagoClient::onLocationChecked);
        // The seed's valid locations; APCpp applies slot data before reaching Authenticated.
        // Registered here because AP_Shutdown clears slot data callbacks.
        AP_RegisterSlotDataRawCallback(std::string(kValidLocationsKey),
                                       ArchipelagoClient::onValidLocations);
        for (const std::string_view key :
             {kLevelUnlockItemsKey, kRealmUnlockItemsKey, kShardRandomizationKey,
              kGargoyleKeyRandomizationKey, kLegendRandomizationKey, kBarrelRandomizationKey,
              kChestRandomizationKey}) {
            AP_RegisterSlotDataRawCallback(std::string(key), optionHandler(key));
        }

        // Optional: Set up logging callback to route to engine logging
        AP_SetLoggingCallback([](std::string message) {
            log::trace("Archipelago: {}", message);
        });
```

with:

```cpp
        // Connection details are recorded now; no socket opens until start().
        m_session = std::make_unique<ap::Session>(makeTransport(), dataPackageDir());

        ap::Callbacks callbacks;
        callbacks.onItemsCleared = [] { ArchipelagoClient::onItemClear(); };
        callbacks.onItemReceived = [](const ap::ItemTransfer& transfer, bool notify) {
            ArchipelagoClient::onItemReceived(transfer.itemId, notify);
        };
        callbacks.onLocationChecked = [](int64_t locationId) {
            ArchipelagoClient::onLocationChecked(locationId);
        };
        callbacks.onLocationInfo = [](const std::vector<ap::ScoutedLocation>& locations) {
            ArchipelagoClient::onLocationInfo(locations);
        };
        callbacks.onLog = [](const std::string& message) {
            log::trace("Archipelago: {}", message);
        };
        m_session->configure({serverUrl, gameName, playerName, password}, std::move(callbacks));

        // The seed's valid locations; the library applies slot data before reaching
        // Authenticated. Handlers are registered here because shutdown() clears them.
        m_session->registerSlotData(std::string(kValidLocationsKey),
                                    ArchipelagoClient::onValidLocations);
        for (const std::string_view key :
             {kLevelUnlockItemsKey, kRealmUnlockItemsKey, kShardRandomizationKey,
              kGargoyleKeyRandomizationKey, kLegendRandomizationKey, kBarrelRandomizationKey,
              kChestRandomizationKey}) {
            m_session->registerSlotData(std::string(key), optionHandler(key));
        }
```

In the `catch` block of `init`, before `clearIfActive(this);` add `m_session.reset();`.

4. In `ArchipelagoClient::start`, replace:

```cpp
        // Register location info callback for debug printing
        AP_SetLocationInfoCallback(ArchipelagoClient::onLocationInfo);

        AP_Start();
```

with `m_session->start();`.

5. In `ArchipelagoClient::shutdown`, replace `AP_Shutdown();` with:

```cpp
            m_session->shutdown(); // joins the network thread: no callback runs after this
            m_session.reset();
```

and change the comment `// After AP_Shutdown() the network thread is stopped,` to `// After the session shut down the network thread is stopped,`, and `(no APCpp calls)` to `(no library calls)`.

6. In `isConnected()` replace the two lines using `AP_ConnectionStatus` with:

```cpp
    const ap::ConnectionStatus status = m_session->status();
    return status == ap::ConnectionStatus::Connected ||
           status == ap::ConnectionStatus::Authenticated;
```

7. In `connectState()` replace the switch with:

```cpp
    switch (m_session->status()) {
    case ap::ConnectionStatus::Authenticated: return ConnectState::Ready;
    case ap::ConnectionStatus::ConnectionRefused: return ConnectState::Refused;
    default: return ConnectState::Connecting;
    }
```

8. In `getPlayerId()` replace `return AP_GetPlayerID();` with `return m_session->slot();`.

9. In `sendLocationCheck` replace `AP_SendItem(locationId);` with `m_session->sendLocationChecks({locationId});`.

10. In `completeStory` replace `AP_StoryComplete();` with `m_session->sendStoryComplete();`.

11. In `ownSlot()` replace the `else if` line and its body with:

```cpp
    } else if (m_initialized && m_session->status() == ap::ConnectionStatus::Authenticated) {
        slot = m_session->slot();
    }
```

12. In `requestChestLocationScouts` replace `AP_SendLocationScouts(locationIds, 0); // 0 = scout only, do not create hints` with `m_session->sendLocationScouts(locationIds, false); // scout only, do not create hints`.

13. In `pollScouts` replace the status check with `if (m_session->status() != ap::ConnectionStatus::Authenticated) {` and replace

```cpp
        AP_RoomInfo info;
        AP_GetRoomInfo(&info); // return ignored: guaranteed authenticated here, so seed_name is set
        bindCheckedSession(info.seed_name, AP_GetPlayerID());
```

with

```cpp
        const std::optional<ap::RoomInfo> room = m_session->roomInfo();
        bindCheckedSession(room ? room->seedName : std::string{}, m_session->slot());
```

14. In `updateDebugInfo` replace `AP_GetConnectionStatus() != AP_ConnectionStatus::Authenticated` with `m_session->status() != ap::ConnectionStatus::Authenticated`.

15. Change the three location-info functions to the library type. Replace `storeAssignments`:

```cpp
void ArchipelagoClient::storeAssignments(const std::vector<ap::ScoutedLocation>& items) {
    const std::lock_guard<std::mutex> lock(m_assignmentsMutex);
    for (const auto& item : items) {
        m_locationAssignments[item.locationId] =
            LocationAssignment{item.itemName, item.receiver.slot};
    }
}
```

Change the signature of `ingestLocationInfoForTest` to `(const std::vector<ap::ScoutedLocation>& items)` and of `onLocationInfo` to `(const std::vector<ap::ScoutedLocation>& items)`. In `onLocationInfo` replace the trace loop with:

```cpp
    for (const auto& item : items) {
        log::trace("Archipelago: Location {} (ID: {}) -> Item {} (ID: {}), Player {} (Slot: {}), "
                   "Flags: {}",
                   item.locationName, item.locationId, item.itemName, item.itemId,
                   item.receiver.alias, item.receiver.slot, item.flags);
    }
```

16. Update the comment in `ArchipelagoClient::session()` (`APCpp worker threads and callbacks may touch the client`) to `the network thread's callbacks may touch the client`, and in the destructor `Stop the APCpp thread first` to `Stop the network thread first`.

17. Add the test hook definitions after `resetSessionForTest()`:

```cpp
void ArchipelagoClient::setTransportFactoryForTest(
    std::function<std::unique_ptr<ap::Transport>()> factory) {
    g_transportFactory = std::move(factory);
}

void ArchipelagoClient::setDataPackageDirForTest(std::filesystem::path dir) {
    g_dataPackageDirOverride = std::move(dir);
}
```

- [x] **Step 3: Update the existing tests (authorized)**

In `tests/engine/archipelago/ArchipelagoClientTests.cpp`:

1. Delete line 3, `#include <Archipelago.h>`, and add after the last `#include` line: `namespace ap = gdl::archipelago::ap;`
2. In `TEST_CASE("location info callback path caches item names by location"...)` replace the construction of `first` and `second` with:

```cpp
    ap::ScoutedLocation first{};
    first.itemId = 1010;
    first.locationId = 3;
    first.itemName = "Apple";
    ap::ScoutedLocation second{};
    second.itemId = 1008;
    second.locationId = 4;
    second.itemName = "Key";
```

3. In `TEST_CASE("location info with no active client is ignored"...)` replace `AP_NetworkItem item{}; item.location = 3;` with `ap::ScoutedLocation item{}; item.locationId = 3;`.
4. In `TEST_CASE("batch ingest stores every item"...)` replace `std::vector<AP_NetworkItem> items;` with `std::vector<ap::ScoutedLocation> items;`, `AP_NetworkItem item{};` with `ap::ScoutedLocation item{};`, and `item.location = i + 1;` with `item.locationId = i + 1;`.
5. In `TEST_CASE("location info caches the owning player"...)` replace `AP_NetworkItem item{};` with `ap::ScoutedLocation item{};`, `item.location = 5;` with `item.locationId = 5;`, and `item.player = kPlayer;` with `item.receiver.slot = kPlayer;`.
6. Comment-only: change `// must not touch APCpp or crash` (line 77) to `// must not touch the library or crash`, and the two `// never initialized: must not call into APCpp` comments (lines 368 and 814) to `// never initialized: must not call into the library`.

In `tests/engine/archipelago/ArchipelagoLocationCheckTests.cpp`, comment only (line 569): change `// AP_Init only records the connection details and registers the callbacks; no socket is` to `// init() only records the connection details and registers the callbacks; no socket is`.

No assertion, test name, or expected value changes. Do not touch any other test.

- [x] **Step 4: Build and confirm no APCpp call remains**

Run: `cmake --build build/windows-ninja-debug --target tests`
Expected: build succeeds.

Run: `git grep -n -E "AP_[A-Za-z]+|APCpp|Archipelago\.h" -- src/engine/archipelago tests/engine/archipelago`
Expected: no output.

- [x] **Step 5: Run every existing Archipelago test**

Run: `build\windows-ninja-debug\bin\tests.exe "[archipelago]"`
Expected: all pass (AC-13). Only the edits listed in Step 3 were made to existing tests.

- [x] **Step 6: Commit**

```bash
git add src/engine/archipelago tests/engine/archipelago
git commit -m "feat(archipelago): drive ArchipelagoClient through the new session" -m "BREAKING CHANGE: ArchipelagoClient's location-info test hooks take ap::ScoutedLocation instead of AP_NetworkItem; existing tests updated with developer approval." -m "Plane: GAUNTLETDA-12"
```

---
### Task 11: Client-level tests with a fake server (AC-5, AC-11, AC-12)

**Files:**
- Create: `tests/engine/archipelago/ArchipelagoClientSessionTests.cpp`
- Modify: `tests/CMakeLists.txt`

- [x] **Step 1: Write the tests**

`tests/engine/archipelago/ArchipelagoClientSessionTests.cpp`:

```cpp
#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <memory>
#include <nlohmann/json.hpp>
#include <system_error>

#include "engine/archipelago/ArchipelagoClient.h"
#include "engine/archipelago/ApTestSupport.h"

using gdl::archipelago::ArchipelagoClient;
using gdl::archipelago::ap::testing::FakeTransport;
using gdl::archipelago::ap::testing::connectedPacket;
using gdl::archipelago::ap::testing::roomInfoPacket;

namespace {

/** Hands the next ArchipelagoClient::init() a fake transport and a private data package folder,
 * and restores the defaults after. */
struct FakeServer {
    FakeTransport* transport = nullptr;
    std::filesystem::path cacheDir = gdl::archipelago::ap::testing::makeTempDir();

    FakeServer() {
        ArchipelagoClient::resetSessionForTest();
        ArchipelagoClient::setDataPackageDirForTest(cacheDir);
        auto fake = std::make_shared<std::unique_ptr<FakeTransport>>(std::make_unique<FakeTransport>());
        transport = fake->get();
        ArchipelagoClient::setTransportFactoryForTest(
            [fake]() -> std::unique_ptr<gdl::archipelago::ap::Transport> {
                return std::move(*fake);
            });
    }
    ~FakeServer() {
        ArchipelagoClient::setTransportFactoryForTest({});
        ArchipelagoClient::setDataPackageDirForTest({});
        std::error_code ec;
        std::filesystem::remove_all(cacheDir, ec);
    }
};

} // namespace

TEST_CASE("the client reaches Ready through the library and reports the slot",
          "[archipelago][ap][client]") {
    FakeServer server;
    ArchipelagoClient client;
    REQUIRE(client.init("Gauntlet", "127.0.0.1:38281", "tester", ""));
    CHECK(client.connectState() == ArchipelagoClient::ConnectState::Connecting);
    CHECK_FALSE(client.isConnected());
    REQUIRE(client.start());

    server.transport->openSocket();
    CHECK(client.isConnected());
    CHECK(client.connectState() == ArchipelagoClient::ConnectState::Connecting);
    server.transport->receive(roomInfoPacket());
    server.transport->receive(connectedPacket());

    CHECK(client.connectState() == ArchipelagoClient::ConnectState::Ready);
    CHECK(client.getPlayerId() == 2);
    CHECK(ArchipelagoClient::current() == &client);
    client.shutdown();
    CHECK(client.connectState() == ArchipelagoClient::ConnectState::Idle);
}

TEST_CASE("a refused connection is reported as Refused", "[archipelago][ap][client]") {
    FakeServer server;
    ArchipelagoClient client;
    REQUIRE(client.init("Gauntlet", "127.0.0.1:38281", "tester", "wrong"));
    REQUIRE(client.start());
    server.transport->openSocket();
    server.transport->receive(roomInfoPacket());
    server.transport->receive(R"([{"cmd":"ConnectionRefused","errors":["InvalidPassword"]}])");
    CHECK(client.connectState() == ArchipelagoClient::ConnectState::Refused);
}

TEST_CASE("sendLocationCheck and the goal reach the server", "[archipelago][ap][client]") {
    FakeServer server;
    ArchipelagoClient client;
    REQUIRE(client.init("Gauntlet", "127.0.0.1:38281", "tester", ""));
    REQUIRE(client.start());
    server.transport->openSocket();
    server.transport->receive(roomInfoPacket());
    server.transport->receive(connectedPacket());

    client.sendLocationCheck(100);
    CHECK(server.transport->lastSentJson()["cmd"] == "LocationChecks");
    CHECK(server.transport->lastSentJson()["locations"] == nlohmann::json::array({100}));

    client.completeStory();
    CHECK(server.transport->lastSentJson()["cmd"] == "StatusUpdate");
    CHECK(server.transport->lastSentJson()["status"] == 30);
}

TEST_CASE("scouting sends the seed's valid chest locations to the server",
          "[archipelago][ap][client]") {
    constexpr int64_t kChestId = 1; // "Town - Fields - Chest 1" in ArchipelagoLocations.inc
    FakeServer server;
    ArchipelagoClient client;
    REQUIRE(client.init("Gauntlet", "127.0.0.1:38281", "tester", ""));
    REQUIRE(client.start());
    server.transport->openSocket();
    server.transport->receive(roomInfoPacket());
    server.transport->receive(
        R"([{"cmd":"Connected","team":0,"slot":2,"players":[{"team":0,"slot":2,"alias":"T","name":"tester"}],)"
        R"("missing_locations":[],"checked_locations":[],)"
        R"("slot_data":{"valid_locations":[1],"chest_randomization":1},)"
        R"("slot_info":{"2":{"name":"tester","game":"Gauntlet","type":1,"group_members":[]}}}])");

    client.updateDebugInfo(); // Authenticated: scouts once
    const nlohmann::json command = server.transport->lastSentJson();
    REQUIRE(command["cmd"] == "LocationScouts");
    CHECK(command["locations"] == nlohmann::json::array({kChestId}));
    CHECK(command["create_as_hint"] == 0);
}
TEST_CASE("a scout answer is stored as the item assigned to the location",
          "[archipelago][ap][client]") {
    FakeServer server;
    ArchipelagoClient client;
    REQUIRE(client.init("Gauntlet", "127.0.0.1:38281", "tester", ""));
    REQUIRE(client.start());
    server.transport->openSocket();
    server.transport->receive(roomInfoPacket(R"({"Gauntlet":"g1","Other":"o1"})"));
    server.transport->receive(connectedPacket());
    server.transport->receive(gdl::archipelago::ap::testing::dataPackagePacket());
    server.transport->receive(
        R"([{"cmd":"LocationInfo","locations":[{"item":5000,"location":100,"player":1,"flags":2}]}])");

    CHECK(client.assignedItemName(100) == "Sword");
    const auto assignment = client.assignment(100);
    REQUIRE(assignment.has_value());
    CHECK(assignment->player == 1);
}

TEST_CASE("shutdown is safe before init and when repeated", "[archipelago][ap][client]") {
    ArchipelagoClient client;
    client.shutdown();
    client.shutdown();
    CHECK(client.connectState() == ArchipelagoClient::ConnectState::Idle);
    CHECK_FALSE(client.isConnected());
    CHECK(client.getPlayerId() == -1);
}
```

Add `engine/archipelago/ArchipelagoClientSessionTests.cpp` to `tests/CMakeLists.txt` after `ApSessionTests.cpp`.

- [x] **Step 2: Run to verify they pass**

Run: `cmake --build build/windows-ninja-debug --target tests` then `build\windows-ninja-debug\bin\tests.exe "[client]"`
Expected: `All tests passed`.

- [x] **Step 3: Run the whole Archipelago set once more**

Run: `build\windows-ninja-debug\bin\tests.exe "[archipelago]"`
Expected: `All tests passed`.

- [x] **Step 4: Commit**

```bash
git add tests/engine/archipelago/ArchipelagoClientSessionTests.cpp tests/CMakeLists.txt
git commit -m "test(archipelago): drive ArchipelagoClient against a fake server" -m "Plane: GAUNTLETDA-12"
```

---

### Task 12: Remove APCpp (FR-039, AC-1)

**Files:**
- Modify: `CMakeLists.txt`, `src/engine/CMakeLists.txt`, `src/game/CMakeLists.txt`
- Delete: `external/APCpp` (submodule), `.gitmodules` entry

- [x] **Step 1: Remove the build references**

In `CMakeLists.txt` delete these lines:

```cmake
# Archipelago client library (Git submodule).
# Must be added before src/game so TitleScene can find Archipelago.h
add_subdirectory(external/APCpp)
```

and

```cmake
# Link the Archipelago client into the game executable.
target_link_libraries(gauntlet PRIVATE APCpp)
```

In `src/engine/CMakeLists.txt` delete the `APCpp` line from the `target_link_libraries(engine ...)` block.

In `src/game/CMakeLists.txt` change line 493 from
`target_link_libraries(game PUBLIC gdl::engine APCpp PRIVATE gdl::formats nlohmann_json::nlohmann_json ${CMAKE_DL_LIBS})`
to
`target_link_libraries(game PUBLIC gdl::engine PRIVATE gdl::formats nlohmann_json::nlohmann_json ${CMAKE_DL_LIBS})`.

- [x] **Step 2: Remove the submodule**

```bash
git submodule deinit -f external/APCpp
git rm -f external/APCpp
```

`git rm` also removes the `[submodule "external/APCpp"]` section from `.gitmodules` (the file becomes empty). If the file is now empty, remove it: `git rm -f .gitmodules` only if `git ls-files .gitmodules` lists it and its content is empty; otherwise leave it.

The submodule's own git directory remains at `.git/modules/external/APCpp`. Deleting it is destructive and local only. Ask the developer before running `Remove-Item -Recurse -Force .git\modules\external\APCpp`.

- [x] **Step 3: Reconfigure from scratch and build everything**

```bash
cmake --preset windows-ninja-debug
cmake --build build/windows-ninja-debug
```

Expected: configure no longer mentions `external/APCpp`; the full build (game, tools, tests) succeeds and `build/windows-ninja-debug/bin/APCpp.dll` is no longer produced on a clean build.

- [x] **Step 4: Prove nothing references APCpp**

Run: `git grep -n -i "apcpp" -- . ":!Doc"`
Expected: no output.

Run: `git grep -n -F "Archipelago.h" -- src tests`
Expected: no output.

Run: `Test-Path external/APCpp`
Expected: `False`.

- [x] **Step 5: Run the full test suite**

Run: `ctest --test-dir build/windows-ninja-debug --output-on-failure`
Expected: all pass. A failure unrelated to Archipelago: compare with `git stash`-free baseline by running the same test on the base branch before concluding it is yours.

- [x] **Step 6: Commit**

```bash
git add CMakeLists.txt src/engine/CMakeLists.txt src/game/CMakeLists.txt
git status --short   # expect: D external/APCpp, a .gitmodules change or deletion, and the three CMake files
git commit -m "chore(archipelago): remove the APCpp submodule" -m "Plane: GAUNTLETDA-12"
```

---

### Task 13: Documentation, quality gates, manual check, ticket

**Files:**
- Modify: docs and comments that describe APCpp behavior (see Step 1)

- [ ] **Step 1: Update documentation that names APCpp**

Run: `git grep -n -i "apcpp" -- "*.md" ":!Doc/10-*" ":!Doc/11-*" ":!Doc/12-11-*"`
Expected: no hits outside historical dated plan folders. Leave dated historical plans untouched (they describe the past). If `README.md`, `docs/`, or `AGENTS`-style guides mention APCpp, change them to describe the in-house library and `src/engine/archipelago/Ap*.h`.

- [ ] **Step 2: Format and static checks**

```bash
clang-format -i src/engine/archipelago/Ap*.h src/engine/archipelago/Ap*.cpp src/engine/archipelago/ArchipelagoClient.h src/engine/archipelago/ArchipelagoClient.cpp tests/engine/archipelago/Ap*.cpp tests/engine/archipelago/Ap*.h tests/engine/archipelago/ArchipelagoClientSessionTests.cpp
git diff --stat
```

Expected: only formatting changes in files this branch touched. Run the repo's lint/clang-tidy command if one exists (`Get-Content CMakePresets.json | Select-String tidy`), and fix findings in new code.

Rebuild and rerun: `cmake --build build/windows-ninja-debug` then `ctest --test-dir build/windows-ninja-debug --output-on-failure`. Expected: all pass.

- [ ] **Step 3: Manual check against a real server (AC-14)**

1. Start a local Archipelago multiworld server on `localhost:38281` that includes the Gauntlet world, or use a hosted room.
2. Launch the game, choose Archipelago mode, and connect once with `localhost:38281` (no scheme: expect a `wss` failure log, then `ws` fallback after three attempts) and once with an explicit `ws://localhost:38281`.
3. Connect to a hosted room on `archipelago.gg` to exercise `wss://` (no scheme: wss first).
4. For each: confirm the log shows `Authenticated`, the title screen releases, chests show swapped items (scouts answered), a received item shows in the item receipt log, and a location check reaches the server console. Finish with a goal to confirm the story-complete status.
5. Enter a wrong password once: confirm the connection screen shows the refusal.
6. Kill the server and restart it: confirm the game reconnects and items are not duplicated.

Record the result of each check in the PR description.

- [ ] **Step 4: QA review**

Invoke the `qa-review` skill with: the acceptance criteria in `Spec.md` section 18, `git diff origin/HEAD...HEAD`, and the new test files. Resolve every critical and high finding (or accept it in writing) before the PR.

- [ ] **Step 5: Squash and open the PR**

```bash
git fetch origin
git rebase origin/HEAD
git reset --soft origin/HEAD
git commit -m "feat(archipelago): replace APCpp with an in-house Archipelago library" -m "Plane: GAUNTLETDA-12"
gh pr create --fill
```

Fill the PR template's QA Review section with the findings count, resolved count, and any accepted risks. State in the description that existing tests were changed with the developer's explicit approval ("I UNDERSTAND � this is a breaking change."): `ArchipelagoClientTests.cpp` swaps `AP_NetworkItem` for `ap::ScoutedLocation` in five places plus comments, and `ArchipelagoLocationCheckTests.cpp` has one comment edit. No assertion or expected value changed.

- [ ] **Step 6: Update Plane ticket GAUNTLETDA-12 (AC-16)**

Use the Plane MCP `workitem` tool: retrieve the work item for project identifier `GAUNTLETDA`, sequence `12`, then update its description with the text below (adjust to what actually shipped):

> APCpp is replaced by an in-house Archipelago library in `src/engine/archipelago`. The library implements the protocol the game uses and keeps everything the server sends, including room info, players, slot data, location lists, data package names and the sender and receiver of every item, readable by `ArchipelagoClient`. `ArchipelagoClient` keeps the game logic and talks to the library through a session object. The `external/APCpp` submodule and every build reference to it are gone.
>
> - New `ap::Session` handles the handshake, packets, reconnects and stored server data.
> - Item transfer records identify who sent and who received each item (Received, Sent, Own).
> - IXWebSocket (vcpkg) is the transport; JSON uses the existing `nlohmann_json`.
> - `ArchipelagoClient` and its existing tests are unchanged in behavior.
> - APCpp submodule, `.gitmodules` entry and link references removed.

---

## Self-review against the spec

| Spec item | Where covered |
|-|-|
| FR-001 to FR-004 (boundary, interface, moved logic) | Tasks 5, 6, 10 (`Session` has no game types; client calls it through `m_session`) |
| FR-005 address and fallback | Task 2 (parsing), Task 6 (fallback tests) |
| FR-006 handshake | Task 3 (Connect packet), Task 6 |
| FR-007 status | Task 6 (`SessionSnapshot::status`, handshake tests) |
| FR-008 refusal reasons | Task 6 |
| FR-009 off-thread I/O, safe reads | Tasks 5, 6, 9 (`SessionData` mutex, IX thread) |
| FR-010 start/shutdown safety | Task 6 (shutdown tests), Task 11 |
| FR-011, FR-012 reconnect and ping | Task 9 (IXWebSocket auto-reconnect, 45 s ping); verified manually in Task 13 |
| FR-013 to FR-015 sends | Tasks 3, 7 |
| FR-016, FR-018, FR-019 callback order | Task 6 (order test), Task 8 (RoomUpdate) |
| FR-017 item delivery, idempotence, gap | Task 8 |
| FR-020 to FR-024, FR-027, FR-028 stored data | Task 6 (room, players, lists, slot data, status, slot) and Task 8 |
| FR-025, FR-026 names and cache | Tasks 4, 6 |
| FR-029 reset between connections | Task 6 (reconnect test) |
| FR-030 to FR-036 transfer records | Task 8 |
| FR-037, FR-038 logging, malformed packets | Tasks 6, 8 |
| FR-039 APCpp removal | Task 12 |
| FR-040 compatibility | Task 10 (behavior unchanged; only the `AP_NetworkItem` test hooks changed, with approval), Task 12 Step 5 |
| AC-1 to AC-16 | Test case derivation table at the top |

Type and name consistency checked: `ap::Session`, `ap::Callbacks`, `ap::ConnectionInfo`, `ap::Transport::Handlers`, `ap::ItemTransfer`, `ap::ScoutedLocation`, `ap::SessionSnapshot`, `ap::DataPackage`, `ap::Endpoint`, `parseEndpoint`, `endpointUrl`, and the packet builders keep one spelling across tasks. `Session::transfers()` has a no-argument and a direction overload. The client test hook is `setTransportFactoryForTest`.
