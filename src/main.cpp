#include <mrcommon.hpp>
#include <mrdiag.hpp>
#include <mrlogs.hpp>
#include <mrmath.hpp>
#include <mrobj.hpp>
#include <mrproject.hpp>
#include <mrrender.hpp>
#include <mrui.hpp>

#include <cassert>
#include <raylib.h>
#include <rlgl.h>

#include <glm/glm.hpp>

using namespace mr;

constexpr int MR_INITIAL_SCREEN_W = 800;
constexpr int MR_INITIAL_SCREEN_H = 450;
constexpr int MR_MAX_OBJECTS = 256;

/* TODO: add anti-aliasing */
/* TODO: add tests */

static render::Renderer renderer;

static void raylib_trace_log_func(int msgType, const char *text, va_list args) {
    logs::Level level;
    const char *tag = "UNKNOWN_MESSAGE_TYPE";

    switch (msgType) {
    case LOG_TRACE:
        tag = "TRACE";
        level = logs::Level::TRACE;
        break;
    case LOG_DEBUG:
        tag = "DEBUG";
        level = logs::Level::TRACE;
        break;
    case LOG_INFO:
        tag = "INFO";
        level = logs::Level::TRACE;
        break;
    case LOG_WARNING:
        tag = "WARNING";
        level = logs::Level::WARNING;
        break;
    case LOG_ERROR:
        tag = "ERROR";
        level = logs::Level::ERROR;
        break;
    case LOG_FATAL:
        tag = "FATAL";
        level = logs::Level::ERROR;
        break;
    }

    std::string format_str = std::string("[raylib] [") + tag + "] " + text;

    logs::vlog(level, format_str.c_str(), args);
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

    data->out_new_node_id = node_id;

    MR_LOG_DEBUG("Created node:\n"
                 "node_id = " MR_OBJ_FS_NODE_ID "\n"
                 "type = %s\n",
                 node_id, (data->node_type == obj::NodeType::OBJECT ? "Object" : "Scene"));
}

static void handle_node_delete(ui::EventDataNodeDelete *data) {
    assert(obj::node_exists(data->node_id));

    obj::delete_node(data->node_id);

    MR_LOG_DEBUG("Deleted node (node_id = " MR_OBJ_FS_NODE_ID ")", data->node_id);
}

static void handle_node_update(ui::EventDataNodeUpdate *data) {
    assert(obj::node_exists(data->node_id));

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

    /* too noisy for DEBUG log level */
    MR_LOG_TRACE("Updated node (node_id = " MR_OBJ_FS_NODE_ID ")", data->node_id);
}

static void handle_viewport_render(ui::EventDataViewportRender *data) {
    if (renderer.get_status() != render::RendererStatus::OK) {
        data->out_viewport_texture = NULL;
        data->out_error = renderer.get_error();
        return;
    }

    renderer.flush_objects();
    renderer.set_render_texture_resolution(data->viewport_width, data->viewport_height);
    renderer.set_camera(data->camera_view, data->camera_fovy);

    renderer.render();
    data->out_viewport_texture = &renderer.get_render_texture();
}

/* depends on rendering data being set during handle_viewport_render */
static void handle_viewport_select_node(ui::EventDataViewportSelectNode *data) {
    data->out_node = renderer.select_node(data->p);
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
    renderer.reload_shaders();
}

static void handle_project_new() {
    project::get().clear();
    renderer.reload_shaders();
}

static void handle_shapes_reload(ui::EventDataProjectReload *data) {
    data->out_status = project::get().reload(data->out_error);
    renderer.reload_shaders();
}

static void event_handler_cb(ui::EventType type, void *data) {
    switch (type) {
    case ui::EventType::NODE_CREATE:
        handle_node_create((ui::EventDataNodeCreate *)data);
        break;
    case ui::EventType::NODE_DELETE:
        handle_node_delete((ui::EventDataNodeDelete *)data);
        break;
    case ui::EventType::NODE_UPDATE:
        handle_node_update((ui::EventDataNodeUpdate *)data);
        break;
    case ui::EventType::VIEWPORT_RENDER:
        handle_viewport_render((ui::EventDataViewportRender *)data);
        break;
    case ui::EventType::VIEWPORT_SELECT_NODE:
        handle_viewport_select_node((ui::EventDataViewportSelectNode *)data);
        break;
    case ui::EventType::PROJECT_SAVE:
        handle_project_save((ui::EventDataProjectSave *)data);
        break;
    case ui::EventType::PROJECT_LOAD:
        handle_project_load((ui::EventDataProjectLoad *)data);
        break;
    case ui::EventType::PROJECT_NEW:
        handle_project_new();
        break;
    case ui::EventType::PROJECT_RELOAD:
        handle_shapes_reload((ui::EventDataProjectReload *)data);
        break;

    default:
        MR_LOG_ERROR("Unknown event type: %d", (int)type);
        break;
    }
}

static bool target_fps_settings_changed = true;
static ui::TargetFPSMode cur_target_fps_mode = ui::TargetFPSMode::AUTO;
static int cur_target_fps = 0;
static int last_set_target_fps = -1;

static void set_target_fps(int fps) {
    SetTargetFPS(fps);
    diag::set_target_fps(fps);
    last_set_target_fps = fps;
}

static void update_target_fps() {
    if (!(target_fps_settings_changed || cur_target_fps_mode == ui::TargetFPSMode::AUTO))
        return;

    int fps;

    switch (cur_target_fps_mode) {
    case ui::TargetFPSMode::AUTO:
        fps = GetMonitorRefreshRate(GetCurrentMonitor());
        break;
    case ui::TargetFPSMode::UNCAPPED:
        fps = 0;
        break;
    case ui::TargetFPSMode::CUSTOM:
        fps = cur_target_fps;
        break;
    }

    /* always set if settings changed */
    if (target_fps_settings_changed) {
        MR_LOG_DEBUG("Setting target FPS (%d -> %d) because settings changed", last_set_target_fps, fps);
        set_target_fps(fps);
        target_fps_settings_changed = false;
        return;
    }

    assert(cur_target_fps_mode == ui::TargetFPSMode::AUTO);

    if (fps != last_set_target_fps) {
        MR_LOG_DEBUG("Setting target FPS (%d -> %d) because monitor refrech rate changed", last_set_target_fps, fps);
        set_target_fps(fps);
    }
}

static void apply_settings(ui::EditorSettings *settings) {
    logs::set_level_threshold(ui::get_state()->from.settings.log_level_threshold);

    target_fps_settings_changed =
        cur_target_fps_mode != settings->target_fps_mode ||
        (cur_target_fps_mode == ui::TargetFPSMode::CUSTOM && cur_target_fps != settings->target_fps);

    if (target_fps_settings_changed) {
        cur_target_fps_mode = settings->target_fps_mode;
        cur_target_fps = settings->target_fps;
    }
}

static void init_window() {
    SetTraceLogCallback(raylib_trace_log_func);
    SetConfigFlags(FLAG_WINDOW_RESIZABLE); /* TODO: fix rendering while resizing */

    /* TODO: show whether project is saved (or modified) in the window title */
    InitWindow(MR_INITIAL_SCREEN_W, MR_INITIAL_SCREEN_H, "March!");

    update_target_fps();
    SetExitKey(KEY_NULL);
}

static void deinit_window() {
    CloseWindow();
}

/* FIXME: placeholder */
static void register_builtin_shapes() {
    auto &reg = obj::get_shape_registry();

    obj::ShapeData data{
        .key = "builtin_rounded_box",
        .visible_name = "Rounded box",
        .code = "float sdf_impl_rounded_box(vec3 p, vec3 b, float r) {\n"
                "    vec3 q = abs(p) - b + r;\n"
                "    return length(max(q, 0.0)) + min(max(q.x, max(q.y, q.z)), 0.0) - r;\n"
                "}\n"
                "\n"
                "float builtin_rounded_box(vec3 p, vec4 attr0) {\n"
                "    return sdf_impl_rounded_box(p, attr0.xyz, attr0.w);\n"
                "}\n",
        .attr0_default = glm::vec4(1, 1, 1, 0),
    };

    std::string dummy_error;
    obj::ShapeId shape_id = reg.add_shape(data, dummy_error);
    reg.set_default_shape(shape_id);
}

int main() {
    MR_LOG_INFO("Starting March! v%s", MARCH_VERSION_STR);

    init_window();

    obj::init();

    /* FIXME: placeholder */
    register_builtin_shapes();

    ui::init();
    renderer.init(MR_MAX_OBJECTS);
    ui::get_state()->to.event_handler_cb = event_handler_cb;

    while (!WindowShouldClose()) {
        BeginDrawing();
        ClearBackground(WHITE);
        ui::draw_ui();
        EndDrawing();

        apply_settings(&ui::get_state()->from.settings);
        update_target_fps();
        diag::update_fps(GetFPS(), GetFrameTime());

        if (!ui::get_state()->from.open)
            break;
    }

    ui::deinit();
    obj::deinit();

    renderer.deinit();

    deinit_window();

    MR_LOG_INFO("March! v%s stopped successfully", MARCH_VERSION_STR);

    return 0;
}
