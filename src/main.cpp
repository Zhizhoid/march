#include <cstdint>
#include <filesystem>
#include <string_view>

#include <mrcommon.hpp>
#include <mrdiag.hpp>
#include <mrlogs.hpp>
#include <mrmath.hpp>
#include <mrobj.hpp>
#include <mrprot.hpp>
#include <mrui.hpp>

#include <raylib.h>
#include <rlgl.h>

#include <glm/glm.hpp>

using namespace glm;
using namespace mr;

constexpr int MR_INITIAL_SCREEN_W = 800;
constexpr int MR_INITIAL_SCREEN_H = 450;
constexpr int MR_TARGET_FPS = 180;
constexpr int MR_MAX_OBJECTS = 256;

static_assert(sizeof(float) == sizeof(uint32_t), "Expected float to be 32 bits");

/* TODO: add anti-aliasing */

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

    std::string format_str = std::string("[raylib] [") + tag + "]" + text;

    logs::vlog(level, format_str.c_str(), args);
}

/**
 * @brief Resolves a resource path relative to the executable location to an UTF-8 encoded absolute path.
 *
 * @param resource_path
 * @return std::string
 */
static std::string resolve_resource_path(std::string_view resource_path) {
    static thread_local std::filesystem::path exec_path = GetApplicationDirectory();

    auto abs_path_u8 = (exec_path / resource_path).u8string();
    return std::string(reinterpret_cast<const char *>(abs_path_u8.data()));
}

Shader shader;
int u_object_count_loc;
int u_resolution_loc;
int u_camera_view_inv_loc;
int u_camera_fovy_loc;
int u_bg_color_loc;
unsigned int ssbo_objects;
RenderTexture2D texture_viewport = {}; /* let texture_viewport.id be 0 initially */

prot::ObjectData objects[MR_MAX_OBJECTS];
size_t obj_cnt;

static void flush_objects() {
    std::string error;
    if (prot::compile(objects, MR_MAX_OBJECTS, obj_cnt, error) == Status::OK) {
        rlUpdateShaderBuffer(ssbo_objects, objects, sizeof(prot::ObjectData) * obj_cnt, 0);
        SetShaderValue(shader, u_object_count_loc, &obj_cnt, SHADER_UNIFORM_INT);
    } else {
        MR_LOG_ERROR("Failed to compile scene: %s", error.c_str());
    }
}

/* TODO: maybe add an option to render in half resolution when something is moving or windows is being resized */
/* TODO: maybe add an option to only reload the texture if user finished resizing the window */
static void update_viewport_resolution(int w, int h) {
    if (w <= 0 || h <= 0)
        return;

    if (texture_viewport.id != 0 && w == texture_viewport.texture.width && h == texture_viewport.texture.height)
        return;

    if (texture_viewport.id != 0)
        UnloadRenderTexture(texture_viewport);

    texture_viewport = LoadRenderTexture(w, h);

    vec2 resolution = vec2(w, h);
    SetShaderValue(shader, u_resolution_loc, &resolution, SHADER_UNIFORM_VEC2);
}

static Matrix mat4_to_raylib_matrix(const mat4 &m) {
    mat4 m_tr = glm::transpose(m);
    return *(Matrix *)&m_tr;
}

static void set_camera(const mat4 &view, float fovy) {
    mat4 view_inv = glm::inverse(view);
    Matrix m = mat4_to_raylib_matrix(view_inv);
    SetShaderValueMatrix(shader, u_camera_view_inv_loc, m);
    SetShaderValue(shader, u_camera_fovy_loc, &fovy, SHADER_UNIFORM_FLOAT);
}

static void handle_viewport_render(ui::EventDataViewportRender *data) {
    flush_objects();
    update_viewport_resolution(data->viewport_width, data->viewport_height);
    set_camera(data->camera_view, data->camera_fovy);

    BeginTextureMode(texture_viewport);

    BeginShaderMode(shader);
    ClearBackground(WHITE);
    rlBindShaderBuffer(ssbo_objects, MR_SSBO_INDEX_OBJECTS);
    DrawRectangle(0, 0, texture_viewport.texture.width, texture_viewport.texture.height, WHITE);
    EndShaderMode();

    EndTextureMode();

    data->out_viewport_texture = &texture_viewport;
}

static void handle_node_create(ui::EventDataNodeCreate *data) {
    obj::NodeId node_id = obj::create_node(data->node_type, data->node_name);
    obj::NodeRef node(node_id);
    node->op = obj::NodeOperation::UNION; /* union by default */
    node->set_transform(math::UniformTransform());

    if (data->node_type == obj::NodeType::OBJECT) {
        node->data.object.attr0 = glm::vec4(1, 1, 1, 0); /* FIXME: placeholder */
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

    MR_LOG_DEBUG("Updated node (node_id = " MR_OBJ_FS_NODE_ID ")", data->node_id);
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

    default:
        MR_LOG_ERROR("Unknown event type: %d", (int)type);
        break;
    }
}

int main() {
    MR_LOG_INFO("Starting March! v%s", MARCH_VERSION);

    SetTraceLogCallback(raylib_trace_log_func);

    SetConfigFlags(FLAG_WINDOW_RESIZABLE); /* TODO: fix rendering while resizing */
    InitWindow(MR_INITIAL_SCREEN_W, MR_INITIAL_SCREEN_H, "March!");
    SetTargetFPS(MR_TARGET_FPS);
    SetExitKey(KEY_NULL);

    obj::init();
    ui::init();
    diag::init(MR_TARGET_FPS);

    shader = LoadShader(NULL, resolve_resource_path("res/shaders/raymarch.glsl").data());

    u_object_count_loc = GetShaderLocation(shader, "u_object_count");
    u_resolution_loc = GetShaderLocation(shader, "u_resolution");
    u_camera_view_inv_loc = GetShaderLocation(shader, "u_camera_view_inv");
    u_camera_fovy_loc = GetShaderLocation(shader, "u_camera_fovy");
    u_bg_color_loc = GetShaderLocation(shader, "u_bg_color");

    ssbo_objects = rlLoadShaderBuffer(sizeof(objects), objects, RL_DYNAMIC_DRAW);

    vec4 bg_color = vec4(0.125, 0.125, 0.175, 1);
    SetShaderValue(shader, u_bg_color_loc, &bg_color, SHADER_UNIFORM_VEC4);

    ui::get_state()->to.event_handler_cb = event_handler_cb;

    while (!WindowShouldClose()) {
        BeginDrawing();
        ClearBackground(WHITE);
        ui::draw_ui();
        EndDrawing();

        logs::set_level_threshold(ui::get_state()->from.log_level_threshold);
        diag::update_fps(GetFPS(), GetFrameTime());

        if (!ui::get_state()->from.open)
            break;
    }

    ui::deinit();
    obj::deinit();

    if (texture_viewport.id != 0)
        UnloadRenderTexture(texture_viewport);

    rlUnloadShaderBuffer(ssbo_objects);
    UnloadShader(shader);
    CloseWindow();

    MR_LOG_INFO("March! v%s stopped successfully", MARCH_VERSION);

    return 0;
}
