include(FetchContent)

set(POCKETBASE_HTTPLIB_VERSION "0.72.0" CACHE STRING "cpp-httplib version to fetch")
set(POCKETBASE_JSON_VERSION "3.12.0" CACHE STRING "nlohmann/json version to fetch")
set(POCKETBASE_CATCH2_VERSION "3.16.1" CACHE STRING "Catch2 version to fetch")

find_package(nlohmann_json QUIET)
if(NOT nlohmann_json_FOUND)
    set(JSON_Install ON CACHE BOOL "" FORCE)
    FetchContent_Declare(
        nlohmann_json
        GIT_REPOSITORY https://github.com/nlohmann/json.git
        GIT_TAG v${POCKETBASE_JSON_VERSION}
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(nlohmann_json)
    # Its headers are installed with the SDK, but its own install rules omit the license.
    include(GNUInstallDirs)
    install(FILES ${nlohmann_json_SOURCE_DIR}/LICENSE.MIT
        DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/nlohmann_json
    )
endif()

find_package(httplib QUIET)
if(NOT httplib_FOUND)
    set(HTTPLIB_INSTALL ON CACHE BOOL "" FORCE)
    set(HTTPLIB_TEST OFF CACHE BOOL "" FORCE)
    if(POCKETBASE_ENABLE_SSL)
        find_package(OpenSSL QUIET)
        if(OpenSSL_FOUND)
            set(HTTPLIB_REQUIRE_OPENSSL ON CACHE BOOL "" FORCE)
        endif()
    endif()
    FetchContent_Declare(
        httplib
        GIT_REPOSITORY https://github.com/yhirose/cpp-httplib.git
        GIT_TAG v${POCKETBASE_HTTPLIB_VERSION}
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(httplib)
endif()

if(POCKETBASE_BUILD_TESTS)
    find_package(Catch2 3 QUIET)
    if(NOT Catch2_FOUND)
        FetchContent_Declare(
            Catch2
            GIT_REPOSITORY https://github.com/catchorg/Catch2.git
            GIT_TAG v${POCKETBASE_CATCH2_VERSION}
            GIT_SHALLOW TRUE
        )
        FetchContent_MakeAvailable(Catch2)
        list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
    endif()
endif()
