#include <cstdint>
#include <filesystem>
#include <glm/glm.hpp>
#include <mrcommon.hpp>
#include <mrdiag.hpp>
#include <mrlogs.hpp>
#include <random>
#include <raylib.h>
#include <rlgl.h>
#include <string_view>

using namespace glm;

constexpr int MR_SCREEN_W = 800;
constexpr int MR_SCREEN_H = 450;
constexpr int MR_TARGET_FPS = 180;
constexpr int MR_MAX_OBJECTS = 256;

/* SYNC WITH GLSL! */
constexpr unsigned int MR_SSBO_INDEX_OBJECTS = 0;
constexpr uint32_t MR_OBJECT_TYPE_SPHERE = 0;
constexpr uint32_t MR_OBJECT_TYPE_ROUNDED_BOX = 1;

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

/* SYNC WITH GLSL! */
struct alignas(16) ObjectData {
    uint32_t type;
    char _pad0[12]; /* 12 byte padding */
    vec4 pos;       /* xyz - position, w - unused */
    vec4 attr0;     /* arbitrary data */
};

struct ObjectSphere {
    vec3 pos;
    float r;

    ObjectData get_data() {
        return ObjectData{
            MR_OBJECT_TYPE_SPHERE, //
            {0},
            vec4(pos, 0), //
            vec4(r),
        };
    };
};

/**
 * @brief rounded box with raduis r with dimensions (without rounded corners) equal to 2*b
 */
struct ObjectRoundedBox {
    vec3 pos;
    vec3 b;
    float r;

    ObjectData get_data() {
        return ObjectData{
            MR_OBJECT_TYPE_ROUNDED_BOX, //
            {0},
            vec4(pos, 0), //
            vec4(b, r),
        };
    };
};

Shader shader;
int u_object_count_loc;
int u_resolution_loc;
unsigned int ssbo_objects;

ObjectData objects[MR_MAX_OBJECTS];
int obj_cnt = 0;

Status add_object(ObjectData data) {
    if (obj_cnt >= MR_MAX_OBJECTS)
        return Status::ERROR;

    objects[obj_cnt] = data;
    obj_cnt++;

    return Status::OK;
}

void flush_objects() {
    /* may be optimized to update only the affected parts of the buffer, needs testing */
    rlUpdateShaderBuffer(ssbo_objects, objects, sizeof(ObjectData) * obj_cnt, 0);
    SetShaderValue(shader, u_object_count_loc, &obj_cnt, SHADER_UNIFORM_INT);
}

void test_add_objects() {
    std::mt19937 gen;
    auto rand_float = [&gen](float min, float max) {
        std::uniform_real_distribution<float> dis(min, max);
        return dis(gen);
    };

    for (int i = 0; i < 100; i++) {
        ObjectSphere sphere{
            vec3(                    //
                rand_float(-50, 50), //
                rand_float(-30, 30), //
                rand_float(-70, -65) //
                ),
            rand_float(0.5, 2) //
        };

        add_object(sphere.get_data());
    }

    for (int i = 0; i < 100; i++) {
        ObjectRoundedBox box{
            vec3(                    //
                rand_float(-50, 50), //
                rand_float(-30, 30), //
                rand_float(-70, -65) //
                ),
            vec3(                 //
                rand_float(1, 2), //
                rand_float(1, 2), //
                rand_float(1, 2)  //
                ),
            rand_float(0, 1) //
        };

        add_object(box.get_data());
    }
}

int main() {
    logs::log(logs::Level::Info, "Starting March! v%s", MARCH_VERSION);

    SetTraceLogCallback(raylib_trace_log_func);

    SetConfigFlags(FLAG_WINDOW_RESIZABLE); /* TODO: fix rendering while resizing */
    InitWindow(MR_SCREEN_W, MR_SCREEN_H, "March!");
    SetTargetFPS(MR_TARGET_FPS);

    diag::init(MR_TARGET_FPS);

    shader = LoadShader(NULL, resolve_resource_path("res/shaders/raymarch.glsl").data());

    u_resolution_loc = GetShaderLocation(shader, "u_resolution");
    u_object_count_loc = GetShaderLocation(shader, "u_object_count");

    ssbo_objects = rlLoadShaderBuffer(sizeof(objects), objects, RL_DYNAMIC_DRAW);

    test_add_objects();
    flush_objects();

    while (!WindowShouldClose()) {
        vec2 u_resolution_val = vec2((float)GetScreenWidth(), (float)GetScreenHeight());
        SetShaderValue(shader, u_resolution_loc, &u_resolution_val, SHADER_UNIFORM_VEC2);

        BeginDrawing();

        ClearBackground(WHITE);

        BeginShaderMode(shader);
        rlBindShaderBuffer(ssbo_objects, MR_SSBO_INDEX_OBJECTS);
        DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), WHITE);
        EndShaderMode();

        EndDrawing();

        diag::update_fps(GetFPS(), GetFrameTime());
    }

    UnloadShader(shader);

    CloseWindow();

    logs::log(logs::Level::Info, "March! v%s stopped successfully", MARCH_VERSION);

    return 0;
}
