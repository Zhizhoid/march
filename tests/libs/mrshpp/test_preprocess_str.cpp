#include <catch2/catch_test_macros.hpp>

#include <mrcommon.hpp>
#include <mrshpp.hpp>
#include <string>

using namespace mr;

TEST_CASE("shpp::preprocess_str") {
#define ADD_SV(key, val) REQUIRE(im.add_sv(key, val) == Status::OK)

    shpp::IncludeMap im;
    std::string initial_code;

    Status expected_ret = Status::OK;
    std::string expected_result = "";

    SECTION("empty source code, empty im") {
        initial_code = "";

        expected_result = "";
    }
    SECTION("empty source code, non-empty im") {
        ADD_SV("a", "b");
        ADD_SV("c", "d");
        initial_code = "";

        expected_result = "";
    }
    SECTION("simple #1") {
        ADD_SV("header.h.glsl", "const float X = 2.0;\n");
        initial_code = "#include \"header.h.glsl\"";

        expected_result = "#line 1\n"
                          "const float X = 2.0;\n"
                          "#line 2\n";
    }
    SECTION("simple #2") {
        ADD_SV("header.h.glsl", "const float X = 2.0;\n");
        initial_code = "#version 430 core\n"
                       "#include \"header.h.glsl\"";

        expected_result = "#version 430 core\n"
                          "#line 1\n"
                          "const float X = 2.0;\n"
                          "#line 3\n";
    }
    SECTION("no trailing new line #0 (control)") {
        ADD_SV("h", "foo\n");
        initial_code = "#include \"h\"\n";

        expected_result = "#line 1\n"
                          "foo\n"
                          "#line 2\n";
    }
    SECTION("no trailing new line #1") {
        ADD_SV("h", "foo\n");
        initial_code = "#include \"h\"";

        expected_result = "#line 1\n"
                          "foo\n"
                          "#line 2\n";
    }
    SECTION("no trailing new line #2") {
        ADD_SV("h", "foo");
        initial_code = "#include \"h\"";

        expected_result = "#line 1\n"
                          "foo\n"
                          "#line 2\n";
    }
    SECTION("no trailing new line #2") {
        ADD_SV("h", "foo");
        initial_code = "#include \"h\"\n";

        expected_result = "#line 1\n"
                          "foo\n"
                          "#line 2\n";
    }
    SECTION("empty header name") {
        ADD_SV("", "foo");
        initial_code = "#include \"\"";

        expected_ret = Status::ERROR;
    }
    SECTION("nested #1") {
        ADD_SV("a", "#include \"b\"");
        ADD_SV("b", "foo");
        initial_code = "#include \"a\"";

        expected_result = "#line 1\n"
                          "#line 1\n"
                          "foo\n"
                          "#line 2\n"
                          "#line 2\n";
    }
    SECTION("nested #2") {
        ADD_SV("a", "#include \"b\"");
        ADD_SV("b", "#include \"c\"");
        ADD_SV("c", "foo");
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
        ADD_SV("a", "#include \"a\"");
        initial_code = "#include \"a\"";

        expected_ret = Status::ERROR;
    }
    SECTION("infinite recursion #2") {
        ADD_SV("a", "#include \"b\"");
        ADD_SV("b", "#include \"a\"");
        initial_code = "#include \"a\"";

        expected_ret = Status::ERROR;
    }
    SECTION("multiple includes #1") {
        ADD_SV("a", "foo");
        ADD_SV("b", "bar");
        initial_code = "#include \"a\"\n"
                       "#include \"b\"\n";

        expected_result = "#line 1\n"
                          "foo\n"
                          "#line 2\n"
                          "#line 1\n"
                          "bar\n"
                          "#line 3\n";
    }
    SECTION("multiple includes #2") {
        ADD_SV("a", "foo");
        ADD_SV("b", "bar");
        ADD_SV("c", "baz");
        initial_code = "#include \"a\"\n"
                       "\n"
                       "\n"
                       "#include \"b\"\n"
                       "sep\n"
                       "#include \"c\"\n";

        expected_result = "#line 1\n"
                          "foo\n"
                          "#line 2\n"
                          "\n"
                          "\n"
                          "#line 1\n"
                          "bar\n"
                          "#line 5\n"
                          "sep\n"
                          "#line 1\n"
                          "baz\n"
                          "#line 7\n";
    }
    SECTION("#pragma once #0 (control)") {
        ADD_SV("a", "foo");
        ADD_SV("b", "bar");
        initial_code = "#include \"a\"\n"
                       "\n"
                       "\n"
                       "#include \"a\"\n"
                       "sep\n"
                       "#include \"b\"\n";

        expected_result = "#line 1\n"
                          "foo\n"
                          "#line 2\n"
                          "\n"
                          "\n"
                          "#line 1\n"
                          "foo\n"
                          "#line 5\n"
                          "sep\n"
                          "#line 1\n"
                          "bar\n"
                          "#line 7\n";
    }
    SECTION("#pragma once #1") {
        ADD_SV("a", "#pragma once\nfoo");
        ADD_SV("b", "bar");
        initial_code = "#include \"a\"\n"
                       "\n"
                       "\n"
                       "#include \"a\"\n"
                       "sep\n"
                       "#include \"b\"\n";

        expected_result = "#line 1\n"
                          "foo\n"
                          "#line 2\n"
                          "\n"
                          "\n"
                          "sep\n"
                          "#line 1\n"
                          "bar\n"
                          "#line 7\n";
    }
    SECTION("#pragma once_again #1") {
        ADD_SV("a", "#pragma once_again\nfoo");
        ADD_SV("b", "bar");
        initial_code = "#include \"a\"\n"
                       "\n"
                       "\n"
                       "#include \"a\"\n"
                       "sep\n"
                       "#include \"b\"\n";

        expected_result = "#line 1\n"
                          "#pragma once_again\n"
                          "foo\n"
                          "#line 2\n"
                          "\n"
                          "\n"
                          "#line 1\n"
                          "#pragma once_again\n"
                          "foo\n"
                          "#line 5\n"
                          "sep\n"
                          "#line 1\n"
                          "bar\n"
                          "#line 7\n";
    }

    /* TODO: test parsing, e.g. (#  include  "a"), etc. */

    std::string result = "";
    std::string error = "";
    Status ret = shpp::preprocess_str(result, initial_code, im, "shader.glsl", error);

    REQUIRE(expected_ret == ret);
    REQUIRE(expected_result == result);
    if (expected_ret != Status::OK) {
        REQUIRE(!error.empty());
    }

#undef ADD_SV
}
