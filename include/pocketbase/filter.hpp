#pragma once

#include <string>
#include <string_view>

#include <pocketbase/json.hpp>

namespace pocketbase {

// Replaces {:param} placeholders in a PocketBase filter expression.
// String values are JSON-stringified (double quoted and escaped), matching the official SDKs.
std::string filter(std::string_view expr, const json& params = json::object());

}  // namespace pocketbase
