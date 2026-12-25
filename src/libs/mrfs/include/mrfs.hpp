#pragma once

#include <string>
#include <string_view>
#include <filesystem>

namespace mr::fs {

std::filesystem::path resolve_rpath(std::string_view rpath);
std::string to_utf8(std::filesystem::path path);
std::filesystem::path to_path(std::string_view utf8_str);

} // namespace mr::fs