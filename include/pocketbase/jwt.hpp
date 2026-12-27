#pragma once

#include <string>
#include <string_view>

#include <pocketbase/json.hpp>

namespace pocketbase {

json get_token_payload(std::string_view token);
bool is_token_expired(std::string_view token, int threshold_seconds = 0);
bool is_token_valid(std::string_view token, int threshold_seconds = 0);

}  // namespace pocketbase
