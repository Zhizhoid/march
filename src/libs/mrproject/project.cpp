#include <mrproject.hpp>

#include <cstdlib>
#include <filesystem>
#include <format>
#include <fstream>
#include <mrcommon.hpp>
#include <mrfs.hpp>
#include <mrlogs.hpp>
#include <mrmath.hpp>
#include <mrobj.hpp>
#include <mrsettings.hpp>
#include <mrundo.hpp>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <string>

namespace mr::project {

using namespace nlohmann;

class ParseError : public std::invalid_argument {
    using std::invalid_argument::invalid_argument;
};

static const json *get_jopt(const json &j, std::string_view key) {
    auto it = j.find(key);
    return it == j.end() ? NULL : &*it;
}

static const json *get_jopt(const json *pj, std::string_view key) {
    return pj == NULL ? NULL : get_jopt(*pj, key);
}

static json serialize_ivec2(const glm::ivec2 &v) {
    return json::array({v.x, v.y});
}

static glm::ivec2 deserialize_ivec2(const json &j) {
    return glm::ivec2((int)j.at(0), (int)j.at(1));
}

static json serialize_vec3(const glm::vec3 &v) {
    return json::array({
        v.x,
        v.y,
        v.z,
    });
}

static glm::vec3 deserialize_vec3(const json &j) {
    return glm::vec3((float)j.at(0), (float)j.at(1), (float)j.at(2));
}

static json serialize_vec4(const glm::vec4 &v) {
    return json::array({
        v.x,
        v.y,
        v.z,
        v.w,
    });
}

static glm::vec4 deserialize_vec4(const json &j) {
    return glm::vec4((float)j.at(0), (float)j.at(1), (float)j.at(2), (float)j.at(3));
}

static json serialize_quat(const glm::quat &q) {
    return json::array({
        q.w,
        q.x,
        q.y,
        q.z,
    });
}

static glm::quat deserialize_quat(const json &j) {
    return glm::quat((float)j.at(0), (float)j.at(1), (float)j.at(2), (float)j.at(3));
}

static json serialize_uniform_transform(const math::UniformTransform &ut) {
    return json{
        {"pos", serialize_vec3(ut.pos)},
        {"rot", serialize_quat(ut.rot)},
        {"scale", ut.scale},
    };
}

static math::UniformTransform deserialize_uniform_transform(const json &j) {
    return math::UniformTransform(deserialize_vec3(j.at("pos")), deserialize_quat(j.at("rot")), j.at("scale"));
}

static json serialize_scene_children(obj::SceneRef scene);

static json serialize_node(obj::NodeRef node) {
    json j{
        {"type", (int)node->type},
        {"name", node->name},
        {"op", (int)node->op},
        {"op_factor", node->op_factor},
        {"transform", serialize_uniform_transform(node->_transform)},
    };

    if (node->type == obj::NodeType::SCENE) {
        j["children"] = serialize_scene_children(obj::SceneRef(node));
    } else { /* OBJECT */
        /* TODO: maybe serialize parameters not as attr0 but differently? */
        auto &reg = obj::get_shape_registry();
        std::string_view shape_key = reg.get_shape(node->data.object.shape_id).data.key;

        j["shape"] = shape_key;
        j["color"] = serialize_vec3(glm::vec3(node->data.object.color));
        j["attr0"] = serialize_vec4(node->data.object.attr0);
    }

    return j;
}

static obj::NodeType deserialize_node_type(int i) {
    switch ((obj::NodeType)i) {
    case obj::NodeType::SCENE:
    case obj::NodeType::OBJECT:
        return (obj::NodeType)i;
    }

    throw ParseError(std::format("Unknown node type: {}", i));
}

static obj::NodeOperation deserialize_node_operation(int i) {
    switch ((obj::NodeOperation)i) {
    case obj::NodeOperation::NONE:
    case obj::NodeOperation::UNION:
    case obj::NodeOperation::INTERSECT:
    case obj::NodeOperation::SUBTRACT:
        return (obj::NodeOperation)i;
    }

    throw ParseError(std::format("Unknown node operation: {}", i));
}

static void deserialize_scene_children(const json &j, obj::SceneRef scene);

static obj::NodeRef deserialize_node(const json &j) {
    obj::NodeType type = deserialize_node_type(j.at("type"));
    std::string name = j.at("name");

    obj::NodeRef node = obj::NodeRef(obj::create_node(type, name));

    try {
        node->op = deserialize_node_operation(j.at("op"));
        node->op_factor = j.at("op_factor");
        node->_transform = deserialize_uniform_transform(j.at("transform"));

        if (node->type == obj::NodeType::SCENE) {
            deserialize_scene_children(j.at("children"), obj::SceneRef(node));
        } else { /* OBJECT */
            /* TODO: maybe serialize parameters not as attr0 but differently? */
            /* TODO: maybe lookup shape not just by key but also by version? */
            auto &reg = obj::get_shape_registry();
            std::string shape_key = j.at("shape");
            obj::Shape *pshape = reg.try_get_shape_by_key(shape_key);

            if (pshape == NULL) {
                throw ParseError(std::format("Unknown shape: {}", shape_key));
            }

            node->data.object.shape_id = pshape->id;
            node->data.object.color = glm::vec4(deserialize_vec3(j.at("color")), 1.0f);
            node->data.object.attr0 = deserialize_vec4(j.at("attr0"));
        }
    } catch (...) {
        obj::delete_node(node->id);
        throw;
    }

    return node;
}

static json serialize_scene_children(obj::SceneRef scene) {
    json j = json::array();

    for (auto child = scene.get_first_child(); child.exists(); child = child.get_next_child()) {
        j.push_back(serialize_node(child));
    }

    return j;
}

static void deserialize_scene_children(const json &j, obj::SceneRef scene) {
    for (const auto &[key, val] : j.items()) {
        obj::NodeRef node = deserialize_node(val);
        scene.add_child(node, scene.get_last_child());
    }
}

static json serialize_meta() {
    return json{
        {"march_version", json::array({
                              (int)atoi(MARCH_VERSION_MAJOR),
                              (int)atoi(MARCH_VERSION_MINOR),
                              (int)atoi(MARCH_VERSION_PATCH),
                          })},
    };
}

static json serialize_project_settings() {
    const auto &s = settings::project::get();

    /* always store all settings, even with default values */
    return json{
        {"resolution", serialize_ivec2(s.resolution)},
        {"bg_color", serialize_vec4(s.bg_color)},
    };
}

static settings::project::ProjectSettings deserialize_project_settings(const json *pj) {
    /* use default values for unset settings for backward compatibility */
    auto s = settings::project::get_default_settings();

    if (pj == NULL)
        return s;

    const json *pfield = NULL;

    if ((pfield = get_jopt(pj, "resolution")) != NULL)
        s.resolution = deserialize_ivec2(*pfield);
    if ((pfield = get_jopt(pj, "bg_color")) != NULL)
        s.bg_color = deserialize_vec4(*pfield);

    return s;
}

static Status serialize_project(json &j, std::string &error) {
    j = {};

    try {
        j["meta"] = serialize_meta();
        j["settings"] = serialize_project_settings();
        j["tree"] = serialize_scene_children(obj::SceneRef(obj::get_root_node_id()));
    } catch (const json::exception &e) {
        j = {};
        error = std::format("Failed to serialize project: {}", e.what());
        return Status::ERROR;
    }

    return Status::OK;
}

/* does not clear project on fail */
static Status deserialize_project(const json &j, std::string &error) {
    try {
        deserialize_scene_children(j.at("tree"), obj::SceneRef(obj::get_root_node_id()));
        /* allow unset "settings" */
        settings::project::set(deserialize_project_settings(get_jopt(j, "settings")));
        /* TODO: check if version is compatible */
        /* no need to deserialize meta currently */
    } catch (const ParseError &e) {
        error = std::format("Failed to parse project file (logical error): {}", e.what());
        return Status::ERROR;
    } catch (const json::exception &e) {
        error = std::format("Failed to parse project file: {}", e.what());
        return Status::ERROR;
    }

    return Status::OK;
}

void Project::clear() {
    obj::clear_root_scene();
    has_location = false;
    is_dirty = false;
    project_path.clear();
    shape_set_local.remove_all(obj::get_shape_registry());
    settings::project::reset_to_defaults();
    undo::get().clear();
    undo::get().commit();
}

Status Project::save(std::string &error) {
    if (!has_location) {
        error = "Cannot save project without a location";
        return Status::ERROR;
    }

    /* still save if state is SAVED_CLEAN */
    return save_as(project_path, error);
}

Status Project::save_as(std::filesystem::path path, std::string &error) {
    std::string path_str = fs::to_utf8(std::filesystem::absolute(path));

    MR_LOG_DEBUG("Saving project:\n"
                 "- path: %s \n",
                 path_str.data());

    json j;
    if (serialize_project(j, error) != Status::OK)
        return Status::ERROR;

    std::ofstream fout(path);
    if (!fout) {
        error = std::format("Failed to open file: {}", path_str);
        return Status::ERROR;
    }

    std::string j_str = j.dump(1, '\t');
    fout << j_str << "\n";

    if (!fout) {
        error = std::format("Failed to write to file: {}", path_str);
        return Status::ERROR;
    }

    fout.close();

    has_location = true;
    is_dirty = false;
    project_path = path;

    return Status::OK;
}

Status Project::load(std::filesystem::path path, std::string &error) {
    std::string path_str = fs::to_utf8(std::filesystem::absolute(path));

    MR_LOG_DEBUG("Loading project:\n"
                 "- path: %s \n",
                 path_str.data());

    clear();
    project_path = path;
    has_location = true;
    is_dirty = false;

    std::ifstream fin(path);
    if (!fin) {
        error = std::format("Failed to open file: {}", path_str);
        clear();
        return Status::ERROR;
    }

    json j;
    try {
        fin >> j;
    } catch (const json::exception &e) {
        error = std::format("Failed to open project file as JSON: {}", e.what());
        clear();
        return Status::ERROR;
    }

    fin.close();

    /* reload shapes first to make shape registry relevant for loading the root scene */
    if (reload_local_shapes(error) != Status::OK) {
        clear();
        return Status::ERROR;
    }

    if (deserialize_project(j, error) != Status::OK) {
        clear();
        return Status::ERROR;
    }

    undo::get().clear();
    undo::get().commit();

    return Status::OK;
}

Status Project::reload(std::string &error) {
    if (!has_location) {
        MR_LOG_DEBUG("Project does not have a location, skipping reloading project");
        return Status::OK;
    }

    return load(project_path, error);
}

static Project project_instance;

Project &get() {
    return project_instance;
}

struct ShapeManifest {
    std::string key;
    std::string name;
    std::string path;
    glm::vec4 attr0_default;
};

static Status deserialize_shape_manifest(ShapeManifest &out, const json &j, std::string &error) {
    try {
        out.key = j.at("key");
        out.name = j.at("name");
        out.path = j.at("path");
        out.attr0_default = deserialize_vec4(j.at("defaults").at("attr0"));
    } catch (const json::exception &e) {
        error = std::format("Failed to parse shape.json: {}", e.what());
        return Status::ERROR;
    }

    return Status::OK;
}

static Status load_shape(Project &proj, const std::filesystem::path &shape_dir_path, std::string &error) {
    std::filesystem::path shape_manifest_path = shape_dir_path / "shape.json";
    std::string shape_manifest_path_str = fs::to_utf8(std::filesystem::absolute(shape_manifest_path));

    std::ifstream fin;

    fin.open(shape_manifest_path);

    if (!fin) {
        error = std::format("Failed to open file: {}", shape_manifest_path_str);
        return Status::ERROR;
    }

    json j_manifest;
    try {
        fin >> j_manifest;
    } catch (const json::exception &e) {
        error = std::format("Failed to open shape.json as JSON: {}", e.what());
        return Status::ERROR;
    }

    fin.close();

    ShapeManifest shape_manifest;
    if (deserialize_shape_manifest(shape_manifest, j_manifest, error) != Status::OK) {
        return Status::ERROR;
    }

    obj::ShapeData shape_data;
    shape_data.key = shape_manifest.key;
    shape_data.visible_name = shape_manifest.name;
    shape_data.attr0_default = shape_manifest.attr0_default;

    std::filesystem::path shape_code_path = shape_dir_path / shape_manifest.path;
    std::string shape_code_path_str = fs::to_utf8(std::filesystem::absolute(shape_code_path));
    fin.open(shape_code_path);

    if (!fin) {
        error = std::format("Failed to open file: {}", shape_code_path_str);
        return Status::ERROR;
    }

    /* read the whole file */
    shape_data.code = std::string(std::istreambuf_iterator(fin), {});

    fin.close();

    /* some basic validation */
    if (shape_data.code.empty()) {
        error = std::format("Shape code is empty: {}", shape_code_path_str);
        return Status::ERROR;
    }

    obj::ShapeRegistry &reg = obj::get_shape_registry();
    if (proj.shape_set_local.add(reg, shape_data, error) == obj::SHAPE_ID_NULL) {
        error = std::format("Failed to load shape: {}", error);
        return Status::ERROR;
    }

    return Status::OK;
}

/*
 * Project directory structure:
 *  path/to/project/my_project/
 *  -- my_project.march         <-- project_path
 *  -- shapes/                  <-- fixed name
 *  ---- my_shape/
 *  ------ shape.json           <-- fixed name
 *  ------ shape.glsl
 *  ---- ...
 */
Status Project::reload_local_shapes(std::string &error) {
    obj::ShapeRegistry &reg = obj::get_shape_registry();

    /* OK might be returned if "shapes/" dir does not exist, but it is ok to clear local shape set in that case */
    shape_set_local.remove_all(reg);

    std::filesystem::path project_dir_path = project_path.parent_path();
    std::filesystem::path shapes_dir_path = project_dir_path / "shapes";
    std::string shapes_dir_path_str = fs::to_utf8(std::filesystem::absolute(shapes_dir_path));

    if (!std::filesystem::exists(shapes_dir_path)) {
        MR_LOG_DEBUG("Project-local \"shapes\" directory does not exist, skipping loading project-local shapes:\n"
                     "- expected directory: %s",
                     shapes_dir_path_str.data());
        return Status::OK;
    }

    if (!std::filesystem::is_directory(shapes_dir_path)) {
        error = std::format("Project-local \"shapes\" is not a directory: {}", shapes_dir_path_str);
        return Status::ERROR;
    }

    for (const auto &dir_entry : std::filesystem::directory_iterator(shapes_dir_path)) {
        if (!dir_entry.is_directory()) {
            /* skip non-directories */
            continue;
        }

        if (load_shape(*this, dir_entry.path(), error) != Status::OK) {
            shape_set_local.remove_all(reg);
            return Status::ERROR;
        }
    }

    return Status::OK;
}

void Project::mark_dirty() {
    is_dirty = true;
}

} // namespace mr::project
