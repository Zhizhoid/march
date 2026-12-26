#pragma once

#include <cstdarg>
#include <glm/glm.hpp>
#include <mrcommon.hpp>

namespace mr::logs {

enum class Level {
    TRACE = 0,
    DEBUG,
    INFO,
    WARNING,
    ERROR,
};

Status init();
void deinit();

bool check_level(Level level);
void vlog(Level level, const char *fmt, va_list args);
[[gnu::format(printf, 2, 3)]] void log(Level level, const char *fmt, ...);
void set_level_threshold(Level level);

void dump(Level level, const char *header, const glm::vec2 &v);
void dump(Level level, const char *header, const glm::vec3 &v);
void dump(Level level, const char *header, const glm::vec4 &v);
void dump(Level level, const char *header, const glm::mat4 &m);

} // namespace mr::logs

#define MR_LOG_TRACE(fmt, ...) mr::logs::log(mr::logs::Level::TRACE, fmt __VA_OPT__(, ) __VA_ARGS__)
#define MR_LOG_DEBUG(fmt, ...) mr::logs::log(mr::logs::Level::DEBUG, fmt __VA_OPT__(, ) __VA_ARGS__)
#define MR_LOG_INFO(fmt, ...) mr::logs::log(mr::logs::Level::INFO, fmt __VA_OPT__(, ) __VA_ARGS__)
#define MR_LOG_WARNING(fmt, ...) mr::logs::log(mr::logs::Level::WARNING, fmt __VA_OPT__(, ) __VA_ARGS__)
#define MR_LOG_ERROR(fmt, ...) mr::logs::log(mr::logs::Level::ERROR, fmt __VA_OPT__(, ) __VA_ARGS__)

#define MR_LOG_DUMP_TRACE(header, x) mr::logs::dump(mr::logs::Level::TRACE, header, x)
#define MR_LOG_DUMP_DEBUG(header, x) mr::logs::dump(mr::logs::Level::DEBUG, header, x)
#define MR_LOG_DUMP_INFO(header, x) mr::logs::dump(mr::logs::Level::INFO, header, x)
#define MR_LOG_DUMP_WARNING(header, x) mr::logs::dump(mr::logs::Level::WARNING, header, x)
#define MR_LOG_DUMP_ERROR(header, x) mr::logs::dump(mr::logs::Level::ERROR, header, x)

#define MR_LOG_FS_SV "%.*s"
#define MR_LOG_ARG_SV(sv) (int)sv.size(), sv.data()
