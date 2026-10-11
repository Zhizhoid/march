#include <chrono>
#include <cstdint>
#include <filesystem>
#include <random>
#include <string_view>

#include <mrcommon.hpp>
#include <mrdiag.hpp>
#include <mrlogs.hpp>

#include <raylib.h>
#include <rlgl.h>

#include <glm/glm.hpp>

#include <imgui.h>

#include <rlImGui.h>

using namespace glm;

constexpr int MR_INITIAL_SCREEN_W = 800;
constexpr int MR_INITIAL_SCREEN_H = 450;
constexpr int MR_TARGET_FPS = 180;
constexpr int MR_MAX_OBJECTS = 256;

/* SYNC WITH GLSL! */
#define MR_SSBO_INDEX_OBJECTS 0

/* SYNC WITH GLSL! */
#define MR_OBJECT_TYPE_SCENE_BEG 0
#define MR_OBJECT_TYPE_SCENE_END 1
#define MR_OBJECT_TYPE_SPHERE 2
#define MR_OBJECT_TYPE_ROUNDED_BOX 3

/* SYNC WITH GLSL! */
#define MR_OBJECT_OP_NONE 0
#define MR_OBJECT_OP_UNION 1
#define MR_OBJECT_OP_INTERSECT 2
#define MR_OBJECT_OP_SUBTRACT 3

/* SYNC WITH GLSL! */
#define MR_MAX_SCENE_DEPTH 64

static_assert(sizeof(float) == sizeof(uint32_t), "Expected float to be 32 bits");

void raylib_trace_log_func(int msgType, const char *text, va_list args) {
    logs::Level level = logs::Level::Error;

    switch (msgType) {
    case LOG_INFO:
        level = logs::Level::Info;
        break;
    case LOG_ERROR:
        level = logs::Level::Error;
        break;
    case LOG_WARNING:
        level = logs::Level::Warning;
        break;
    case LOG_DEBUG:
        level = logs::Level::Debug;
        break;
    }

    logs::vlog(level, (std::string("[raylib] ") + text).c_str(), args);
}

/**
 * @brief Resolves a resource path relative to the executable location to an UTF-8 encoded absolute path.
 *
 * @param resource_path
 * @return std::string
 */
std::string resolve_resource_path(std::string_view resource_path) {
    static thread_local std::filesystem::path exec_path = GetApplicationDirectory();

    auto abs_path_u8 = (exec_path / resource_path).u8string();
    return std::string(reinterpret_cast<const char *>(abs_path_u8.data()));
}

/* TODO: add smoothness parameter to object operation */

/* SYNC WITH GLSL! */
struct alignas(16) ObjectData {
    uint32_t type;
    uint32_t op;     /* operation */
    float op_factor; /* operation smoothing factor */
    char _pad0[4];   /* 4 byte padding */
    vec4 pos;        /* xyz - scene-local position, w - unused */
    vec4 attr0;      /* arbitrary data */
};

// clang-format off
ObjectData get_obj_data_sphere(uint32_t op, float op_factor, vec3 pos, float r) {
    return ObjectData{
        MR_OBJECT_TYPE_SPHERE,
        op,
        op_factor,
        {},
        vec4(pos, 0),
        vec4(r),
    };
}

/* rounded box with raduis r with dimensions (without rounded corners) equal to 2*b */
ObjectData get_obj_data_rounded_box(uint32_t op, float op_factor, vec3 pos, vec3 b, float r) {
    return ObjectData{
        MR_OBJECT_TYPE_ROUNDED_BOX,
        op,
        op_factor,
        {},
        vec4(pos, 0),
        vec4(b, r),
    };
}

ObjectData get_obj_data_scene_beg(uint32_t op, float op_factor, vec3 pos) {
    return ObjectData{
        MR_OBJECT_TYPE_SCENE_BEG,
        op,
        op_factor,
        {},
        vec4(pos, 0),
        {},
    };
}

ObjectData get_obj_data_scene_end(uint32_t op, float op_factor, vec3 pos) {
    return ObjectData{
        MR_OBJECT_TYPE_SCENE_END,
        op,
        op_factor,
        {},
        vec4(pos, 0),
        {},
    };
}
// clang-format on

Shader shader;
int u_object_count_loc;
int u_resolution_loc;
int u_bg_color_loc;
unsigned int ssbo_objects;

ObjectData objects[MR_MAX_OBJECTS];
int obj_cnt = 0;

/* TODO: add checking that scene depth has not been exceeded, probably on a higher level */
/* TODO: when used in a non-test context - handle the error */
Status add_object(ObjectData data) {
    if (obj_cnt >= MR_MAX_OBJECTS - 1) {
        return Status::ERROR;
    }

    objects[obj_cnt] = data;
    obj_cnt++;

    return Status::OK;
}

void clear_objects() {
    obj_cnt = 0;
}

void flush_objects() {
    /* may be optimized to update only the affected parts of the buffer, needs testing */
    rlUpdateShaderBuffer(ssbo_objects, objects, sizeof(ObjectData) * obj_cnt, 0);
    SetShaderValue(shader, u_object_count_loc, &obj_cnt, SHADER_UNIFORM_INT);
}

void test_add_objects(vec3 x) {
    std::mt19937 gen;
    auto test_rand_float = [&gen](float min, float max) {
        std::uniform_real_distribution<float> dis(min, max);
        return dis(gen);
    };

    for (int i = 0; i < 100; i++) {
        ObjectData data = get_obj_data_sphere( //
            MR_OBJECT_OP_UNION,                //
            0.05,                              //
            vec3(                              //
                test_rand_float(-5, 5),        //
                test_rand_float(-3, 3),        //
                test_rand_float(-20, -15)      //
                ),
            test_rand_float(0.5, 1));

        add_object(data);
    }

    add_object(get_obj_data_scene_beg(MR_OBJECT_OP_INTERSECT, 0.0, x));

    for (int i = 0; i < 50; i++) {
        ObjectData data = get_obj_data_rounded_box( //
            MR_OBJECT_OP_UNION,                     //
            0.0,                                    //
            vec3(                                   //
                test_rand_float(-5, 5),             //
                test_rand_float(-3, 3),             //
                test_rand_float(-20, -15)           //
                ),
            vec3(                      //
                test_rand_float(1, 2), //
                test_rand_float(1, 2), //
                test_rand_float(1, 2)  //
                ),
            test_rand_float(0, 1));

        add_object(data);
    }

    add_object(get_obj_data_scene_beg(MR_OBJECT_OP_INTERSECT, 0.0, -0.9f * x));

    for (int i = 0; i < 50; i++) {
        ObjectData data = get_obj_data_rounded_box( //
            MR_OBJECT_OP_UNION,                     //
            0.0,                                    //
            vec3(                                   //
                test_rand_float(-5, 5),             //
                test_rand_float(-3, 3),             //
                test_rand_float(-20, -15)           //
                ),
            vec3(                      //
                test_rand_float(2, 4), //
                test_rand_float(2, 4), //
                test_rand_float(2, 4)  //
                ),
            test_rand_float(0, 1));

        add_object(data);
    }

    add_object(get_obj_data_scene_end(MR_OBJECT_OP_INTERSECT, 0.0, -0.9f * x));

    add_object(get_obj_data_scene_end(MR_OBJECT_OP_INTERSECT, 0.0, x));
}

float test_get_time_since_start() {
    static auto beg = std::chrono::high_resolution_clock::now();
    auto now = std::chrono::high_resolution_clock::now();

    std::chrono::duration<double> a = (now - beg);

    return a.count();
}

int main() {
    logs::log(logs::Level::Info, "Starting March! v%s", MARCH_VERSION);

    SetTraceLogCallback(raylib_trace_log_func);

    SetConfigFlags(FLAG_WINDOW_RESIZABLE); /* TODO: fix rendering while resizing */
    InitWindow(MR_INITIAL_SCREEN_W, MR_INITIAL_SCREEN_H, "March!");
    SetTargetFPS(MR_TARGET_FPS);

    rlImGuiSetup(true);

    diag::init(MR_TARGET_FPS);

    shader = LoadShader(NULL, resolve_resource_path("res/shaders/raymarch.glsl").data());

    u_resolution_loc = GetShaderLocation(shader, "u_resolution");
    u_object_count_loc = GetShaderLocation(shader, "u_object_count");
    u_bg_color_loc = GetShaderLocation(shader, "u_bg_color");

    ssbo_objects = rlLoadShaderBuffer(sizeof(objects), objects, RL_DYNAMIC_DRAW);

    vec4 bg_color = vec4(0.125, 0.125, 0.175, 1);
    SetShaderValue(shader, u_bg_color_loc, &bg_color, SHADER_UNIFORM_VEC4);

    while (!WindowShouldClose()) {
        clear_objects();
        test_add_objects(vec3(                           //
            sin(test_get_time_since_start() * 2),        //
            sin(test_get_time_since_start() * 2 + 0.75), //
            sin(test_get_time_since_start() * 2 + 0.14)) //
        );
        flush_objects();

        vec2 resolution = vec2((float)GetScreenWidth(), (float)GetScreenHeight());
        SetShaderValue(shader, u_resolution_loc, &resolution, SHADER_UNIFORM_VEC2);

        BeginDrawing();

        ClearBackground(WHITE);

        BeginShaderMode(shader);
        rlBindShaderBuffer(ssbo_objects, MR_SSBO_INDEX_OBJECTS);
        DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), WHITE);
        EndShaderMode();

        rlImGuiBegin();
        bool open = true;
        ImGui::ShowDemoWindow(&open);
        rlImGuiEnd();

        EndDrawing();

        diag::update_fps(GetFPS(), GetFrameTime());
    }


    rlUnloadShaderBuffer(ssbo_objects);
    UnloadShader(shader);
    rlImGuiShutdown();
    CloseWindow();

    logs::log(logs::Level::Info, "March! v%s stopped successfully", MARCH_VERSION);

    return 0;
}
