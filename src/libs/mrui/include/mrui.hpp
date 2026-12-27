#pragma once

#include <functional>
#include <mrlogs.hpp>
#include <mrobj.hpp>
#include <mrsettings.hpp>
#include <raylib.h>
#include <string>
#include <string_view>

namespace mr::ui {

enum class EventType;

constexpr int MIN_TARGET_FPS = 30;
constexpr int MAX_TARGET_FPS = 240; /* can go higher with uncapped */

/* WARNING: SERIALIZED! */
enum class TargetFPSMode {
    AUTO = 0,     /* deduce cap from monitor refresh rate */
    CUSTOM = 1,   /* capped */
    UNCAPPED = 2, /* uncapped */
};

/* TODO: save and read from config */
struct EditorSettings {
    logs::Level log_level_threshold;
    TargetFPSMode target_fps_mode;
    int target_fps; /* used in case of CUSTOM */
};

struct EditorState {
    struct {
        std::function<Status(EventType type, void *data)> event_handler_cb;
        bool window_should_close; /* should be set every frame (or at least should be reset back to false) */
    } to;

    struct {
        bool open; /* false - program should quit, otherwise true */
        EditorSettings settings;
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
    NODE_REPARENT,
    VIEWPORT_RENDER,
    VIEWPORT_SELECT_NODE,
    PROJECT_SAVE,
    PROJECT_LOAD,
    PROJECT_NEW,
    PROJECT_RELOAD,
    RENDER_IMAGE,
    PROJECT_SETTINGS_UPDATE,
    UB_COMMIT,
    UB_UNDO,
    UB_REDO,
};

struct EventDataNodeCreate {
    obj::NodeType node_type;
    std::string_view node_name;
    obj::SceneRef parent;
    obj::NodeRef prev_child;

    obj::NodeRef out_new_node;
    std::string out_error;
};

/* TODO: use obj::NodeRef instead of obj::NodeId */
struct EventDataNodeDelete {
    obj::NodeRef node;
};

struct EventDataNodeUpdate {
    // clang-format off
    static constexpr uint64_t FLAG_NAME         = 0x00000001;
    static constexpr uint64_t FLAG_TRANSFORM    = 0x00000002;
    static constexpr uint64_t FLAG_OP           = 0x00000004;
    static constexpr uint64_t FLAG_OP_FACTOR    = 0x00000008;
    static constexpr uint64_t FLAG_SHAPE_ID     = 0x00000010;
    static constexpr uint64_t FLAG_COLOR        = 0x00000020;
    static constexpr uint64_t FLAG_ATTR0        = 0x00000040;
    static constexpr uint64_t FLAGS_ALL         = (uint64_t)-1;
    // clang-format on

    obj::NodeRef node;
    uint64_t upd_flags;

    std::string_view name;
    math::UniformTransform transform;
    obj::NodeOperation op;
    float op_factor;
    obj::ShapeId shape_id;
    glm::vec4 color;
    glm::vec4 attr0;
};

struct EventDataNodeReparent {
    obj::NodeRef node;
    obj::SceneRef parent;
    obj::NodeRef prev_child;

    std::string out_error;
};

struct EventDataViewportRender {
    int viewport_width;
    int viewport_height;

    glm::mat4 camera_view;
    float camera_fovy;

    RenderTexture2D *out_viewport_texture;
    std::string out_error;
};

struct EventDataViewportSelectNode {
    glm::vec2 p;

    obj::NodeRef out_node;
};

struct EventDataProjectSave {
    std::string path; /* empty path - save, non-empty - save as */

    std::string out_error;
};

struct EventDataProjectLoad {
    std::string path;

    std::string out_error;
};

/* EventDataProjectNew is not needed */

struct EventDataProjectReload {
    std::string out_error;
};

struct EventDataRenderImage {
    std::string path;

    std::string out_error;
};

struct EventDataProjectSettingsUpdate {
    settings::project::ProjectSettings settings;
};

/* EventDataUbCommit is not needed */

/* EventDataUbUndo is not needed */

/* EventDataUbRedo is not needed */

} // namespace mr::ui
