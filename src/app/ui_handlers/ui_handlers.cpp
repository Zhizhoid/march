#include "ui_handlers.hpp"

#include <mrlogs.hpp>
#include <mrobj.hpp>
#include <mrproject.hpp>
#include <mrrender.hpp>
#include <mrsettings.hpp>
#include <mrui.hpp>
#include <mrundo.hpp>
#include <raylib.h>

namespace mr::ui_handlers {

static render::Renderer *renderer = NULL;

// clang-format off
/*  X(  event_type,                 is_dirty,   is_logged   ) */
#define DATA                                                    \
    X(  NODE_CREATE,                true,       true        )   \
    X(  NODE_DELETE,                true,       true        )   \
    X(  NODE_UPDATE,                true,       true        )   \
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

static void handle_node_create(ui::EventDataNodeCreate *data) {
    obj::ShapeId default_shape_id;

    if (data->node_type == obj::NodeType::OBJECT) {
        default_shape_id = obj::get_shape_registry().get_default_shape();

        if (default_shape_id == obj::SHAPE_ID_NULL) {
            MR_LOG_ERROR("Default shape is not set!");
            return;
        }
    }

    obj::NodeId node_id = obj::create_node(data->node_type, data->node_name);
    obj::NodeRef node(node_id);
    node->op = obj::NodeOperation::UNION; /* union by default */
    node->set_transform(math::UniformTransform());

    if (data->node_type == obj::NodeType::OBJECT) {
        const obj::Shape &shape = obj::get_shape_registry().get_shape(default_shape_id);
        node->data.object.shape_id = default_shape_id;
        node->data.object.attr0 = shape.data.attr0_default;
    }

    obj::add_child(data->parent_id, node_id, data->prev_child_id);

    /* no need to bump_revision() */

    data->out_new_node_id = node_id;

    MR_LOG_DEBUG("Created node:\n"
                 "node_id = " MR_OBJ_FS_NODE_ID "\n"
                 "type = %s\n",
                 node_id, (data->node_type == obj::NodeType::OBJECT ? "Object" : "Scene"));
}

static void handle_node_delete(ui::EventDataNodeDelete *data) {
    if (!obj::node_exists(data->node_id)) {
        MR_LOG_DEBUG("Node to delete does not exist: (node_id = " MR_OBJ_FS_NODE_ID ")", data->node_id);
        return;
    }

    obj::delete_node(data->node_id);

    MR_LOG_DEBUG("Deleted node (node_id = " MR_OBJ_FS_NODE_ID ")", data->node_id);
}

static void handle_node_update(ui::EventDataNodeUpdate *data) {
    if (!obj::node_exists(data->node_id)) {
        MR_LOG_DEBUG("Node to update does not exist: (node_id = " MR_OBJ_FS_NODE_ID ")", data->node_id);
        return;
    }

    obj::NodeRef node(data->node_id);

    if (data->upd_flags & ui::EventDataNodeUpdate::FLAG_NAME)
        node->name = data->name;
    if (data->upd_flags & ui::EventDataNodeUpdate::FLAG_TRANSFORM)
        node->set_transform(data->transform);
    if (data->upd_flags & ui::EventDataNodeUpdate::FLAG_OP)
        node->op = data->op;
    if (data->upd_flags & ui::EventDataNodeUpdate::FLAG_OP_FACTOR)
        node->op_factor = data->op_factor;
    if (data->upd_flags & ui::EventDataNodeUpdate::FLAG_SHAPE_ID && node->type == obj::NodeType::OBJECT)
        node->data.object.shape_id = data->shape_id;
    if (data->upd_flags & ui::EventDataNodeUpdate::FLAG_ATTR0 && node->type == obj::NodeType::OBJECT)
        node->data.object.attr0 = data->attr0;

    node.bump_revision();

    /* too noisy for DEBUG log level */
    MR_LOG_TRACE("Updated node (node_id = " MR_OBJ_FS_NODE_ID ")", data->node_id);
}

static void handle_viewport_render(ui::EventDataViewportRender *data) {
    if (renderer->get_status() != render::RendererStatus::OK) {
        data->out_viewport_texture = NULL;
        data->out_error = renderer->get_error();
        return;
    }

    renderer->flush_objects();
    renderer->set_render_texture_resolution(data->viewport_width, data->viewport_height);
    renderer->set_camera(data->camera_view, data->camera_fovy);

    renderer->render();
    data->out_viewport_texture = &renderer->get_render_texture();
}

/* depends on rendering data being set during handle_viewport_render */
static void handle_viewport_select_node(ui::EventDataViewportSelectNode *data) {
    data->out_node = renderer->select_node(data->p);
}

static void handle_project_save(ui::EventDataProjectSave *data) {
    if (data->path.empty()) {
        data->out_status = project::get().save(data->out_error);
    } else {
        data->out_status = project::get().save_as(data->path, data->out_error);
    }
}

static void handle_project_load(ui::EventDataProjectLoad *data) {
    data->out_status = project::get().load(data->path, data->out_error);
    renderer->reload_shaders();
}

static void handle_project_new() {
    project::get().clear();
    renderer->reload_shaders();
}

static void handle_shapes_reload(ui::EventDataProjectReload *data) {
    data->out_status = project::get().reload(data->out_error);
    renderer->reload_shaders();
}

static void handle_render_image(ui::EventDataRenderImage *data) {
    const glm::ivec2 &resolution = settings::project::get().resolution;
    /* TODO: add selecting camera settings for rendering */
    RenderTexture texture = LoadRenderTexture(resolution.x, resolution.y);

    renderer->render_to_texture(texture);
    Image image = LoadImageFromTexture(texture.texture);

    UnloadRenderTexture(texture);

    ImageFlipVertical(&image);
    bool ret = ExportImage(image, data->path.c_str());

    UnloadImage(image);

    if (ret) {
        data->out_status = Status::OK;
    } else {
        data->out_status = Status::ERROR;
        data->out_error = "Failed to render image";
    }
}

static void handle_project_settings_update(ui::EventDataProjectSettingsUpdate *data) {
    settings::project::set(data->settings);
}

static void handle_ub_commit() {
    undo::get().commit();
}

static void handle_ub_undo() {
    undo::get().undo();
}

static void handle_ub_redo() {
    undo::get().redo();
}

void init(render::Renderer *_renderer) {
    renderer = _renderer;
}

void event_handler_cb(ui::EventType type, void *data) {
    if (is_event_type_logged(type))
        MR_LOG_TRACE("Handling event: %s", event_type_to_str(type));

    switch (type) {
    case ui::EventType::NODE_CREATE:
        handle_node_create((ui::EventDataNodeCreate *)data);
        goto out;
    case ui::EventType::NODE_DELETE:
        handle_node_delete((ui::EventDataNodeDelete *)data);
        goto out;
    case ui::EventType::NODE_UPDATE:
        handle_node_update((ui::EventDataNodeUpdate *)data);
        goto out;
    case ui::EventType::VIEWPORT_RENDER:
        handle_viewport_render((ui::EventDataViewportRender *)data);
        goto out;
    case ui::EventType::VIEWPORT_SELECT_NODE:
        handle_viewport_select_node((ui::EventDataViewportSelectNode *)data);
        goto out;
    case ui::EventType::PROJECT_SAVE:
        handle_project_save((ui::EventDataProjectSave *)data);
        goto out;
    case ui::EventType::PROJECT_LOAD:
        handle_project_load((ui::EventDataProjectLoad *)data);
        goto out;
    case ui::EventType::PROJECT_NEW:
        handle_project_new();
        goto out;
    case ui::EventType::PROJECT_RELOAD:
        handle_shapes_reload((ui::EventDataProjectReload *)data);
        goto out;
    case ui::EventType::RENDER_IMAGE:
        handle_render_image((ui::EventDataRenderImage *)data);
        goto out;
    case ui::EventType::PROJECT_SETTINGS_UPDATE:
        handle_project_settings_update((ui::EventDataProjectSettingsUpdate *)data);
        goto out;
    case ui::EventType::UB_COMMIT:
        handle_ub_commit();
        goto out;
    case ui::EventType::UB_UNDO:
        handle_ub_undo();
        goto out;
    case ui::EventType::UB_REDO:
        handle_ub_redo();
        goto out;
    }

    MR_LOG_ERROR("Unknown event type: %d", (int)type);
    return;
out:
    if (is_event_type_project_dirty(type)) {
        project::get().mark_dirty();
    }
}

} // namespace mr::ui_handlers
