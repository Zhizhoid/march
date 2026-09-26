#pragma once

#include <string>

namespace logs {

// TODO: add timestamp to logs

enum class Level {
    Debug = 0,
    Info,
    Warning,
    Error,
};

void vlog(Level level, const char *format_str, va_list argv);
void log(Level level, const char *formatStr, ...) [[gnu::format(printf, 2, 3)]];

} // namespace logs
