#include <mrproject.hpp>

#include <filesystem>
#include <format>
#include <fstream>
#include <mrcommon.hpp>
#include <mrlogs.hpp>
#include <nlohmann/json.hpp>

namespace mr::project {

using namespace nlohmann;

static json serialize_tree() {
    /* TODO */
    return {};
}

static json serialize_project() {
    json j;

    j["meta"] = {
        {"march_version", MARCH_VERSION},
    };

    j["tree"] = serialize_tree();

    /* TODO: object types */

    return j;
}

Status Project::save(std::string &error) {
    if (state == ProjectState::UNSAVED) {
        error = "Cannot save project with unknown location";
        return Status::ERROR;
    }

    /* still save if state is SAVED_CLEAN */

    save_as(project_location, error);

    return Status::OK;
}

Status Project::save_as(std::filesystem::path path, std::string &error) {
    std::string path_str = std::filesystem::absolute(path).string();

    std::string j_str = serialize_project().dump(2);

    MR_LOG_TRACE("Saving project:\n"
                 "- path: %s \n"
                 "- data: %s\n",
                 path_str.data(), j_str.data());

    std::ofstream fout(path);
    if (!fout) {
        error = std::format("Failed to open file: {}", path_str);
        return Status::ERROR;
    }

    fout << j_str << "\n";
    fout.close();

    state = ProjectState::SAVED_CLEAN;
    project_location = path;

    return Status::OK;
}

Status Project::load(std::filesystem::path path, std::string &error) {
    /* TODO */
    return Status::ERROR;
}

static Project project_instance;

Project &get() {
    return project_instance;
}

} // namespace mr::project
