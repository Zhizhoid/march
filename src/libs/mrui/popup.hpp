#pragma once

#include <cstdarg>

namespace mr::ui::popup {

enum class Level {
    INFO,
    WARNING,
    ERROR,
};

void vpush_message(Level level, const char *fmt, va_list args);
[[gnu::format(printf, 2, 3)]] void push_message(Level level, const char *fmt, ...);
void show_messages();

} // namespace mr::ui::popup
