#include <cctype>
#include <format>
#include <mrshpp.hpp>

#include <mrcommon.hpp>
#include <spanstream>
#include <sstream>
#include <string>
#include <string_view>

#define MR_SHPP_CONST_STRLEN(s) (sizeof(s) - 1)

namespace mr::shpp {

enum class LineType {
    MALFORMED = 0,
    REGULAR,
    INCLUDE,
};

Status IncludeMap::add_sv(const std::string &key, std::string_view str) {
    if (_kvs.contains(key))
        return Status::ERROR;

    _kvs[key] = str;

    return Status::OK;
}

static inline void skip_whitespace(size_t &i, const std::string_view &line) {
    while (i < line.size() && std::isspace(line[i]))
        i++;
}

static LineType parse_line(std::string_view line, std::string &include_key, std::string &error) {
    size_t i = 0;

    skip_whitespace(i, line);

    if (i == line.size() || line[i] != '#') {
        return LineType::REGULAR;
    }

    i++;

    skip_whitespace(i, line);

    if (!line.substr(i).starts_with("include"))
        return LineType::REGULAR;

    i += MR_SHPP_CONST_STRLEN("include");

    skip_whitespace(i, line);

    if (i == line.size() || line[i] != '"') {
        error = std::format("Expected '\"' at '{}'", line.substr(i));
        return LineType::MALFORMED;
    }

    i++;

    size_t end_quote_pos = i;
    while (end_quote_pos < line.size() && line[end_quote_pos] != '"')
        end_quote_pos++;

    if (end_quote_pos == line.size()) {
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

static Status insert_include(std::ostream &fout, IncludeMap &im, const std::string &include_key, size_t line_idx,
                             std::string &error) {
    /*  */
    if (!im._kvs.contains(include_key)) {
        error = std::format("Unknown include key: \"{}\"", include_key);
        return Status::ERROR;
    }

    fout << im._kvs[include_key] << "\n";

    /* #line is 1-based */
    fout << "#line " << line_idx + 2 << "\n";
    return Status::OK;
}

static Status preprocess(std::ostream &fout, std::istream &fin, IncludeMap &im, std::string &error) {
    std::string line;
    size_t line_idx = 0;

    while (std::getline(fin, line)) {
        std::string include_key, line_error;

        switch (parse_line(line, include_key, error)) {
        case LineType::MALFORMED:
            error = std::format("Parse error at line {}: {}: ", line_idx, line_error);
            return Status::ERROR;

        case LineType::REGULAR:
            fout << line << "\n";
            break;

        case LineType::INCLUDE:
            if (insert_include(fout, im, include_key, line_idx, line_error) != Status::OK) {
                error = std::format("Error at line {}: {}", line_idx, line_error);
                return Status::ERROR;
            }

            break;
        }

        line_idx++;
    }

    return Status::OK;
}

Status preprocess_str(std::string &sout, std::string_view sin, IncludeMap &im, std::string &error) {
    std::ispanstream fin(sin);
    std::stringstream fout;

    Status ret = preprocess(fout, fin, im, error);

    if (ret == Status::OK)
        sout = fout.str();

    return ret;
}

} // namespace mr::shpp
