/* shpp stands for "Shader preprocessor" */

#pragma once

#include <map>
#include <mrcommon.hpp>
#include <string>

namespace mr::shpp {

/* TODO: probably extend to work with files */
struct IncludeMap {
    std::map<std::string, std::string_view> _kvs;

    Status add_sv(const std::string &key, std::string_view str);
};

Status preprocess_str(std::string &sout, std::string_view sin, IncludeMap &im, std::string &error);

} // namespace mr::shpp
