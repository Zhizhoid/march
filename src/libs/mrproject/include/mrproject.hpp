#pragma once

#include <filesystem>
#include <mrcommon.hpp>
#include <mrobj.hpp>

namespace mr::project {

enum class ProjectState {
    UNSAVED,
    SAVED_DIRTY,
    SAVED_CLEAN,
};

class Project {
  public:
    ProjectState state = ProjectState::UNSAVED;
    std::filesystem::path project_path;
    obj::ShapeSet shape_set_local;

    void mark_dirty(); /* TODO */

    Status save(std::string &error);
    Status save_as(std::filesystem::path path, std::string &error);
    Status load(std::filesystem::path path, std::string &error);
    void clear();
    Status reload(std::string &error);

  private:
    Status reload_local_shapes(std::string &error);
};

Project &get();

} // namespace mr::project
