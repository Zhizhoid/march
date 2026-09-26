#include "raylib.h"
#include <iostream>

int main() {
    std::cout << "March!" << std::endl;

    InitWindow(800, 450, "March!");

    while (!WindowShouldClose()) {
        BeginDrawing();

        ClearBackground(RAYWHITE);
        DrawCircle(100, 150, 50, ORANGE);

        EndDrawing();
    }

    CloseWindow();

    return 0;
}
