#pragma once

#include <string>
#include <string_view>
#include <filesystem>

namespace mr::fs {

std::filesystem::path resolve_app_local_path(std::string_view app_local_path);
std::string to_utf8(std::filesystem::path path);
std::filesystem::path to_path(std::string_view utf8_str);

} // namespace mr::fs