#pragma once

#include <string_view>

namespace mr::logs {

namespace logfile {

void init();
void deinit();
void write_line(std::string_view str);
void flush();

} // namespace logfile

#ifdef _WIN32
void init_windows();
#endif

} // namespace mr::logs
