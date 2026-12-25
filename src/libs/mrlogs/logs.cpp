#include <mrlogs.hpp>

#include "logs.hpp"

#include <atomic>
#include <cassert>
#include <condition_variable>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <mrcommon.hpp>
#include <mutex>
#include <stop_token>
#include <string>
#include <thread>

using namespace std::string_literals;

// TODO: maybe add timestamp to logs
namespace mr::logs {

static constexpr Level DEFAULT_LOG_LEVEL = Level::INFO;

static bool accepting_logs = false;
static std::atomic<Level> level_threshold;

static std::mutex mux;
static std::jthread worker_thread;
static std::vector<std::string> out_q;
static std::condition_variable cv;

static void worker_func(std::stop_token stoken);

Status init() {
#ifdef _WIN32
    init_windows();
#endif

    if (logfile::init() != Status::OK)
        return Status::ERROR;

    level_threshold = DEFAULT_LOG_LEVEL;
    worker_thread = std::jthread(worker_func);

    {
        std::lock_guard lock(mux);
        accepting_logs = true;
    }

    return Status::OK;
}

void deinit() {
    {
        std::lock_guard lock(mux);
        accepting_logs = false;
        worker_thread.request_stop();
    }
    cv.notify_all();
    worker_thread.join();

    logfile::deinit();
}

static void push_str(std::string &&str) {
    {
        std::lock_guard lock(mux);

        if (!accepting_logs)
            return;

        out_q.push_back(std::move(str));
    }
    cv.notify_one();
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

/* does not check level, only uses level for prefix generation */
static std::string vlog_str(Level level, const char *fmt, va_list args) {
    // FIXME: really not optimized...
    std::string prefix = level_to_str(level) + ": "s;
    std::string fmt_final = prefix + fmt;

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

void vlog(Level level, const char *fmt, va_list args) {
    if (!check_level(level))
        return;

    push_str(vlog_str(level, fmt, args));
}

void log(Level level, const char *fmt, ...) {
    va_list args;

    va_start(args, fmt);
    vlog(level, fmt, args);
    va_end(args);
}

void set_level_threshold(Level level) {
    level_threshold = level;
}

static void write_str(std::string_view str) {
    std::cout << str << "\n";
    logfile::write_line(str);
}

static void flush() {
    std::cout.flush();
    logfile::flush();
}

static void vlog_direct(Level level, const char *fmt, va_list args) {
    if (!check_level(level))
        return;

    write_str(vlog_str(level, fmt, args));
}

[[gnu::format(printf, 2, 3)]] static void log_direct(Level level, const char *fmt, ...) {
    va_list args;

    va_start(args, fmt);
    vlog_direct(level, fmt, args);
    va_end(args);
}

static void worker_func(std::stop_token stoken) {
    static thread_local std::vector<std::string> local_q;

    log_direct(Level::TRACE, "Started log worker");

    while (true) {
        {
            std::unique_lock lock(mux);

            if (!stoken.stop_requested())
                cv.wait(lock, [&stoken] { return !out_q.empty() || stoken.stop_requested(); });

            local_q.swap(out_q);

            if (stoken.stop_requested() && local_q.empty())
                break;
        }

        for (const std::string &str : local_q) {
            write_str(str);
        }
        flush();

        local_q.clear();
    }

    log_direct(Level::TRACE, "Stopped log worker");
    flush();
}

} // namespace mr::logs
