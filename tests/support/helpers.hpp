#pragma once

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <format>

#define MR_TEST_GENERATE(x, ...)                                                                                       \
    do {                                                                                                               \
        x = GENERATE(__VA_ARGS__);                                                                                     \
        DYNAMIC_SECTION(std::format("Generated section [{}]", x)){};                                                   \
    } while (0)
