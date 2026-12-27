cmake_minimum_required(VERSION 3.20)

project(pocketbase-cpp
    VERSION 0.2.0
    DESCRIPTION "Unofficial C++ SDK for PocketBase"
    HOMEPAGE_URL "https://github.com/koaleygroup/pocketbase-cpp"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(POCKETBASE_BUILD_EXAMPLES "Build PocketBase C++ SDK examples" ON)
option(POCKETBASE_BUILD_TESTS "Build PocketBase C++ SDK tests" ON)
option(POCKETBASE_ENABLE_SSL "Enable HTTPS via OpenSSL when available" ON)

list(APPEND CMAKE_MODULE_PATH ${CMAKE_CURRENT_SOURCE_DIR}/cmake)
include(Dependencies)

add_library(pocketbase)
add_library(pocketbase::pocketbase ALIAS pocketbase)

target_compile_features(pocketbase PUBLIC cxx_std_20)

target_include_directories(pocketbase
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
)

target_link_libraries(pocketbase
    PUBLIC
        nlohmann_json::nlohmann_json
        httplib::httplib
)

add_subdirectory(src)

if(POCKETBASE_BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()

if(POCKETBASE_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
