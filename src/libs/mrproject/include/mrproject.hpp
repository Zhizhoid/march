#pragma once

#include <filesystem>
#include <mrcommon.hpp>
#include <mrobj.hpp>

namespace mr::project {

class Project {
  public:
    bool has_location = false;
    bool is_dirty = false;
    std::filesystem::path project_path;
    obj::ShapeSet shape_set_local;

    Status save(std::string &error);
    Status save_as(std::filesystem::path path, std::string &error);
    Status load(std::filesystem::path path, std::string &error);
    void clear();
    Status reload(std::string &error);
    void mark_dirty();

  private:
    Status reload_local_shapes(std::string &error);
};

Project &get();

} // namespace mr::project
