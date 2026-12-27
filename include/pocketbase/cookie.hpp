#pragma once

#include <map>
#include <optional>
#include <string>

namespace pb {

struct CookieSerializeOptions {
    std::optional<int> max_age;
    std::string domain;
    std::string path = "/";
    std::optional<std::string> expires;
    bool http_only = true;
    bool secure = true;
    std::string same_site = "Strict";
};

std::map<std::string, std::string> cookieParse(const std::string& header);
std::string cookieSerialize(const std::string& name,
                            const std::string& value,
                            const CookieSerializeOptions& options = {});

}  // namespace pb
