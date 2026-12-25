#pragma once

#include <string_view>
#include <mrcommon.hpp>

namespace mr::logs {

namespace logfile {

Status init();
void deinit();
Status write_line(std::string_view str);
Status flush();

} // namespace logfile

#ifdef _WIN32
void init_windows();
#endif

} // namespace mr::logs
