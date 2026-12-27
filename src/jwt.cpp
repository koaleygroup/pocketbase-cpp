#include <pocketbase/jwt.hpp>

#include <chrono>
#include <cstdint>
#include <string>
#include <vector>

namespace pocketbase {
namespace {

std::string base64_url_decode(std::string_view input) {
    std::string b64(input);
    for (char& c : b64) {
        if (c == '-') {
            c = '+';
        } else if (c == '_') {
            c = '/';
        }
    }
    while (b64.size() % 4 != 0) {
        b64.push_back('=');
    }

    static constexpr int8_t table[256] = {
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,62,-1,-1,-1,63,
        52,53,54,55,56,57,58,59,60,61,-1,-1,-1,-1,-1,-1,
        -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9,10,11,12,13,14,
        15,16,17,18,19,20,21,22,23,24,25,-1,-1,-1,-1,-1,
        -1,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40,
        41,42,43,44,45,46,47,48,49,50,51,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1
    };

    std::string out;
    out.reserve(b64.size() * 3 / 4);
    int val = 0;
    int valb = -8;
    for (unsigned char c : b64) {
        if (c == '=') {
            break;
        }
        const int8_t decoded = table[c];
        if (decoded < 0) {
            continue;
        }
        val = (val << 6) + decoded;
        valb += 6;
        if (valb >= 0) {
            out.push_back(static_cast<char>((val >> valb) & 0xFF));
            valb -= 8;
        }
    }
    return out;
}

std::vector<std::string_view> split_token(std::string_view token) {
    std::vector<std::string_view> parts;
    std::size_t start = 0;
    while (start <= token.size()) {
        const auto pos = token.find('.', start);
        if (pos == std::string_view::npos) {
            parts.push_back(token.substr(start));
            break;
        }
        parts.push_back(token.substr(start, pos - start));
        start = pos + 1;
    }
    return parts;
}

}  // namespace

json get_token_payload(std::string_view token) {
    const auto parts = split_token(token);
    if (parts.size() != 3 || parts[1].empty()) {
        return json::object();
    }
    try {
        const auto decoded = base64_url_decode(parts[1]);
        auto payload = json::parse(decoded);
        return payload.is_object() ? payload : json::object();
    } catch (...) {
        return json::object();
    }
}

bool is_token_expired(std::string_view token, int threshold_seconds) {
    const auto payload = get_token_payload(token);
    if (payload.is_object() && !payload.empty()) {
        if (!payload.contains("exp") || !payload["exp"].is_number()) {
            return false;
        }
        const auto exp = payload["exp"].get<std::int64_t>();
        const auto now = std::chrono::duration_cast<std::chrono::seconds>(
                             std::chrono::system_clock::now().time_since_epoch())
                             .count();
        return (exp - threshold_seconds) <= now;
    }
    return true;
}

bool is_token_valid(std::string_view token, int threshold_seconds) {
    if (token.empty()) {
        return false;
    }
    const auto parts = split_token(token);
    if (parts.size() != 3) {
        return false;
    }
    return !is_token_expired(token, threshold_seconds);
}

}  // namespace pocketbase
