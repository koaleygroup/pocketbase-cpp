#include <pocketbase/filter.hpp>

#include <string>
#include <unordered_map>

namespace pocketbase {
namespace {

std::string stringify_filter_value(const json& value) {
    if (value.is_boolean()) {
        return value.get<bool>() ? "true" : "false";
    }
    if (value.is_number()) {
        return value.dump();
    }
    if (value.is_string()) {
        return value.dump();  // JSON-quoted string, same as JSON.stringify
    }
    if (value.is_null()) {
        return "null";
    }

    const auto dumped = value.dump();
    if (!dumped.empty() && (dumped.front() == '[' || dumped.front() == '{')) {
        return json(dumped).dump();  // wrap arrays/objects as a JSON string
    }
    return dumped;
}

}  // namespace

std::string filter(std::string_view expr, const json& params) {
    if (!params.is_object() || params.empty()) {
        return std::string(expr);
    }

    std::unordered_map<std::string, std::string> replacements;
    replacements.reserve(params.size());
    for (auto it = params.begin(); it != params.end(); ++it) {
        replacements.emplace("{:" + it.key() + "}", stringify_filter_value(it.value()));
    }

    std::string out;
    out.reserve(expr.size());
    for (std::size_t i = 0; i < expr.size();) {
        if (expr[i] == '{' && i + 2 < expr.size() && expr[i + 1] == ':') {
            const auto end = expr.find('}', i + 2);
            if (end != std::string_view::npos) {
                const auto key = std::string(expr.substr(i, end - i + 1));
                const auto found = replacements.find(key);
                if (found != replacements.end()) {
                    out += found->second;
                    i = end + 1;
                    continue;
                }
            }
        }
        out.push_back(expr[i]);
        ++i;
    }
    return out;
}

}  // namespace pocketbase
