#pragma once

#include <mrlogs.hpp>
#include <mrobj.hpp>
#include <raylib.h>
#include <string_view>

namespace mr::ui {

enum class EventType;

struct EditorState {
    struct {
        void (*event_handler_cb)(EventType type, void *data);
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

/* events */

enum class EventType {
    NODE_CREATE,
    NODE_DELETE,
    NODE_UPDATE,
    VIEWPORT_RENDER,
};

struct EventDataNodeCreate {
    obj::NodeType node_type;
    std::string_view node_name;
    obj::NodeId parent_id;
    obj::NodeId prev_child_id;

    obj::NodeId out_new_node_id;
};

struct EventDataNodeDelete {
    obj::NodeId node_id;
};

struct EventDataNodeUpdate {
    /* TODO: maybe add flags for partial update */
    obj::NodeId node_id;
    std::string_view name;
    glm::vec3 pos;
    obj::NodeOperation op;
    float op_factor;
};

struct EventDataViewportRender {
    int viewport_width;
    int viewport_height;

    glm::mat4 camera_view;

    RenderTexture2D *out_viewport_texture;
};

} // namespace mr::ui
