/* shpp stands for "Shader preprocessor" */

#pragma once

#include <mrcommon.hpp>
#include <string>
#include <unordered_map>

namespace mr::shpp {

/* TODO: probably extend to work with files */
struct IncludeMap {
    std::unordered_map<std::string, std::string_view> _kvs;

    Status add_sv(const std::string &key, std::string_view str);
};

Status preprocess_str(std::string &sout, std::string_view sin, IncludeMap &im, std::string_view own_key, std::string &error);

} // namespace mr::shpp
