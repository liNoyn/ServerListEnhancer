#pragma once
#include "common/Endpoint.h"
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace sle::client {
// Before joining, Bedrock probes every candidate URL to pick the transport:
// all https:// candidates first, http:// only once every https:// one failed,
// with a hard six second budget for the lot. Port 19132 also adds the bare host
// (443/80). A firewall that silently drops 443 burns that budget, the game then
// falls back to RakNet and a NetherNet server is reported as unreachable.
//
// `scheme` is what our own /v1/join query reached this exact endpoint with. Keep
// only that candidate, and only if the game itself proposed it; otherwise leave
// the list untouched so an unknown endpoint behaves exactly like vanilla.
inline bool keepVerifiedProbeUrl(
    std::vector<std::string>& urls, std::string_view host, int port, std::string_view scheme
) {
    if (scheme.empty() || urls.size() < 2) return false;
    std::string const prefix = std::string(scheme) + "://";
    auto const        wanted = endpointKey(host, port);
    auto const        suffix = ":" + std::to_string(port);
    for (auto& url : urls) {
        if (!url.starts_with(prefix) || !url.ends_with(suffix)) continue;
        auto const authority = std::string_view(url).substr(prefix.size(), url.size() - prefix.size() - suffix.size());
        if (endpointKey(authority, port) != wanted) continue;
        if (&url != &urls.front()) std::swap(url, urls.front());
        urls.erase(urls.begin() + 1, urls.end());
        return true;
    }
    return false;
}
} // namespace sle::client
