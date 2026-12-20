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

        expected_result = "#line 1\n"
                          "const float X = 2.0;\n"
                          "#line 2\n";
    }
    SECTION("no trailing new line #0 (control)") {
        im.add_sv("h", "foo\n");
        initial_code = "#include \"h\"\n";

        expected_result = "#line 1\n"
                          "foo\n"
                          "#line 2\n";
    }
    SECTION("no trailing new line #1") {
        im.add_sv("h", "foo\n");
        initial_code = "#include \"h\"";

        expected_result = "#line 1\n"
                          "foo\n"
                          "#line 2\n";
    }
    SECTION("no trailing new line #2") {
        im.add_sv("h", "foo");
        initial_code = "#include \"h\"";

        expected_result = "#line 1\n"
                          "foo\n"
                          "#line 2\n";
    }
    SECTION("no trailing new line #2") {
        im.add_sv("h", "foo");
        initial_code = "#include \"h\"\n";

        expected_result = "#line 1\n"
                          "foo\n"
                          "#line 2\n";
    }
    SECTION("empty header name") {
        im.add_sv("", "foo");
        initial_code = "#include \"\"";

        expected_ret = Status::ERROR;
    }
    SECTION("nested #1") {
        im.add_sv("a", "#include \"b\"");
        im.add_sv("b", "foo");
        initial_code = "#include \"a\"";

        expected_result = "#line 1\n"
                          "#line 1\n"
                          "foo\n"
                          "#line 2\n"
                          "#line 2\n";
    }
    SECTION("nested #2") {
        im.add_sv("a", "#include \"b\"");
        im.add_sv("b", "#include \"c\"");
        im.add_sv("c", "foo");
        initial_code = "#include \"a\"";

        expected_result = "#line 1\n"
                          "#line 1\n"
                          "#line 1\n"
                          "foo\n"
                          "#line 2\n"
                          "#line 2\n"
                          "#line 2\n";
    }
    SECTION("infinite recursion #1") {
        im.add_sv("a", "#include \"a\"");
        initial_code = "#include \"a\"";

        expected_ret = Status::ERROR;
    }
    SECTION("infinite recursion #2") {
        im.add_sv("a", "#include \"b\"");
        im.add_sv("b", "#include \"a\"");
        initial_code = "#include \"a\"";

        expected_ret = Status::ERROR;
    }
    SECTION("several includes #1") {
        im.add_sv("a", "foo");
        im.add_sv("b", "bar");
        initial_code = "#include \"a\"\n"
                       "#include \"b\"\n";

        expected_result = "#line 1\n"
                          "foo\n"
                          "#line 2\n"
                          "#line 1\n"
                          "bar\n"
                          "#line 3\n";
    }

    std::string result = "";
    std::string error = "";
    Status ret = shpp::preprocess_str(result, initial_code, im, "shader.glsl", error);

    REQUIRE(expected_ret == ret);
    REQUIRE(expected_result == result);
    if (expected_ret != Status::OK) {
        REQUIRE_FALSE(error.empty());
    }
}
