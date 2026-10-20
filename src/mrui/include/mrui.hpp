#pragma once

#include "raylib.h"

namespace ui {

struct EditorState {
    struct {
        RenderTexture2D *(*get_viewport_texture_cb)(int viewport_width, int viewport_height);
    } to;

    struct {
        bool open; /* false - program should quit, otherwise true */
    } from;
};

void init();
void deinit();
void draw_ui();
EditorState *get_state();

} // namespace ui
