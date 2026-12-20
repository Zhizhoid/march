add_executable(tests
    libs/mrshpp/test_preprocess_str.cpp
)

target_link_libraries(tests PRIVATE
    Catch2::Catch2WithMain
    ${MARCH_LIBS}
)

list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
include(CTest)
include(Catch)
catch_discover_tests(tests)
