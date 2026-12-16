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
    std::string address; // as typed; see parseEndpoint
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
