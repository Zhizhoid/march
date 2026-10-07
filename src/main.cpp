#include "logs.hpp"
#include "mrdiag/diag.hpp"
#include "raylib.h"
#include <filesystem>
#include <string_view>

constexpr int MR_SCREEN_W = 800;
constexpr int MR_SCREEN_H = 450;
constexpr int MR_TARGET_FPS = 180;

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

int main() {
    logs::log(logs::Level::Info, "Starting March! v%s", MARCH_VERSION);

    SetTraceLogCallback(raylib_trace_log_func);

    SetConfigFlags(FLAG_WINDOW_RESIZABLE); /* TODO: fix rendering while resizing */
    InitWindow(MR_SCREEN_W, MR_SCREEN_H, "March!");
    SetTargetFPS(MR_TARGET_FPS);

    diag::init(MR_TARGET_FPS);

    Shader shader = LoadShader(NULL, resolve_resource_path("res/shaders/raymarch.glsl").data());

    int res_uniform_loc = GetShaderLocation(shader, "u_resolution");

    while (!WindowShouldClose()) {
        float res_uniform_val[2] = {(float)GetScreenWidth(), (float)GetScreenHeight()};
        SetShaderValue(shader, res_uniform_loc, res_uniform_val, SHADER_UNIFORM_VEC2);

        BeginDrawing();

        ClearBackground(WHITE);

        BeginShaderMode(shader);
        DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), WHITE);
        DrawCircle(100, 150, 50, ORANGE);
        EndShaderMode();

        EndDrawing();

        diag::update_fps(GetFPS(), GetFrameTime());
    }

    UnloadShader(shader);

    CloseWindow();

    logs::log(logs::Level::Info, "March! v%s stopped successfully", MARCH_VERSION);

    return 0;
}
