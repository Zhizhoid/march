#include "logs.hpp"
#include "mrdiag/diag.hpp"
#include "raylib.h"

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

int main() {
    logs::log(logs::Level::Info, "Starting March! v%s", MARCH_VERSION);

    SetTraceLogCallback(raylib_trace_log_func);

    SetConfigFlags(FLAG_WINDOW_RESIZABLE); /* TODO: fix rendering while resizing */
    InitWindow(MR_SCREEN_W, MR_SCREEN_H, "March!");
    SetTargetFPS(MR_TARGET_FPS);

    diag::init(MR_TARGET_FPS);

    Shader shader = LoadShader(NULL, "../shaders/raymarch.glsl");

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
