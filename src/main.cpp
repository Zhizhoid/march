#include "raylib.h"
#include <iostream>

constexpr int MAR_SCREEN_W = 800;
constexpr int MAR_SCREEN_H = 450;

int main() {
    std::cout << "March!" << std::endl;

    InitWindow(MAR_SCREEN_W, MAR_SCREEN_H, "March!");

    Shader shader = LoadShader(NULL, "../shaders/raymarch.glsl");

    int res_uniform_loc = GetShaderLocation(shader, "u_resolution");
    float res_uniform_val[2] = {MAR_SCREEN_W, MAR_SCREEN_H};

    SetShaderValue(shader, res_uniform_loc, res_uniform_val, SHADER_UNIFORM_VEC2);

    while (!WindowShouldClose()) {
        BeginDrawing();

        ClearBackground(WHITE);

        BeginShaderMode(shader);
        DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), WHITE);
        DrawCircle(100, 150, 50, ORANGE);
        EndShaderMode();

        EndDrawing();
    }

    UnloadShader(shader);

    CloseWindow();

    return 0;
}
