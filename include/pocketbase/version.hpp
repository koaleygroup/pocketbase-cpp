#pragma once

#define POCKETBASE_VERSION_MAJOR 0
#define POCKETBASE_VERSION_MINOR 2
#define POCKETBASE_VERSION_PATCH 0
#define POCKETBASE_VERSION "0.2.0"

namespace pocketbase {

inline constexpr int version_major = POCKETBASE_VERSION_MAJOR;
inline constexpr int version_minor = POCKETBASE_VERSION_MINOR;
inline constexpr int version_patch = POCKETBASE_VERSION_PATCH;
inline constexpr const char* version = POCKETBASE_VERSION;

}  // namespace pocketbase
