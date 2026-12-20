#include <catch2/catch_test_macros.hpp>

#include <mrcommon.hpp>
#include <mrshpp.hpp>
#include <string>

using namespace mr;

TEST_CASE("shpp::preprocess_str") {
    shpp::IncludeMap im;
    std::string initial_code;

    Status expected_ret = Status::OK;
    std::string expected_result = "";

    SECTION("empty source code, empty im") {
        initial_code = "";
        expected_result = "";
    }

    SECTION("empty source code, non-empty im") {
        im.add_sv("a", "b");
        im.add_sv("c", "d");
        initial_code = "";
        expected_result = "";
    }

    SECTION("simple") {
        im.add_sv("header.h.glsl", "const float X = 2.0;\n");
        initial_code = "#include \"header.h.glsl\"";
        expected_result = "const float X = 2.0;\n"
                          "#line 1\n";
    }

    SECTION("no trailing new line #0 (control)") {
        im.add_sv("h", "foo\n");
        initial_code = "#include \"h\"\n";
        expected_result = "foo\n"
                          "#line 1\n";
    }

    SECTION("no trailing new line #1") {
        im.add_sv("h", "foo\n");
        initial_code = "#include \"h\"";
        expected_result = "foo\n"
                          "#line 1\n";
    }

    SECTION("no trailing new line #2") {
        im.add_sv("h", "foo");
        initial_code = "#include \"h\"";
        expected_result = "foo\n"
                          "#line 1\n";
    }

    SECTION("no trailing new line #2") {
        im.add_sv("h", "foo");
        initial_code = "#include \"h\"\n";
        expected_result = "foo\n"
                          "#line 1\n";
    }

    SECTION("empty header name") {
        im.add_sv("", "foo");
        initial_code = "#include \"\"";
        expected_ret = Status::ERROR;
        expected_result = "";
    }

    SECTION("nested") {
        im.add_sv("header.h.glsl", "const float X = 2.0;\n");
        initial_code = "#include \"header.h.glsl\"";
        expected_result = "const float X = 2.0;\n"
                          "#line 1\n";
    }

    std::string result = "";
    std::string error = "";
    Status ret = shpp::preprocess_str(result, initial_code, im, "shader.glsl", error);

    REQUIRE(ret == expected_ret);
    REQUIRE(result == expected_result);
    if (expected_ret != Status::OK) {
        REQUIRE_FALSE(error.empty());
    }
}
