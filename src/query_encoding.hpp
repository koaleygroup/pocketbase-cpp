#pragma once

#include <cstddef>
#include <string_view>

namespace pb::detail {

// cpp-httplib decode/re-encodes request targets by default. That rewrite turns
// `%3B` into `;`, `%20` into `+`, and several other escapes into raw reserved
// characters. PocketBase/Go then drops a query parameter that contains a raw
// semicolon. Send the original bytes when the SDK already produced a fully
// encoded target.
inline bool isHexDigit(char c) {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

inline bool preserveEncodedQuery(std::string_view target) {
    if (target.empty()) {
        return false;
    }

    constexpr std::string_view safe = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-._~/?&=";
    for (std::size_t i = 0; i < target.size(); ++i) {
        if (safe.find(target[i]) != safe.npos) {
            continue;
        }
        if (target[i] != '%' || i + 2 >= target.size() || !isHexDigit(target[i + 1]) ||
            !isHexDigit(target[i + 2])) {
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
