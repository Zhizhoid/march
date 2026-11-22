#include <mrproject.hpp>

#include <cstdlib>
#include <filesystem>
#include <format>
#include <fstream>
#include <mrcommon.hpp>
#include <mrlogs.hpp>
#include <mrmath.hpp>
#include <mrobj.hpp>
#include <nlohmann/json.hpp>
#include <stdexcept>
#include <string>

namespace mr::project {

using namespace nlohmann;

class ParseError : public std::invalid_argument {
    using std::invalid_argument::invalid_argument;
};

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
        j["attr0"] = serialize_vec4(node->data.object.attr0);
    }

    return j;
}

static obj::NodeType deserialize_node_type(int i) {
    switch ((obj::NodeType)i) {
    case obj::NodeType::SCENE:
    case obj::NodeType::OBJECT:
        return (obj::NodeType)i;
    default:
        throw ParseError(std::format("Unknown node type: {}", i));
    }
}

static obj::NodeOperation deserialize_node_operation(int i) {
    switch ((obj::NodeOperation)i) {
    case obj::NodeOperation::NONE:
    case obj::NodeOperation::UNION:
    case obj::NodeOperation::INTERSECT:
    case obj::NodeOperation::SUBTRACT:
        return (obj::NodeOperation)i;
    default:
        throw ParseError(std::format("Unknown node operation: {}", i));
    }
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

static Status serialize_project(json &j, std::string &error) {
    j = {};

    try {
        j["meta"] = serialize_meta();
        j["tree"] = serialize_scene_children(obj::SceneRef(obj::get_root_node_id()));
    } catch (const json::exception &e) {
        j = {};
        error = std::format("Failed to serialize project: {}", e.what());
        return Status::ERROR;
    }

    return Status::OK;
}

static Status deserialize_project(const json &j, std::string &error) {
    obj::clear_root_scene();

    try {
        deserialize_scene_children(j.at("tree"), obj::SceneRef(obj::get_root_node_id()));
        /* TODO: check if version is compatible */
        /* no need to deserialize meta currently */
    } catch (const ParseError &e) {
        obj::clear_root_scene();
        error = std::format("Failed to parse project file (logical error): {}", e.what());
        return Status::ERROR;
    } catch (const json::exception &e) {
        obj::clear_root_scene();
        error = std::format("Failed to parse project file: {}", e.what());
        return Status::ERROR;
    }

    return Status::OK;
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
    fout.close();

    state = ProjectState::SAVED_CLEAN;
    project_location = path;

    return Status::OK;
}

Status Project::load(std::filesystem::path path, std::string &error) {
    std::string path_str = std::filesystem::absolute(path).string();

    MR_LOG_DEBUG("Loading project:\n"
                 "- path: %s \n",
                 path_str.data());

    std::ifstream fin(path);
    if (!fin) {
        error = std::format("Failed to open file: {}", path_str);
        return Status::ERROR;
    }

    json j;

    try {
        fin >> j;
    } catch (const json::exception &e) {
        error = std::format("Failed to open project file as JSON: {}", e.what());
        return Status::ERROR;
    }

    fin.close();

    if (deserialize_project(j, error) != Status::OK)
        return Status::ERROR;

    state = ProjectState::SAVED_CLEAN;
    project_location = path;

    return Status::OK;
}

static Project project_instance;

Project &get() {
    return project_instance;
}

} // namespace mr::project
