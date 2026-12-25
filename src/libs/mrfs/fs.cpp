#include <mrfs.hpp>

#include <climits>
#include <filesystem>
#include <raylib.h>
#include <string>

namespace mr::fs {

/* rpath - path relative to executable location */
std::filesystem::path resolve_rpath(std::string_view rpath) {
    static thread_local std::filesystem::path exec_path = GetApplicationDirectory();

    return exec_path / rpath;
}

std::string to_utf8(std::filesystem::path path) {
    return std::string(reinterpret_cast<const char *>(path.u8string().data()));
}

static std::u8string sv_to_ustr(std::string_view utf8_str) {
    std::u8string ustr;
    ustr.reserve(utf8_str.size());

    static_assert(CHAR_BIT == 8);
    for (char c : utf8_str) {
        ustr.push_back((char8_t)(unsigned char)c);
    }

    return ustr;
}

std::filesystem::path to_path(std::string_view utf8_str) {
    return std::filesystem::path(sv_to_ustr(utf8_str));
}

} // namespace mr::fs
