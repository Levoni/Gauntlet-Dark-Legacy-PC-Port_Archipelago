#include "engine/archipelago/ApIxTransport.h"

#include <utility>

#include <ixwebsocket/IXNetSystem.h>
#include <ixwebsocket/IXWebSocket.h>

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
    const Impl* const impl = m_impl.get();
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
        default: break; // Ping, Pong, Fragment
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
