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
    if (!endpoint.hostPort.contains(':')) {
        endpoint.hostPort += std::format(":{}", kDefaultPort);
    }
    return endpoint;
}

std::string endpointUrl(const Endpoint& endpoint, bool secure) {
    return (secure ? "wss://" : "ws://") + endpoint.hostPort;
}

} // namespace gdl::archipelago::ap
