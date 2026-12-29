add_executable(pocketbase_tests
    test_core.cpp
    test_crud_records.cpp
    test_services.cpp
    test_realtime.cpp
    test_live.cpp
)

target_include_directories(pocketbase_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

target_compile_definitions(pocketbase_tests
    PRIVATE
        TEST_PROJECT_VERSION="${PROJECT_VERSION}"
)

target_link_libraries(pocketbase_tests
    PRIVATE
        pocketbase
        Catch2::Catch2WithMain
)

add_test(NAME pocketbase_tests COMMAND pocketbase_tests)
