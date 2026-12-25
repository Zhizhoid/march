#pragma once

#include <cstdarg>
#include <glm/glm.hpp>

namespace mr::logs {

enum class Level {
    TRACE = 0,
    DEBUG,
    INFO,
    WARNING,
    ERROR,
};

void init();
void deinit();

bool check_level(Level level);
void vlog(Level level, const char *format_str, va_list argv);
[[gnu::format(printf, 2, 3)]] void log(Level level, const char *formatStr, ...);
void set_level_threshold(Level level);

void dump(Level level, const char *header, const glm::vec2 &v);
void dump(Level level, const char *header, const glm::vec3 &v);
void dump(Level level, const char *header, const glm::mat4 &m);

} // namespace mr::logs

#define MR_LOG_TRACE(format_str, ...) mr::logs::log(mr::logs::Level::TRACE, format_str __VA_OPT__(, ) __VA_ARGS__)
#define MR_LOG_DEBUG(format_str, ...) mr::logs::log(mr::logs::Level::DEBUG, format_str __VA_OPT__(, ) __VA_ARGS__)
#define MR_LOG_INFO(format_str, ...) mr::logs::log(mr::logs::Level::INFO, format_str __VA_OPT__(, ) __VA_ARGS__)
#define MR_LOG_WARNING(format_str, ...) mr::logs::log(mr::logs::Level::WARNING, format_str __VA_OPT__(, ) __VA_ARGS__)
#define MR_LOG_ERROR(format_str, ...) mr::logs::log(mr::logs::Level::ERROR, format_str __VA_OPT__(, ) __VA_ARGS__)

#define MR_LOG_DUMP_TRACE(header, x) mr::logs::dump(mr::logs::Level::TRACE, header, x)
#define MR_LOG_DUMP_DEBUG(header, x) mr::logs::dump(mr::logs::Level::DEBUG, header, x)
#define MR_LOG_DUMP_INFO(header, x) mr::logs::dump(mr::logs::Level::INFO, header, x)
#define MR_LOG_DUMP_WARNING(header, x) mr::logs::dump(mr::logs::Level::WARNING, header, x)
#define MR_LOG_DUMP_ERROR(header, x) mr::logs::dump(mr::logs::Level::ERROR, header, x)

#define MR_LOG_FS_SV "%.*s"
#define MR_LOG_ARG_SV(sv) (int)sv.size(), sv.data()
