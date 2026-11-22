#pragma once

#include <filesystem>
#include <mrcommon.hpp>

namespace mr::project {

enum class ProjectState {
    UNSAVED,
    SAVED_DIRTY,
    SAVED_CLEAN,
};

struct Project {
    ProjectState state = ProjectState::UNSAVED;
    std::filesystem::path project_location;

    void mark_dirty();

    Status save(std::string &error);
    Status save_as(std::filesystem::path path, std::string &error);
    Status load(std::filesystem::path path, std::string &error);
};

Project &get();

} // namespace mr::project
