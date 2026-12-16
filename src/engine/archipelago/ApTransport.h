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
