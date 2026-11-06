#include <mrui.hpp>

#include "ui.hpp"

#include <ImGuizmo.h>
#include <array>
#include <cstdint>
#include <imgui.h>
#include <imgui_stdlib.h>
#include <mrlogs.hpp>
#include <mrobj.hpp>
#include <rlImGui.h>
#include <utility>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

/* TODO: maybe add selectable color theme */
/* TODO: use different font */
/* TODO: customize styles */
/* TODO: add shortcuts to various actions */
namespace mr::ui {

constexpr glm::vec3 VIEWPORT_INITIAL_CAMERA_ORIGIN = glm::vec3(0, 0, 0);
constexpr glm::vec3 VIEWPORT_INITIAL_CAMERA_POS = glm::vec3(0, 0, 20);

constexpr float VIEWPORT_CAMERA_MOUSE_ZOOM_MIN = 0.1f;
constexpr float VIEWPORT_CAMERA_MOUSE_ZOOM_MAX = 1000.0f;
constexpr float VIEWPORT_CAMERA_MOUSE_ZOOM_SPEED = 1.0f;
constexpr float VIEWPORT_CAMERA_MOUSE_PAN_SPEED = 0.001f;
constexpr float VIEWPORT_CAMERA_MOUSE_ORBIT_SPEED = 3.0f * glm::pi<float>();

EditorState state;

static void init_state() {
    state.to.event_handler_cb = NULL;

    state.from.open = true;
    state.from.log_level_threshold = logs::Level::INFO;
}

static void dispatch_event(EventType type, void *data) {
    if (state.to.event_handler_cb != NULL) {
        state.to.event_handler_cb(type, data);
    } else {
        MR_LOG_ERROR("Event handler is not set!");
    }
}

/**
 * @brief Initializes the UI library.
 *
 * @note raylib InitWindow must already be called before this function
 */
void init() {
    rlImGuiSetup(true);

    /* TODO: decide if imgui.ini is needed */
    ImGui::GetIO().IniFilename = NULL;
    /* TODO: maybe setup logging */

    init_state();
}

void deinit() {
    rlImGuiShutdown();
}

struct ObjectTree {
    /* TODO: add multi-selection */
    obj::NodeRef selected_node = obj::NodeRef::null();

  private:
    obj::NodeRef node_to_delete = obj::NodeRef::null();

  public:
    void show() {
        show_scene_children(obj::SceneRef(obj::get_root_node_id()));

        /* clicked outside of any node */
        if (ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows) && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            selected_node = obj::NodeRef::null();
        }

        handle_shortcuts();

        if (!node_to_delete.is_null()) {
            if (selected_node == node_to_delete) {
                selected_node = obj::NodeRef::null();
            }

            EventDataNodeDelete evt_data = {
                .node_id = node_to_delete->id,
            };

            dispatch_event(EventType::NODE_DELETE, &evt_data);

            node_to_delete = obj::NodeRef::null();
        }
    }

  private:
    void handle_shortcuts() {
        /* TODO: maybe this shortcut should be on the main window and not ImGuiInputFlags_RouteGlobal */
        if (ImGui::Shortcut(ImGuiKey_Delete, ImGuiInputFlags_RouteGlobal)) {
            if (!selected_node.is_null()) {
                /* could delete right away but schedule for consistency with delete via button */
                schedule_node_delete(selected_node);
            }
        }
    }

    void show_scene_children(obj::SceneRef scene) {
        for (auto child = scene.get_first_child(); child.exists(); child = child.get_next_child()) {
            show_node(child);
        }
    }

    /* TODO: do something to make scenes easier to distinguish from nodes in the tree (e.g. bold name) */
    void show_node(obj::NodeRef node) {
        ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_OpenOnArrow |
                                   ImGuiTreeNodeFlags_OpenOnDoubleClick | ImGuiTreeNodeFlags_SpanFullWidth |
                                   ImGuiTreeNodeFlags_DrawLinesToNodes;

        if (node == selected_node) {
            flags |= ImGuiTreeNodeFlags_Selected;
        }

        ImGui::SetNextItemStorageID((ImGuiID)obj::get_gen(node->id));

        if (node->type == obj::NodeType::OBJECT) {
            flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen | ImGuiTreeNodeFlags_Bullet;
        }

        bool is_open_scene = ImGui::TreeNodeEx((void *)(intptr_t)node->id, flags, "%s", node->name.c_str()) &&
                             node->type == obj::NodeType::SCENE;

        /* TODO: style buttons */
        if (ImGui::BeginPopupContextItem()) {
            if (ImGui::MenuItem("Delete")) {
                /* cannot delete right away to not mess with tree while traversing it */
                schedule_node_delete(node);
            }

            if (ImGui::MenuItem("Close")) {
                ImGui::CloseCurrentPopup();
            }

            ImGui::EndPopup();
        }

        if (ImGui::IsItemClicked()) {
            selected_node = node;
        }

        if (is_open_scene) {
            show_scene_children(obj::SceneRef(node));
            ImGui::TreePop();
        }
    }

    /* FIXME: currently deletes are delayed by one frame, maybe could be fixed by first traversing the tree to check for
     * deleted objects and only then drawing them (for delete shortcut just handle it before drawing and delete right
     * away) */
    void schedule_node_delete(obj::NodeRef node) {
        node_to_delete = node;
    }
};

ObjectTree object_tree;

/* TODO: don't let adding more nodes than MR_MAX_OBJECTS, also display the current node count */
static void add_node(obj::NodeType node_type, std::string_view node_name) {
    obj::NodeRef selected_node = object_tree.selected_node;
    obj::SceneRef parent;
    obj::NodeId prev_child_id;

    if (selected_node.is_null()) {
        parent = obj::SceneRef(obj::get_root_node_id());
        prev_child_id = parent->data.scene.last_child_id;
    } else if (selected_node->type == obj::NodeType::SCENE) {
        parent = obj::SceneRef(selected_node);
        prev_child_id = parent->data.scene.last_child_id;
    } else {
        /* TODO: maybe use selected_node as prev_child instead? */
        parent = selected_node.get_parent();
        prev_child_id = selected_node->id;
    }

    EventDataNodeCreate evt_data{
        .node_type = node_type,
        .node_name = node_name,
        .parent_id = parent->id,
        .prev_child_id = prev_child_id,
        .out_new_node_id = obj::NODE_ID_NULL,
    };

    dispatch_event(EventType::NODE_CREATE, &evt_data);

    object_tree.selected_node = obj::NodeRef(evt_data.out_new_node_id);
}

static void show_objects_tab() {
    /* TODO: show icons instead of labels and show action names in via ImGui::SetItemTooltip */
    /* TODO: add padding, center buttons, other style fixes */
    if (ImGui::BeginChild("object_actions", ImVec2(0, 25))) {
        if (ImGui::Button("Add object")) {
            obj::NodeType node_type = obj::NodeType::OBJECT;
            std::string_view node_name = "Object"; /* FIXME: placeholder, changed based on type and maybe increment */

            add_node(node_type, node_name);
        }

        ImGui::SameLine();

        if (ImGui::Button("Add scene")) {
            obj::NodeType node_type = obj::NodeType::SCENE;
            std::string_view node_name = "Scene"; /* FIXME: placeholder, maybe increment */

            add_node(node_type, node_name);
        }
    }
    ImGui::EndChild();

    if (ImGui::BeginChild("object_tree", ImVec2(0, 0))) {
        object_tree.show();
    }
    ImGui::EndChild();
}

/* TODO: maybe move out of ui lib */
struct Transform {
    glm::vec3 pos;
    glm::quat rot; /* the (0, 0, 0) rotation means looking towards -Z */
    glm::vec3 scale;

    constexpr glm::mat4 to_mat4() {
        glm::mat4 m = glm::identity<glm::mat4>();

        m = glm::translate(m, pos);
        m = m * glm::mat4_cast(rot);
        m = glm::scale(m, scale);

        return m;
    }
};

/* TODO: add toggling orthgonal/perspective */
/* TODO: maybe add setting camera parameters directly (as numbers) */
/* TODO: add rotating camera and changing orbit_radius by using mouse on the main part of viewport */
/* TODO: maybe fix "gimbal lock" in the ViewManipulate */
/* TODO: add ability to center on an object */
/* TODO: refactor into multiple components, at least move out the camera logic */
struct Viewport {
  private:
    glm::vec3 camera_origin = VIEWPORT_INITIAL_CAMERA_ORIGIN;
    float camera_length = glm::length(camera_origin - VIEWPORT_INITIAL_CAMERA_POS);
    Transform camera_transform = {
        .pos = VIEWPORT_INITIAL_CAMERA_POS,
        .rot = glm::quatLookAtRH(glm::normalize(camera_origin - VIEWPORT_INITIAL_CAMERA_POS), glm::vec3(0, 1, 0)),
        .scale = glm::vec3(1, 1, 1),
    };
    glm::mat4 view = glm::inverse(camera_transform.to_mat4());

    glm::vec2 viewport_resolution;
    float camera_fovy = glm::radians(45.0f); /* TODO: make configurable */
    float camera_z_near = 0.1f;              /* TODO: make configurable */
    float camera_z_far = 1000.0f;            /* TODO: make configurable */
    glm::mat4 proj;

  public:
    /* if node was changed (pos, rot or scale) this frame by the viewport, */
    /* stores a reference to it, otherwise equals NodeRef::null() */
    obj::NodeRef manipulated_node = obj::NodeRef::null();

    void show() {
        update_viewport_resolution();
        update_proj();

        show_render_texture();
        show_guizmos_and_manipulate();
    }

  private:
    void update_viewport_resolution() {
        /* TODO: maybe should be multiplied by some dpi factor */
        ImVec2 im_view_res = ImGui::GetWindowSize();
        viewport_resolution.x = im_view_res.x;
        viewport_resolution.y = im_view_res.y;
    }

    void update_proj() {
        float aspect = viewport_resolution.x / viewport_resolution.y;
        proj = glm::perspective(camera_fovy, aspect, camera_z_near, camera_z_far);
    }

    void show_render_texture() {
        EventDataViewportRender evt_data{
            .viewport_width = (int)viewport_resolution.x,
            .viewport_height = (int)viewport_resolution.y,

            .camera_view = view,
            .camera_fovy = camera_fovy,

            .out_viewport_texture = NULL,
        };

        dispatch_event(EventType::VIEWPORT_RENDER, &evt_data);

        RenderTexture2D *viewport_texture = evt_data.out_viewport_texture;

        if (viewport_texture != NULL) {
            /* TODO: maybe fit differently, so that there is no empth space */
            rlImGuiImageRenderTextureFit(viewport_texture, true);
        } else {
            ImGui::Text("Viewport texture is not available");
        }
    }

    void show_guizmos_and_manipulate() {
        ImVec2 window_pos = ImGui::GetWindowPos();
        ImVec2 window_size = ImGui::GetWindowSize();

        ImGuizmo::SetDrawlist();
        ImGuizmo::SetRect(window_pos.x, window_pos.y, window_size.x, window_size.y);

        if (!show_view_guizmo(window_pos, window_size)) {
            handle_camera_mouse(window_size);
        }

        view = glm::inverse(camera_transform.to_mat4());

        show_node_manipulate_guizmo();
    }

    glm::mat4 get_node_matrix(obj::NodeRef node) {
        const float *ppos = (float *)&node->pos;
        float dummy_rot[3] = {0, 0, 0};   /* FIXME: placeholder, replace when rotation is added */
        float dummy_scale[3] = {1, 1, 1}; /* FIXME: placeholder, replace when scaling is added */

        glm::mat4 m;
        ImGuizmo::RecomposeMatrixFromComponents(ppos, dummy_rot, dummy_scale, (float *)&m);
        return m;
    }

    void set_node_matrix(obj::NodeRef node, const glm::mat4 &m) {
        glm::vec3 pos;
        float dummy_rot[3];   /* FIXME: placeholder, replace when rotation is added */
        float dummy_scale[3]; /* FIXME: placeholder, replace when scaling is added */

        ImGuizmo::DecomposeMatrixToComponents((float *)&m, (float *)&pos, dummy_rot, dummy_scale);

        /* TODO: when added, also update rotation and scaling */
        EventDataNodeUpdate evt_data;
        evt_data.node_id = node->id;
        evt_data.upd_flags = EventDataNodeUpdate::FLAG_POS;
        evt_data.pos = pos;
        dispatch_event(EventType::NODE_UPDATE, &evt_data);
    }

    void show_node_manipulate_guizmo() {
        manipulated_node = obj::NodeRef::null();

        obj::NodeRef node = object_tree.selected_node;

        if (!node.exists())
            return;

        ImGuizmo::OPERATION operation =
            ImGuizmo::TRANSLATE; /* FIXME: placeholder, add rotation and scale too, make mode selectable */
        glm::mat4 m = get_node_matrix(node);

        /* TODO: add snapping */
        if (ImGuizmo::Manipulate((float *)&view, (float *)&proj, operation, ImGuizmo::WORLD, (float *)&m)) {
            manipulated_node = node;
            set_node_matrix(node, m);
        }
    }

    bool show_view_guizmo(ImVec2 window_pos, ImVec2 window_size) {
        ImVec2 guizmo_size(150, 150);
        ImVec2 guizmo_pos(window_pos.x + window_size.x - guizmo_size.x, window_pos.y);
        ImColor guizmo_bg_color = ImColor(0, 0, 0, 1);

        glm::mat4 view_copy = view;
        glm::mat4 model_dummy = glm::identity<glm::mat4>();

        ImGuizmo::ViewManipulate((float *)&view_copy, (float *)&proj, ImGuizmo::ROTATE, ImGuizmo::WORLD,
                                 (float *)&model_dummy, camera_length, guizmo_pos, guizmo_size, guizmo_bg_color);

        bool is_manipulating = ImGuizmo::IsUsingViewManipulate();

        if (is_manipulating) {
            glm::mat4 view_inv = glm::inverse(view_copy);

            camera_transform = {
                .pos = glm::vec3(view_inv[3]),
                .rot = glm::normalize(glm::quat_cast(view_inv)),
                .scale = glm::vec3(1, 1, 1),
            };
        }

        return is_manipulating;
    }

    void handle_camera_mouse(ImVec2 window_size) {
        ImGuiIO &io = ImGui::GetIO();

        bool is_zooming = io.MouseWheel != 0.0f;
        bool is_panning = io.MouseDown[ImGuiMouseButton_Middle] && io.KeyShift;
        bool is_orbiting = !is_panning && io.MouseDown[ImGuiMouseButton_Middle];

        /* zoom */
        if (is_zooming) {
            /* TODO: make camera zoom exponential */
            camera_length += (-io.MouseWheel) * VIEWPORT_CAMERA_MOUSE_ZOOM_SPEED;
            camera_length = glm::clamp(camera_length, VIEWPORT_CAMERA_MOUSE_ZOOM_MIN, VIEWPORT_CAMERA_MOUSE_ZOOM_MAX);
        }

        /* orbit */
        if (is_orbiting) {
            glm::vec2 orbit_delta(-io.MouseDelta.x, -io.MouseDelta.y); /* x - yaw, y - pitch */
            orbit_delta *= VIEWPORT_CAMERA_MOUSE_ORBIT_SPEED / window_size.y;

            glm::quat q_yaw = glm::angleAxis(orbit_delta.x, glm::vec3(0, 1, 0));
            glm::quat q_pitch = glm::angleAxis(orbit_delta.y, glm::vec3(1, 0, 0));

            camera_transform.rot = glm::normalize(q_yaw * camera_transform.rot * q_pitch);
        }

        glm::mat3 m_rot = glm::mat3_cast(camera_transform.rot);

        /* pan */
        if (is_panning) {
            /* TODO: normalize pan speed so it is resolution-agnostic and also relative to zoom */
            glm::vec3 pan_delta(-io.MouseDelta.x, io.MouseDelta.y, 0);
            pan_delta *= camera_length * VIEWPORT_CAMERA_MOUSE_PAN_SPEED;
            pan_delta = m_rot * pan_delta;

            camera_origin += pan_delta;
        }

        camera_transform.pos = camera_origin + m_rot * glm::vec3(0, 0, camera_length);
    }
};

Viewport viewport;

static void show_viewport() {
    viewport.show();
}

struct ObjectProperties {
  private:
    obj::NodeRef shown_node = obj::NodeRef::null();

    std::string node_name_str;
    glm::vec3 node_pos;
    obj::NodeOperation node_op;
    float node_op_factor;

    bool changed = false;
    bool selection_changed = false;
    bool shown_node_transform_manipulated = false;

  public:
    /* TODO: add padding, other style fixes */
    void show() {
        selection_changed = shown_node != object_tree.selected_node;

        if (selection_changed) {
            obj::NodeRef prev_shown_node = shown_node;
            shown_node = object_tree.selected_node;

            /* previously shown node might already be deleted */
            if (prev_shown_node.exists()) {
                MR_LOG_DEBUG("Updating node because another node is selected (node_id = " MR_OBJ_FS_NODE_ID ")",
                             prev_shown_node->id);

                EventDataNodeUpdate evt_data = get_upd_event_data(prev_shown_node);
                dispatch_event(EventType::NODE_UPDATE, &evt_data);
            }

            if (shown_node.exists()) {
                node_name_str = shown_node->name;
                node_pos = shown_node->pos;
                node_op_factor = shown_node->op_factor;
                node_op = shown_node->op;
            } else {
                /* reset JIC */
                node_name_str = "";
                node_pos = glm::vec3(0, 0, 0);
                node_op_factor = 0;
                node_op = obj::NodeOperation::NONE;
            }
        }

        shown_node_transform_manipulated =
            !viewport.manipulated_node.is_null() && viewport.manipulated_node == shown_node;

        if (shown_node_transform_manipulated) {
            /* TODO: when rotation and scale added, update those too */
            node_pos = shown_node->pos;
        }

        if (!shown_node.exists()) {
            ImGui::TextWrapped("Select something to view its properties");
            return;
        }

        changed = false;

        ImGui::PushID(((void *)(intptr_t)obj::get_gen(shown_node->id)));

        show_type();
        show_name();
        show_pos();
        show_op();
        show_op_factor();

        ImGui::PopID();

        if (changed) {
            /* shown must exist, no need to check */
            EventDataNodeUpdate evt_data = get_upd_event_data(shown_node);
            dispatch_event(EventType::NODE_UPDATE, &evt_data);
        }
    }

  private:
    void show_type() {
        ImGui::Text("Type:");
        ImGui::SameLine();
        ImGui::Text(shown_node->type == obj::NodeType::OBJECT ? "Object" : "Scene");
    }

    void show_name() {
        ImGui::Text("Name:");
        ImGui::SameLine();
        ImGui::InputText("##input_name", &node_name_str);

        change_on_deact_if_needed();
    }

    void show_pos() {
        ImGui::Text("Position:");
        ImGui::SameLine();
        bool pos_updated =
            ImGui::DragFloat3("##pos", (float *)&node_pos, 0.05, 0, 0, "%.3f", ImGuiSliderFlags_NoRoundToFormat) ||
            ImGui::IsItemDeactivated();

        if (pos_updated && !selection_changed && !shown_node_transform_manipulated) {
            if (pos_updated) {
                changed = true;
            } else {
                change_on_deact_if_needed();
            }
        }
    }

    void show_op() {
        constexpr std::array ops = {
            std::pair{obj::NodeOperation::UNION, "Union"},
            std::pair{obj::NodeOperation::INTERSECT, "Intersect"},
            std::pair{obj::NodeOperation::SUBTRACT, "Subtract"},
        };

        ImGui::Text("Operation:");

        for (size_t i = 0; i < ops.size(); i++) {
            const auto &[op, label] = ops[i];

            if (helpers::ToggleButton(label, node_op == op, ImVec2(0, 0), true)) {
                node_op = op;
                changed = true;
            }

            if (i != ops.size() - 1)
                ImGui::SameLine();
        }
    }

    void show_op_factor() {
        /* TODO: maybe reset value on double-click? */
        ImGui::Text("Operation smoothness:");
        if (ImGui::DragFloat("##op_factor", &node_op_factor, 0.01, 0, 1, "%.3f", ImGuiSliderFlags_NoRoundToFormat)) {
            changed = true;
        } else {
            change_on_deact_if_needed();
        }
    }

    void change_on_deact_if_needed() {
        /* if item was deactivated by selecting a different node - data was already saved for the prev node */
        if (ImGui::IsItemDeactivated() && !selection_changed) {
            changed = true;
        }
    }

    EventDataNodeUpdate get_upd_event_data(obj::NodeRef node) {
        return EventDataNodeUpdate{
            .node_id = node->id,

            .upd_flags = EventDataNodeUpdate::FLAGS_ALL,

            .name = node_name_str,
            .pos = node_pos,
            .op = node_op,
            .op_factor = node_op_factor,
        };
    }
};

ObjectProperties object_properties;

static void show_object_properties_tab() {
    object_properties.show();
}

/* TODO: maybe define minimum width for columns */
static void show_main_layout() {
    /* ImGuiTableFlags_Resizable forces ImGuiTableFlags_BordersInnerV even if it is not present */
    ImGuiTableFlags table_flags =
        ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_Resizable | ImGuiTableFlags_BordersInnerV;

    if (ImGui::BeginTable("main_layout", 3, table_flags)) {
        ImGui::TableSetupColumn("column_objects_tab", ImGuiTableColumnFlags_WidthFixed, 250);
        ImGui::TableSetupColumn("column_viewport", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("column_object_properties_tab", ImGuiTableColumnFlags_WidthFixed, 250);

        ImGui::TableNextRow();

        if (ImGui::TableSetColumnIndex(0)) {
            if (ImGui::BeginChild("Objects###objects_tab", ImVec2(0, 0))) {
                show_objects_tab();
            }
            ImGui::EndChild();
        }

        if (ImGui::TableSetColumnIndex(1)) {
            if (ImGui::BeginChild("Viewport###viewport", ImVec2(0, 0))) {
                show_viewport();
            }
            ImGui::EndChild();
        }

        if (ImGui::TableSetColumnIndex(2)) {
            if (ImGui::BeginChild("Object properties###object_properties_tab", ImVec2(0, 0))) {
                show_object_properties_tab(); /* depends on show_objects_tab() */
            }
            ImGui::EndChild();
        }
        ImGui::EndTable();
    }
}

static void show_menu_log_level_threshold() {
    // clang-format off
    constexpr std::array levels = {
        std::pair{logs::Level::TRACE,   "Trace"},
        std::pair{logs::Level::DEBUG,   "Debug"},
        std::pair{logs::Level::INFO,    "Info"},
        std::pair{logs::Level::WARNING, "Warning"},
        std::pair{logs::Level::ERROR,   "Error"},
    };
    // clang-format on

    for (const auto &[level, label] : levels) {
        if (ImGui::MenuItem(label, NULL, level == state.from.log_level_threshold)) {
            state.from.log_level_threshold = level;
        }
    }
}

/* TODO: add fullscreen toggle */
static void show_menu_bar() {
    if (ImGui::BeginMenu("File")) {
        /* FIXME: should this be in "File" or somewhere else? (probably "Options" or "Settings")*/
        if (ImGui::BeginMenu("Log level threshold")) {
            show_menu_log_level_threshold();
            ImGui::EndMenu();
        }

        if (ImGui::MenuItem("Quit")) {
            state.from.open = false;
        }

        /* TODO: more options */

        ImGui::EndMenu();
    }

    /* TODO: "Edit" and "View" menus */
    /* TODO: FPS counter and other performance info */
}

/* TODO: maybe make sections like object_list and object_properties dockable? */
static void show_main() {
    const ImGuiViewport *viewport = ImGui::GetMainViewport();

    /* TODO: change style to make window backgrounds opaque */
    ImGuiWindowFlags flags =                    //
        ImGuiWindowFlags_NoSavedSettings |      //
        ImGuiWindowFlags_NoDecoration |         //
        ImGuiWindowFlags_NoMove |               //
        ImGuiWindowFlags_MenuBar |              //
        ImGuiWindowFlags_NoBringToFrontOnFocus; //

    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0);
    bool ret = ImGui::Begin("Main###main", NULL, flags);
    ImGui::PopStyleVar();
    ImGui::PopStyleVar();

    if (ret) {
        if (ImGui::BeginMenuBar()) {
            show_menu_bar();
            ImGui::EndMenuBar();
        }

        show_main_layout();
    }
    ImGui::End();
}

void draw_ui() {
    rlImGuiBegin();

    ImGuizmo::BeginFrame();

    /* remove padding for all tables, because they are used for layout */
    ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(0, 0));
    show_main();
    ImGui::PopStyleVar();

    // ImGui::ShowDemoWindow(NULL);

    rlImGuiEnd();
}

EditorState *get_state() {
    return &state;
}

} // namespace mr::ui
