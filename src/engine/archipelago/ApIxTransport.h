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
