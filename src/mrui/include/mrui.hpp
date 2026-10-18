#pragma once

#include "raylib.h"

namespace ui {

struct EditorState {
    struct {
        RenderTexture2D *viewport_texture;
    } to;

    struct {
        bool open;                           /* false - program should quit, otherwise true */
        int viewport_width, viewport_height; /* -1 until set */
    } from;
};

void init();
void deinit();
void draw_ui();
EditorState *get_state();

} // namespace ui
