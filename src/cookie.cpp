#include <pocketbase/cookie.hpp>

#include <pocketbase/form.hpp>

#include <algorithm>
#include <cctype>
#include <cstdlib>

namespace pocketbase {
namespace {

std::string trim(std::string value) {
    auto not_space = [](unsigned char c) { return !std::isspace(c); };
    value.erase(value.begin(), std::find_if(value.begin(), value.end(), not_space));
    value.erase(std::find_if(value.rbegin(), value.rend(), not_space).base(), value.end());
    return value;
}

std::string decode_uri_component(const std::string& value) {
    std::string out;
    out.reserve(value.size());
    for (std::size_t i = 0; i < value.size(); ++i) {
        if (value[i] == '%' && i + 2 < value.size()) {
            const auto hex = value.substr(i + 1, 2);
            char* end = nullptr;
            const auto decoded = std::strtol(hex.c_str(), &end, 16);
            if (end == hex.c_str() + 2) {
                out.push_back(static_cast<char>(decoded));
                i += 2;
                continue;
            }
        }
        out.push_back(value[i] == '+' ? ' ' : value[i]);
    }
    return out;
}

}  // namespace

std::map<std::string, std::string> cookie_parse(const std::string& header) {
    std::map<std::string, std::string> result;
    std::size_t index = 0;
    while (index < header.size()) {
        const auto eq = header.find('=', index);
        if (eq == std::string::npos) {
            break;
        }
        auto end = header.find(';', index);
        if (end == std::string::npos) {
            end = header.size();
        } else if (end < eq) {
            index = header.rfind(';', eq) + 1;
            continue;
        }
        const auto key = trim(header.substr(index, eq - index));
        if (!key.empty() && result.find(key) == result.end()) {
            auto val = trim(header.substr(eq + 1, end - eq - 1));
            if (!val.empty() && val.front() == '"' && val.back() == '"') {
                val = val.substr(1, val.size() - 2);
            }
            result[key] = decode_uri_component(val);
        }
        index = end + 1;
    }
    return result;
}

std::string cookie_serialize(const std::string& name,
                             const std::string& value,
                             const CookieSerializeOptions& options) {
    std::string result = name + "=" + encode_uri_component(value);
    if (options.max_age) {
        result += "; Max-Age=" + std::to_string(*options.max_age);
    }
    if (!options.domain.empty()) {
        result += "; Domain=" + options.domain;
    }
    if (!options.path.empty()) {
        result += "; Path=" + options.path;
    }
    if (options.expires) {
        result += "; Expires=" + *options.expires;
    }
    if (options.http_only) {
        result += "; HttpOnly";
    }
    if (options.secure) {
        result += "; Secure";
    }
    if (!options.same_site.empty()) {
        result += "; SameSite=" + options.same_site;
    }
    return result;
}

}  // namespace pocketbase
