#pragma once
#include <atomic>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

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
