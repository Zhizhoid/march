#pragma once

#include <cstdarg>
#include <functional>
#include <string>
#include <vector>

namespace mr::ui::popup {

void show_popups();

namespace msg {

enum class Level {
    INFO,
    WARNING,
    ERROR,
};

void vpush(Level level, const char *fmt, va_list args);
[[gnu::format(printf, 2, 3)]] void push(Level level, const char *fmt, ...);

} // namespace msg

namespace dialog {

using OptionCb = std::function<void()>;

struct DialogOption {
    std::string label;
    OptionCb cb;
};

void push(std::string label, std::string body, std::vector<DialogOption> options, OptionCb default_cb = {});

} // namespace dialog

} // namespace mr::ui::popup
