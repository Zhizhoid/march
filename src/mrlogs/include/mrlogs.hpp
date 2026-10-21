#pragma once

#include <cstdarg>

namespace mr::logs {

enum class Level {
    TRACE = 0,
    DEBUG,
    INFO,
    WARNING,
    ERROR,
};

void vlog(Level level, const char *format_str, va_list argv);
void log(Level level, const char *formatStr, ...) [[gnu::format(printf, 2, 3)]];
void set_level_threshold(Level level);

} // namespace mr::logs

#define MR_LOG_TRACE(format_str, ...) logs::log(logs::Level::TRACE, format_str __VA_OPT__(, ) __VA_ARGS__)
#define MR_LOG_DEBUG(format_str, ...) logs::log(logs::Level::DEBUG, format_str __VA_OPT__(, ) __VA_ARGS__)
#define MR_LOG_INFO(format_str, ...) logs::log(logs::Level::INFO, format_str __VA_OPT__(, ) __VA_ARGS__)
#define MR_LOG_WARNING(format_str, ...) logs::log(logs::Level::WARNING, format_str __VA_OPT__(, ) __VA_ARGS__)
#define MR_LOG_ERROR(format_str, ...) logs::log(logs::Level::ERROR, format_str __VA_OPT__(, ) __VA_ARGS__)
