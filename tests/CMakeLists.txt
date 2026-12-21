add_executable(tests
    support/failed_section_listener.cpp

    libs/mrshpp/test_preprocess_str.cpp
)

target_link_libraries(tests PRIVATE
    Catch2::Catch2WithMain
    ${MARCH_LIBS}
)

target_include_directories(tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
include(CTest)
include(Catch)
catch_discover_tests(tests)
