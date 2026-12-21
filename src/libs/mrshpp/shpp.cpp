#include <mrshpp.hpp>

#include <cctype>
#include <format>
#include <mrcommon.hpp>
#include <mrlogs.hpp>
#include <sstream>
#include <stack>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>

#define MR_SHPP_CONST_STRLEN(s) (sizeof(s) - 1)

namespace mr::shpp {

enum class LineType {
    MALFORMED = 0,
    REGULAR,
    INCLUDE,
    PRAGMA_ONCE,
};

Status IncludeMap::add_sv(const std::string &key, std::string_view str) {
    if (_kvs.contains(key))
        return Status::ERROR;

    _kvs[key] = str;

    return Status::OK;
}

static inline bool is_whitespace(char c) {
    return std::isspace((unsigned char)c);
}

static inline void skip_whitespace(size_t &i, const std::string_view &line) {
    while (i < line.size() && is_whitespace(line[i]))
        i++;
}

static LineType parse_include(size_t &i, std::string_view line, std::string &include_key, std::string &error) {
    if (i == line.size() || line[i] != '"') {
        error = std::format("Expected '\"' at '{}'", line.substr(i));
        return LineType::MALFORMED;
    }

    i++;

    size_t end_quote_pos = line.find_first_of('"', i);

    if (end_quote_pos == std::string_view::npos) {
        error = std::format("Missing ending quote");
        return LineType::MALFORMED;
    }

    if (end_quote_pos == i) {
        error = std::format("Include key cannot be empty");
        return LineType::MALFORMED;
    }

    include_key = line.substr(i, end_quote_pos - i);

    /* ignoring everyghing after the end quote */

    return LineType::INCLUDE;
}

static bool is_token_delim(char c) {
    return is_whitespace(c) || c == '"';
}

static bool is_token(std::string_view s, std::string_view token) {
    if (!s.starts_with(token))
        return false;

    if (s.size() == token.size())
        return true;

    return is_token_delim(s[token.size()]);
}

static LineType parse_pragma(size_t &i, std::string_view line, std::string &error) {
    if (i == line.size()) {
        error = std::format("Unexpected end of line at '{}'", line.substr(i));
        return LineType::MALFORMED;
    }

    if (is_token(line.substr(i), "once")) {
        i += MR_SHPP_CONST_STRLEN("once");

        if (i < line.size() && !is_whitespace(line[i]))
            return LineType::REGULAR;

        /* ignoring everyghing after "once" */
        return LineType::PRAGMA_ONCE;
    }

    return LineType::REGULAR;
}

static LineType parse_line(std::string_view line, std::string &include_key, std::string &error) {
    size_t i = 0;

    skip_whitespace(i, line);

    if (i == line.size() || line[i] != '#') {
        return LineType::REGULAR;
    }

    i++;

    skip_whitespace(i, line);

    if (is_token(line.substr(i), "include")) {
        i += MR_SHPP_CONST_STRLEN("include");
        skip_whitespace(i, line);

        return parse_include(i, line, include_key, error);
    }

    if (is_token(line.substr(i), "pragma")) {
        i += MR_SHPP_CONST_STRLEN("pragma");

        if (i < line.size() && !is_whitespace(line[i]))
            return LineType::REGULAR;

        skip_whitespace(i, line);

        return parse_pragma(i, line, error);
    }

    return LineType::REGULAR;
}

struct StackElem {
    std::string key;
    std::string_view text;
    size_t line_idx;
};

struct PreprocCtx {
    std::ostream &fout;
    IncludeMap &im;
    std::stack<StackElem> st;

    /* keys that should be ignored because "#pragma once" has been encountered in them */
    std::unordered_set<std::string> reserved_keys;

    /* works because #include directives are not affected by #define/#ifdef */
    std::unordered_set<std::string> encountered_keys;
};

static Status handle_include(const std::string &include_key, PreprocCtx &ctx, std::string &error) {
    if (!ctx.im._kvs.contains(include_key)) {
        error = std::format("Unknown include key: \"{}\"", include_key);
        return Status::ERROR;
    }

    if (ctx.reserved_keys.contains(include_key)) {
        ctx.fout << "#line " << ctx.st.top().line_idx + 2 << "\n";
        return Status::OK;
    }

    if (ctx.encountered_keys.contains(include_key)) {
        error = std::format("Infinity recursion detected, repeated (whichin itself) key: \"{}\"", include_key);
        return Status::ERROR;
    }

    ctx.fout << "#line 1" << "\n";
    ctx.st.push({include_key, ctx.im._kvs[include_key], 0});
    ctx.encountered_keys.insert(include_key);

    return Status::OK;
}

static Status preprocess(std::ostream &fout, std::string_view sin, IncludeMap &im, std::string &error,
                         std::string own_key) {
    PreprocCtx ctx{fout, im, {}, {}, {}};

    ctx.st.push({own_key, sin, 0});
    ctx.encountered_keys.insert(own_key);

    while (!ctx.st.empty()) {
        auto &[key, text, line_idx] = ctx.st.top();

        if (text.size() == 0) {
            ctx.st.pop();
            ctx.encountered_keys.erase(key);

            if (!ctx.st.empty()) {
                /* #line is 1-based */
                fout << "#line " << ctx.st.top().line_idx + 1 << "\n";
            }

            continue;
        }

        size_t line_end_idx = text.find_first_of('\n');
        std::string_view line = text.substr(0, line_end_idx);

        std::string include_key, line_error;

        switch (parse_line(line, include_key, line_error)) {
        case LineType::MALFORMED:
            error = std::format("Parse error in file \"{}\" at line {}: {}: ", key, line_idx, line_error);
            return Status::ERROR;

        case LineType::REGULAR:
            fout << line << "\n";
            break;

        case LineType::INCLUDE:
            if (handle_include(include_key, ctx, line_error) != Status::OK) {
                error = std::format("Error in file \"{}\" at line {}: {}", key, line_idx, line_error);
                return Status::ERROR;
            }
            break;

        case LineType::PRAGMA_ONCE:
            ctx.reserved_keys.insert(key);
            fout << "#line " << line_idx + 2 << "\n";
            break;
        }

        size_t new_line_start_idx = line_end_idx;
        if (new_line_start_idx != std::string_view::npos) {
            new_line_start_idx++;

            if (new_line_start_idx == text.size())
                new_line_start_idx = std::string_view::npos;
        }

        if (new_line_start_idx != std::string_view::npos) {
            text = text.substr(new_line_start_idx);
            line_idx++;
        } else {
            text = {};
            line_idx++;
        }
    }

    return Status::OK;
}

Status preprocess_str(std::string &sout, std::string_view sin, IncludeMap &im, std::string_view own_key,
                      std::string &error) {
    std::stringstream fout;

    Status ret = preprocess(fout, sin, im, error, std::string(own_key));

    if (ret == Status::OK)
        sout = fout.str();

    return ret;
}

} // namespace mr::shpp
