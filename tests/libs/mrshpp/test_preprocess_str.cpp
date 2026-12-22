#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "support/helpers.hpp"

#include <mrcommon.hpp>
#include <mrshpp.hpp>
#include <string>

using namespace mr;
using namespace std::string_literals;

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
    SECTION("non-empty source code, empty im #1") {
        initial_code = "foo\n";

        expected_result = "foo\n";
    }
    SECTION("non-empty source code, empty im #2") {
        initial_code = "foo";

        expected_result = "foo\n";
    }
    SECTION("empty source code, non-empty im") {
        ADD_SV("a", "b");
        ADD_SV("c", "d");
        initial_code = "";

        expected_result = "";
    }
    SECTION("empty header body") {
        ADD_SV("foo", "");
        initial_code = "#include \"foo\"";

        expected_result = "#line 1\n"
                          "#line 2\n";
    }
    SECTION("header body with only a single new line character") {
        ADD_SV("foo", "\n");
        initial_code = "#include \"foo\"";

        expected_result = "#line 1\n"
                          "\n"
                          "#line 2\n";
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
    SECTION("no trailing new line #1 (no new line in source)") {
        ADD_SV("h", "foo\n");
        initial_code = "#include \"h\"";

        expected_result = "#line 1\n"
                          "foo\n"
                          "#line 2\n";
    }
    SECTION("no trailing new line #2 (no new line in source and header)") {
        ADD_SV("h", "foo");
        initial_code = "#include \"h\"";

        expected_result = "#line 1\n"
                          "foo\n"
                          "#line 2\n";
    }
    SECTION("no trailing new line #3 (no new line in header)") {
        ADD_SV("h", "foo");
        initial_code = "#include \"h\"\n";

        expected_result = "#line 1\n"
                          "foo\n"
                          "#line 2\n";
    }
    SECTION("empty key") {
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
    SECTION("infinite recursion #1") {
        initial_code = "#include \"shader.glsl\"";

        expected_ret = Status::ERROR;
    }
    SECTION("infinite recursion #3") {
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
                          "#line 2\n"
                          "foo\n"
                          "#line 2\n"
                          "\n"
                          "\n"
                          "#line 5\n"
                          "sep\n"
                          "#line 1\n"
                          "bar\n"
                          "#line 7\n";
    }
    SECTION("#pragma once #2") {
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
    SECTION("infinite recursion with #pragma once #1") {
        ADD_SV("a", "#pragma once\n"
                    "#include \"a\"");
        initial_code = "#include \"a\"";

        expected_result = "#line 1\n"  // in a
                          "#line 2\n"  // replacing #pragma line
                          "#line 3\n"  // replacing #include line
                          "#line 2\n"; // out of a
    }
    SECTION("infinite recursion with #pragma once #2") {
        initial_code = "#pragma once\n"
                       "#include \"shader.glsl\"";
        ADD_SV("shader.glsl", initial_code);

        expected_result = "#line 2\n"  // replacing #pragma line
                          "#line 3\n"; // replacing #include line
    }
    SECTION("infinite recursion with #pragma once #3") {
        initial_code = "#pragma once\n"
                       "#include \"shader.glsl\"\n"
                       "foo\n";
        ADD_SV("shader.glsl", initial_code);

        expected_result = "#line 2\n" // replacing #pragma line
                          "#line 3\n" // replacing #include line
                          "foo\n";
    }
    SECTION("infinite recursion with #pragma once #4") {
        initial_code = "#pragma once\n"
                       "#include \"shader.glsl\"";

        expected_ret = Status::ERROR; /* "shader.glsl" is not added to im */
    }
    SECTION("infinite recursion with #pragma once #5") {
        ADD_SV("a", "#pragma once\n"
                    "#include \"b\"");
        ADD_SV("b", "#include \"a\"");
        initial_code = "#include \"a\"";

        expected_result = "#line 1\n"  // in a
                          "#line 2\n"  // replacing #pragma line
                          "#line 1\n"  // in b
                          "#line 2\n"  // replacing #include line
                          "#line 3\n"  // out of b
                          "#line 2\n"; // out of a
    }
    SECTION("infinite recursion with #pragma once #6") {
        ADD_SV("a", "#pragma once\n"
                    "#include \"b\"");
        ADD_SV("b", "#pragma once\n"
                    "#include \"a\"");
        initial_code = "#include \"a\"";

        expected_result = "#line 1\n"  // in a
                          "#line 2\n"  // replacing #pragma line
                          "#line 1\n"  // in b
                          "#line 2\n"  // replacing #pragma line
                          "#line 3\n"  // replacing #include line
                          "#line 3\n"  // out of b
                          "#line 2\n"; // out of a
    }
    SECTION("comments are not respected") {
        ADD_SV("foo", "bar");
        initial_code = "/*\n"
                       "#include \"foo\"\n"
                       "*/";

        expected_result = "/*\n"
                          "#line 1\n"
                          "bar\n"
                          "#line 3\n"
                          "*/\n";
    }
    SECTION("unknown key") {
        ADD_SV("Foo", "bar");

        std::string key;
        // clang-format off
        MR_TEST_GENERATE(key,
            "Foo ",
            " Foo",
            "Fooo",
            "Fo",
            "F",
            "FOO",
            "foo",
            "fOO",
            "fOo",
            "foO"
        );
        // clang-format on

        initial_code = "#include \""s + key + "\"";

        expected_ret = Status::ERROR;
    }
    SECTION("parsing #include: valid syntax") {
        ADD_SV("foo", "bar");

        // clang-format off
        MR_TEST_GENERATE(initial_code,
            "#include \"foo\"",
            " #include \"foo\"",
            "   #include \"foo\"",
            "#include \"foo\" ",
            "#include \"foo\"   ",
            "#include \"foo\" some text that is ignored",
            "#include \"foo\"some text that is ignored",
            "#include \"foo\" // some text that is ignored",
            "#include \"foo\"// some text that is ignored",
            "#include \"foo\"\"some text that is ignored\"",
            "# include \"foo\"",
            "#  include \"foo\"",
            "#include   \"foo\"",
            "#include\"foo\"",
            "   #   include     \"foo\"     "
        );
        // clang-format on

        expected_result = "#line 1\n"
                          "bar\n"
                          "#line 2\n";
    }
    SECTION("parsing #include: malformed syntax") {
        ADD_SV("foo", "bar");

        // clang-format off
        MR_TEST_GENERATE(initial_code,
            "#include /* */ \"foo\"", /* comments are not respected */
            "#include _ \"foo\"",
            "#include \"foo",
            "#include foo",
            "#include foo\"",
            "#include \"\""
        );
        // clang-format on

        expected_ret = Status::ERROR;
    }
    SECTION("parsing #include: not an #include") {
        ADD_SV("foo", "bar");

        // clang-format off
        MR_TEST_GENERATE(initial_code,
            "#includeasdf \"foo\"",
            "#includes \"foo\"",
            "#include_ \"foo\"",
            "_#include \"foo\"",
            "#_include \"foo\"",
            "#INCLUDE \"foo\"",
            "#includ \"foo\"",
            "#i \"foo\""
        );
        // clang-format on

        expected_result = initial_code + '\n';
    }
    SECTION("parsing #pragma once: valid syntax") {
        ADD_SV("foo", "bar");

        // clang-format off
        MR_TEST_GENERATE(initial_code,
            "#pragma once",
            "   #pragma once",
            "#  pragma once",
            "#pragma    once",
            "#pragma once   ",
            "   #   pragma  once    ",
            "#pragma once // some text that is ignored",
            "#pragma once /* some text that is ignored */",
            "#pragma once some text that is ignored"
        );
        // clang-format on

        expected_result = "#line 2\n";
    }
    SECTION("parsing #pragma once: not a #pragma once") {
        ADD_SV("foo", "bar");

        // clang-format off
        MR_TEST_GENERATE(initial_code,
            "#pragma",
            "#pragma\n",
            "#pragma ",
            "#pragma_",
            "#pragmas",
            "#pragm",
            "#pragm once",
            "#pragma oncee",
            "#pragma onc",
            "_pragma once",
            "#pragma_ once",
            "#_pragma once",
            "#pragma once\""
        );
        // clang-format on

        expected_result = initial_code;
        if (!expected_result.empty() && expected_result[expected_result.size() - 1] != '\n')
            expected_result += '\n';
    }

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
