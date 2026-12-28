#pragma once

#include <string_view>

namespace pb::detail {

// cpp-httplib normalizes %3B to a literal semicolon. Go then drops the
// parameter, so PocketBase sees an unfiltered request. Only skip that
// second encoding pass for targets that are already fully URL-encoded.
inline bool preserveEncodedQuery(std::string_view target) {
    const auto query = target.find('?');
    if (query == target.npos || target.find("%3B", query) == target.npos) {
        return false;
    }

    constexpr std::string_view safe = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-._~/?&=";
    constexpr std::string_view hex = "0123456789abcdefABCDEF";
    for (std::size_t i = 0; i < target.size(); ++i) {
        if (safe.find(target[i]) != safe.npos) {
            continue;
        }
        if (target[i] != '%' || i + 2 >= target.size() || hex.find(target[i + 1]) == hex.npos ||
            hex.find(target[i + 2]) == hex.npos) {
            return false;
        }
        i += 2;
    }
    return true;
}

inline void configureQueryEncoding(auto& client, std::string_view target) {
    if (!preserveEncodedQuery(target)) {
        return;
    }
    client.set_path_encode(false);
    // Each send owns its client. cpp-httplib 0.72 logs a response before
    // following Location, even when it skips the response handler. Restore
    // the default before it uses the (possibly unencoded) redirect target.
    client.set_logger([&client](const auto&, const auto& response) {
        if (response.status >= 300 && response.status < 400) {
            client.set_path_encode(true);
        }
    });
}

}  // namespace pb::detail
