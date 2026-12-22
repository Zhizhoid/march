#include <mrlogs.hpp>

#include <cassert>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>

using namespace std::string_literals;

// TODO: maybe add timestamp to logs
// TODO: maybe change where the logs are written to
namespace mr::logs {

/* default level threshold is INFO */
static Level level_threshold = Level::INFO;

static const char *level_to_str(Level level) {
    switch (level) {
    case Level::TRACE:
        return "TRACE";
    case Level::DEBUG:
        return "DEBUG";
    case Level::INFO:
        return "INFO";
    case Level::WARNING:
        return "WARNING";
    case Level::ERROR:
        return "ERROR";
    }

    return "UNKNOWN_LEVEL";
}

/**
 * @brief Turns "...\\n..." into "...\\n>>...>| ..." (for each '\\n').
 *
 * @param s
 * @param offset offset after each line break !including the space!
 */
static void pad_new_lines(std::string &s, const size_t offset) {
    if (s.find('\n') == std::string::npos)
        return;

    size_t beg = 0;

    std::string padding = [offset]() -> std::string {
        if (offset == 0)
            return "";
        if (offset == 1)
            return "|";

        std::string ret(offset, '>');
        ret.replace(offset - 2, 2, "| ");
        return ret;
    }();

    // FIXME: a lot of copying...
    while (true) {
        beg = s.find('\n', beg);
        if (beg == std::string::npos)
            return;

        s.insert(beg + 1, padding);

        beg += 1 + offset;
    }
}

static bool check_level(Level level, Level threshold) {
    return level >= threshold;
}

void vlog(Level level, const char *format_str, va_list args) {
    if (!check_level(level, level_threshold))
        return;

    // FIXME: really not optimized...
    std::string prefix = level_to_str(level) + ": "s;
    std::string fmt_final = prefix + format_str;

    va_list args2;
    va_copy(args2, args);

    int ret = vsnprintf(NULL, 0, fmt_final.c_str(), args);
    assert(ret >= 0);

    // + 1 for terminator
    size_t buf_size = (size_t)ret + 1;
    char *buf = new char[buf_size];

    // not using vsnprintf since buf size is calculated by vsnprintf
    vsprintf(buf, fmt_final.c_str(), args2);

    va_end(args2);

    std::string formatted(buf);

    delete[] buf;

    pad_new_lines(formatted, prefix.length());

    printf("%s\n", formatted.c_str());
}

/* TODO: add logging to file (with log rotation) from a worker thread */
void log(Level level, const char *format_str, ...) {
    va_list args;
    va_start(args, format_str);

    vlog(level, format_str, args);

    va_end(args);
}

void set_level_threshold(Level level) {
    level_threshold = level;
}

void dump(Level level, const char *header, const glm::mat4 &m) {
    std::string str(header);
    str += '\n';
    for (size_t i = 0; i < 4; i++) {
        for (size_t j = 0; j < 4; j++) {
            str += std::to_string(m[j][i]);
            if (j != 3)
                str += ", ";
        }
        if (i != 3)
            str += "\n";
    }

    log(level, "%s", str.data());
}

void dump(Level level, const char *header, const glm::vec2 &v) {
    log(level, "%s\n(%f, %f)", header, v.x, v.y);
}

void dump(Level level, const char *header, const glm::vec3 &v) {
    log(level, "%s\n(%f, %f, %f)", header, v.x, v.y, v.z);
}

} // namespace mr::logs
