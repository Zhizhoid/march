#include "ui_handlers.hpp"

#include <format>
#include <glm/glm.hpp>
#include <mrlogs.hpp>
#include <mrobj.hpp>
#include <mrproject.hpp>
#include <mrprot.hpp>
#include <mrrender.hpp>
#include <mrsettings.hpp>
#include <mrui.hpp>
#include <mrundo.hpp>
#include <raylib.h>
#include <string>

namespace mr::ui_handlers {

static render::Renderer *renderer = NULL;

// clang-format off
/*  X(  event_type,                 is_dirty,   is_logged   ) */
#define DATA                                                    \
    X(  NODE_CREATE,                true,       true        )   \
    X(  NODE_DELETE,                true,       true        )   \
    X(  NODE_UPDATE,                true,       true        )   \
    X(  NODE_REPARENT,              true,       true        )   \
    X(  VIEWPORT_RENDER,            false,      false       )   \
    X(  VIEWPORT_SELECT_NODE,       false,      true        )   \
    X(  PROJECT_SAVE,               false,      true        )   \
    X(  PROJECT_LOAD,               false,      true        )   \
    X(  PROJECT_NEW,                false,      true        )   \
    X(  PROJECT_RELOAD,             false,      true        )   \
    X(  RENDER_IMAGE,               false,      true        )   \
    X(  PROJECT_SETTINGS_UPDATE,    true,       true        )   \
    X(  UB_COMMIT,                  false,      true        )   \
    X(  UB_UNDO,                    true,       true        )   \
    X(  UB_REDO,                    true,       true        )
// clang-format on

static const char *event_type_to_str(ui::EventType type) {
#define X(event_type, is_dirty, is_logged)                                                                             \
    case ui::EventType::event_type:                                                                                    \
        return #event_type;

    switch (type) { DATA }
    MR_LOG_ERROR("Unknown event type: %d", (int)type);
    return "UNKNOWN_EVENT_TYPE";

#undef X
}

static bool is_event_type_project_dirty(ui::EventType type) {
#define X(event_type, is_dirty, is_logged)                                                                             \
    case ui::EventType::event_type:                                                                                    \
        return is_dirty;

    switch (type) { DATA }
    MR_LOG_ERROR("Unknown event type: %d", (int)type);
    return false;

#undef X
}

static bool is_event_type_logged(ui::EventType type) {
#define X(event_type, is_dirty, is_logged)                                                                             \
    case ui::EventType::event_type:                                                                                    \
        return is_logged;

    switch (type) { DATA }
    MR_LOG_ERROR("Unknown event type: %d", (int)type);
    return false;

#undef X
}

static size_t calc_prot_buf_obj_count(size_t cnt_object, size_t cnt_scene) {
    /* -1 because cnt_scene includes root node */
    return cnt_object + (cnt_scene - 1) * 2;
}

static bool check_can_create_node(ui::EventDataNodeCreate *data, std::string &error) {
    const auto &stat = obj::get_node_tree_stat();
    size_t cnt_object = stat.object_node_cnt;
    size_t cnt_scene = stat.scene_node_cnt;

    switch (data->node_type) {
    case obj::NodeType::SCENE:
        cnt_scene++;
        break;
    case obj::NodeType::OBJECT:
        cnt_object++;
        break;
    }

    size_t cnt_full = calc_prot_buf_obj_count(cnt_object, cnt_scene);
    size_t cnt_max = renderer->get_max_object_count();

    if (cnt_full > cnt_max) {
        error = std::format("Too many nodes: creating the node will require the node buffer size {} but the maximum "
                            "node buffer size is {}",
                            cnt_full, cnt_max);
        return false;
    }

    /* only need to check against MR_MAX_SCENE_DEPTH when adding NodeType::SCENE */
    if (data->node_type == obj::NodeType::SCENE) {
        size_t new_scene_depth = data->parent.exists() ? data->parent.get_depth() + 1 : 1;

        if (new_scene_depth > MR_MAX_SCENE_DEPTH) {
            error = std::format("Node depth limit exceeded: the depth of the new node would be {} but the maximum "
                                "supported depth is {}",
                                new_scene_depth, MR_MAX_SCENE_DEPTH);
            return false;
        }
    }

    return true;
}

static Status handle_node_create(ui::EventDataNodeCreate *data) {
    obj::ShapeId default_shape_id;

    if (data->node_type == obj::NodeType::OBJECT) {
        default_shape_id = obj::get_shape_registry().get_default_shape();

        if (default_shape_id == obj::SHAPE_ID_NULL) {
            MR_LOG_ERROR("Default shape is not set!");
            return Status::ERROR;
        }
    }

    if (!data->parent.exists()) {
        MR_LOG_ERROR("Cannot create node: parent (" MR_OBJ_FS_NODE_ID ") does not exist", data->parent.node_id);
        return Status::ERROR;
    }

    if (data->prev_child.exists() && data->prev_child.get_parent() != data->parent) {
        MR_LOG_ERROR("Cannot create node: prev_child (" MR_OBJ_FS_NODE_ID
                     ") is not a child of parent (" MR_OBJ_FS_NODE_ID ") does not exist",
                     data->prev_child.node_id, data->parent.node_id);
        return Status::ERROR;
    }

    if (!check_can_create_node(data, data->out_error)) {
        MR_LOG_DEBUG("Cannot create node: %s", data->out_error.c_str());
        return Status::ERROR;
    }

    obj::NodeId node_id = obj::create_node(data->node_type, std::string(data->node_name));
    obj::NodeRef node(node_id);
    node->op = obj::NodeOperation::UNION; /* union by default */
    node->set_transform(math::UniformTransform());

    if (data->node_type == obj::NodeType::OBJECT) {
        const obj::Shape &shape = obj::get_shape_registry().get_shape(default_shape_id);
        node->data.object.shape_id = default_shape_id;
        node->data.object.color = glm::vec4(1.0f, 1.0f, 1.0f, 1.0f); /* white by default */
        node->data.object.attr0 = shape.data.attr0_default;
    }

    data->parent.add_child(node, data->prev_child);

    /* no need to bump_revision() */

    data->out_new_node = node;

    MR_LOG_DEBUG("Created node:\n"
                 "node_id = " MR_OBJ_FS_NODE_ID "\n"
                 "type = %s\n",
                 node_id, (data->node_type == obj::NodeType::OBJECT ? "Object" : "Scene"));

    return Status::OK;
}

static Status handle_node_delete(ui::EventDataNodeDelete *data) {
    if (!data->node.exists()) {
        MR_LOG_ERROR("Node to delete does not exist: (node_id = " MR_OBJ_FS_NODE_ID ")", data->node.node_id);
        return Status::ERROR;
    }

    obj::delete_node(data->node.node_id);

    MR_LOG_DEBUG("Deleted node (node_id = " MR_OBJ_FS_NODE_ID ")", data->node.node_id);

    return Status::OK;
}

static Status handle_node_update(ui::EventDataNodeUpdate *data) {
    if (!data->node.exists()) {
        MR_LOG_ERROR("Node to update does not exist: (node_id = " MR_OBJ_FS_NODE_ID ")", data->node.node_id);
        return Status::ERROR;
    }

    if (data->upd_flags & ui::EventDataNodeUpdate::FLAG_NAME)
        data->node->name = data->name;
    if (data->upd_flags & ui::EventDataNodeUpdate::FLAG_TRANSFORM)
        data->node->set_transform(data->transform);
    if (data->upd_flags & ui::EventDataNodeUpdate::FLAG_OP)
        data->node->op = data->op;
    if (data->upd_flags & ui::EventDataNodeUpdate::FLAG_OP_FACTOR)
        data->node->op_factor = data->op_factor;
    if (data->upd_flags & ui::EventDataNodeUpdate::FLAG_SHAPE_ID && data->node->type == obj::NodeType::OBJECT)
        data->node->data.object.shape_id = data->shape_id;
    if (data->upd_flags & ui::EventDataNodeUpdate::FLAG_COLOR && data->node->type == obj::NodeType::OBJECT)
        data->node->data.object.color = data->color;
    if (data->upd_flags & ui::EventDataNodeUpdate::FLAG_ATTR0 && data->node->type == obj::NodeType::OBJECT)
        data->node->data.object.attr0 = data->attr0;

    data->node.bump_revision();

    /* too noisy for DEBUG log level */
    MR_LOG_TRACE("Updated node (node_id = " MR_OBJ_FS_NODE_ID ")", data->node.node_id);

    return Status::OK;
}

static bool check_can_reparent_node(ui::EventDataNodeReparent *data, std::string &error) {
    /* only depth must be checked as object/scene count does not change */
    size_t max_new_scene_depth = data->parent.get_depth() + data->node.get_subtree_scene_depth();

    if (max_new_scene_depth > MR_MAX_SCENE_DEPTH) {
        error = std::format(
            "Node depth limit exceeded: the maximum scene depth after reparenting the node would be {} but the maximum "
            "supported depth is {}",
            max_new_scene_depth, MR_MAX_SCENE_DEPTH);
        return false;
    }

    return true;
}

static Status handle_node_reparent(ui::EventDataNodeReparent *data) {
    if (!data->node.exists()) {
        MR_LOG_ERROR("Node to reparent does not exist: (" MR_OBJ_FS_NODE_ID ")", data->node.node_id);
        return Status::ERROR;
    }

    if (!data->parent.exists()) {
        MR_LOG_ERROR("Cannot reparent node (" MR_OBJ_FS_NODE_ID "): parent (" MR_OBJ_FS_NODE_ID ") does not exist",
                     data->node.node_id, data->parent.node_id);
        return Status::ERROR;
    }

    if (data->prev_child.exists() && data->prev_child.get_parent() != data->parent) {
        MR_LOG_ERROR("Cannot reparent node (" MR_OBJ_FS_NODE_ID "): prev_child (" MR_OBJ_FS_NODE_ID
                     ") is not a child of parent (" MR_OBJ_FS_NODE_ID ") does not exist",
                     data->node.node_id, data->prev_child.node_id, data->parent.node_id);
        return Status::ERROR;
    }

    if (data->parent.is_descendant_of_incl(data->node)) {
        MR_LOG_ERROR("Cannot reparent node: " MR_OBJ_FS_NODE_ID " is a descendant of " MR_OBJ_FS_NODE_ID,
                     data->node.node_id, data->parent.node_id);
        return Status::ERROR;
    }

    if (data->prev_child == data->node) {
        MR_LOG_ERROR("Cannot reparent node (" MR_OBJ_FS_NODE_ID ") prev_child is the same as node (" MR_OBJ_FS_NODE_ID
                     ")",
                     data->node.node_id, data->node.node_id);
        return Status::ERROR;
    }

    if (!check_can_reparent_node(data, data->out_error)) {
        MR_LOG_DEBUG("Cannot reparent node: %s", data->out_error.c_str());
        return Status::ERROR;
    }

    data->node.orphan();
    data->parent.add_child(data->node, data->prev_child);

    /* no need to bump_revision() */

    MR_LOG_DEBUG("Reparanted node (node_id = " MR_OBJ_FS_NODE_ID ")", data->node.node_id);

    return Status::OK;
}

static Status handle_viewport_render(ui::EventDataViewportRender *data) {
    const glm::vec4 &bg_color = settings::project::get().bg_color;

    data->out_viewport_texture = NULL;

    if (renderer->get_status() != render::RendererStatus::OK) {
        data->out_error = renderer->get_error();
        return Status::ERROR;
    }

    renderer->flush_objects();
    if (renderer->set_render_texture_resolution(data->viewport_width, data->viewport_height) != Status::OK) {
        data->out_error = "Failed to set render texture resolution";
        return Status::ERROR;
    }

    renderer->set_camera(data->camera_view, data->camera_fovy);
    renderer->set_bg_color(bg_color);

    renderer->render();
    data->out_viewport_texture = &renderer->get_render_texture();

    return Status::OK;
}

/* depends on rendering data being set during handle_viewport_render */
static Status handle_viewport_select_node(ui::EventDataViewportSelectNode *data) {
    data->out_node = renderer->select_node(data->p);
    return Status::OK;
}

static Status handle_project_save(ui::EventDataProjectSave *data) {
    if (data->path.empty()) {
        return project::get().save(data->out_error);
    } else {
        return project::get().save_as(data->path, data->out_error);
    }
}

static Status handle_project_load(ui::EventDataProjectLoad *data) {
    Status ret = project::get().load(data->path, data->out_error);
    renderer->reload_shaders();
    return ret;
}

static Status handle_project_new() {
    project::get().clear();
    renderer->reload_shaders();
    return Status::OK;
}

static Status handle_shapes_reload(ui::EventDataProjectReload *data) {
    Status ret = project::get().reload(data->out_error);
    renderer->reload_shaders();
    return ret;
}

static Status handle_render_image(ui::EventDataRenderImage *data) {
    const glm::ivec2 &resolution = settings::project::get().resolution;
    const glm::vec4 &bg_color = settings::project::get().bg_color;

    /* TODO: add selecting camera settings for rendering */
    /* for now relying on camera settings being already set by handle_viewport_render */
    RenderTexture texture = LoadRenderTexture(resolution.x, resolution.y);

    if (!IsRenderTextureValid(texture)) {
        data->out_error = "Failed to load render texture";
        return Status::ERROR;
    }

    renderer->set_bg_color(bg_color);
    renderer->render_to_texture(texture);

    Image image = LoadImageFromTexture(texture.texture);

    UnloadRenderTexture(texture);

    if (!IsImageValid(image)) {
        data->out_error = "Failed to load image";
        return Status::ERROR;
    }

    ImageFlipVertical(&image);
    bool ok = ExportImage(image, data->path.c_str());

    UnloadImage(image);

    if (ok) {
        return Status::OK;
    } else {
        data->out_error = "Failed to render image";
        return Status::ERROR;
    }
}

static Status handle_project_settings_update(ui::EventDataProjectSettingsUpdate *data) {
    settings::project::set(data->settings);
    return Status::OK;
}

static Status handle_ub_commit() {
    undo::get().commit();
    return Status::OK;
}

static Status handle_ub_undo() {
    return undo::get().undo();
}

static Status handle_ub_redo() {
    return undo::get().redo();
}

void init(render::Renderer *_renderer) {
    renderer = _renderer;
}

Status event_handler_cb(ui::EventType type, void *data) {
    if (is_event_type_logged(type))
        MR_LOG_TRACE("Handling event: %s", event_type_to_str(type));

    Status ret;

    switch (type) {
    case ui::EventType::NODE_CREATE:
        ret = handle_node_create((ui::EventDataNodeCreate *)data);
        goto out;
    case ui::EventType::NODE_DELETE:
        ret = handle_node_delete((ui::EventDataNodeDelete *)data);
        goto out;
    case ui::EventType::NODE_UPDATE:
        ret = handle_node_update((ui::EventDataNodeUpdate *)data);
        goto out;
    case ui::EventType::NODE_REPARENT:
        ret = handle_node_reparent((ui::EventDataNodeReparent *)data);
        goto out;
    case ui::EventType::VIEWPORT_RENDER:
        ret = handle_viewport_render((ui::EventDataViewportRender *)data);
        goto out;
    case ui::EventType::VIEWPORT_SELECT_NODE:
        ret = handle_viewport_select_node((ui::EventDataViewportSelectNode *)data);
        goto out;
    case ui::EventType::PROJECT_SAVE:
        ret = handle_project_save((ui::EventDataProjectSave *)data);
        goto out;
    case ui::EventType::PROJECT_LOAD:
        ret = handle_project_load((ui::EventDataProjectLoad *)data);
        goto out;
    case ui::EventType::PROJECT_NEW:
        ret = handle_project_new();
        goto out;
    case ui::EventType::PROJECT_RELOAD:
        ret = handle_shapes_reload((ui::EventDataProjectReload *)data);
        goto out;
    case ui::EventType::RENDER_IMAGE:
        ret = handle_render_image((ui::EventDataRenderImage *)data);
        goto out;
    case ui::EventType::PROJECT_SETTINGS_UPDATE:
        ret = handle_project_settings_update((ui::EventDataProjectSettingsUpdate *)data);
        goto out;
    case ui::EventType::UB_COMMIT:
        ret = handle_ub_commit();
        goto out;
    case ui::EventType::UB_UNDO:
        ret = handle_ub_undo();
        goto out;
    case ui::EventType::UB_REDO:
        ret = handle_ub_redo();
        goto out;
    }

    MR_LOG_ERROR("Unknown event type: %d", (int)type);
    return Status::ERROR;
out:
    if (is_event_type_project_dirty(type)) {
        project::get().mark_dirty();
    }

    return ret;
}

} // namespace mr::ui_handlers
