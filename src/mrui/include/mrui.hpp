#pragma once

#include <mrlogs.hpp>
#include <mrobj.hpp>
#include <raylib.h>

namespace mr::ui {

struct EditorState {
    struct {
        RenderTexture2D *(*get_viewport_texture_cb)(int viewport_width, int viewport_height);
        void (*create_node_cb)(obj::NodeType node_type, std::string_view node_name, obj::NodeId parent_id,
                               obj::NodeId prev_child_id);
        void (*delete_node_cb)(obj::NodeId node_id);
    } to;

    /* TODO: prabably have command queue instead of this "from" */
    struct {
        bool open;                       /* false - program should quit, otherwise true */
        logs::Level log_level_threshold; /* TODO: save and read from config */
    } from;
};

void init();
void deinit();
void draw_ui();
EditorState *get_state();

} // namespace mr::ui
