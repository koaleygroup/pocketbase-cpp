#pragma once

#include <string>
#include <string_view>

#include <pocketbase/json.hpp>

namespace pb {

json getTokenPayload(std::string_view token);
bool isTokenExpired(std::string_view token, int threshold_seconds = 0);
bool isTokenValid(std::string_view token, int threshold_seconds = 0);

}  // namespace pb
