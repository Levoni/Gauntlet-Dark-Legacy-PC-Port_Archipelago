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
