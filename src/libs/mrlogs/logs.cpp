#include <mrlogs.hpp>

#include <cassert>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <mutex>
#include <stop_token>
#include <string>
#include <thread>

using namespace std::string_literals;

// TODO: maybe add timestamp to logs
namespace mr::logs {

static constexpr Level DEFAULT_LOG_LEVEL = Level::INFO;

static Level level_threshold;

static bool is_init = false;
static std::jthread worker_thread;
static std::vector<std::string> out_q;
static std::mutex out_q_mutex;

static void worker_func(std::stop_token stoken);

void init() {
    level_threshold = DEFAULT_LOG_LEVEL;
    is_init = true;

    worker_thread = std::jthread(worker_func);
}

void deinit() {
    worker_thread = {};
    is_init = false;
}

static void push_str(std::string &&str) {
    std::lock_guard lock(out_q_mutex);
    out_q.push_back(str);
}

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

/* turns "...\\n..." into "...\\n>>...>| ..." (for each '\\n') */
/* offset: offset after each line break !including the space! */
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

bool check_level(Level level) {
    return level >= level_threshold;
}

/* does not check is_init or level, only uses level for prefix generation */
static std::string vlog_str(Level level, const char *format_str, va_list args) {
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

    return formatted;
}

void vlog(Level level, const char *format_str, va_list args) {
    if (!is_init)
        return;

    if (!check_level(level))
        return;

    push_str(vlog_str(level, format_str, args));
}

void log(Level level, const char *format_str, ...) {
    va_list args;

    va_start(args, format_str);
    vlog(level, format_str, args);
    va_end(args);
}

void set_level_threshold(Level level) {
    level_threshold = level;
}

static void write_str(const std::string &str) {
    std::cout << str << "\n";
}

static void flush() {
    std::cout.flush();
}

static void vlog_direct(Level level, const char *format_str, va_list args) {
    if (!is_init)
        return;

    if (!check_level(level))
        return;

    write_str(vlog_str(level, format_str, args));
}

[[gnu::format(printf, 2, 3)]] static void log_direct(Level level, const char *format_str, ...) {
    va_list args;

    va_start(args, format_str);
    vlog_direct(level, format_str, args);
    va_end(args);
}

static void worker_func(std::stop_token stoken) {
    static thread_local std::vector<std::string> local_q;

    log_direct(Level::TRACE, "Started log worker");

    while (true) {
        out_q_mutex.lock();
        local_q.swap(out_q);
        out_q_mutex.unlock();

        for (const std::string &str : local_q) {
            write_str(str);
        }
        flush();

        if (check_level(Level::TRACE) && local_q.size() != 0) {
            log_direct(Level::TRACE, "Wrote %d logs", (int)local_q.size());
        }

        local_q.clear();

        if (stoken.stop_requested()) {
            break;
        }
    }

    log_direct(Level::TRACE, "Stopped log worker");
}

} // namespace mr::logs
