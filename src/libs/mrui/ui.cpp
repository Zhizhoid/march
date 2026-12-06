#include <mrui.hpp>

#include "ui.hpp"

#include <ImGuizmo.h>
#include <array>
#include <cstdint>
#include <format>
#include <imgui.h>
#include <imgui_stdlib.h>
#include <limits>
#include <mrlogs.hpp>
#include <mrmath.hpp>
#include <mrobj.hpp>
#include <mrproject.hpp>
#include <nfd.h>
#include <nfd.hpp>
#include <rlImGui.h>
#include <string>
#include <type_traits>
#include <utility>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

/* TODO: maybe add selectable color theme */
/* TODO: use different font */
/* TODO: customize styles */
/* TODO: add shortcuts to various actions */
/* TODO: add shortcuts moving/scaling/rotating */
/* TODO: maybe add holding Alt to temporarily make every object operation union (to be able to select them) */
/* TODO: maybe add some shortcut for selecting parent scene (to be able to select scenes without touching the tree) */
/* TODO: add copying/duplicating nodes (deep copy), also sortcuts for that */
/* TODO: look into DrawGrid, DrawGridCustom, etc. */
/* FIXME: with some window resolutions the uppermost row of the viewport texture shows the bottom of the texture */
namespace mr::ui {

constexpr glm::vec3 VIEWPORT_INITIAL_CAMERA_ORIGIN = glm::vec3(0, 0, 0);
constexpr glm::vec3 VIEWPORT_INITIAL_CAMERA_POS = glm::vec3(0, 0, 20);

constexpr float VIEWPORT_CAMERA_MOUSE_ZOOM_MIN = 0.1f;
constexpr float VIEWPORT_CAMERA_MOUSE_ZOOM_MAX = 1000.0f;
constexpr float VIEWPORT_CAMERA_MOUSE_ZOOM_SPEED = 1.0f;
constexpr float VIEWPORT_CAMERA_MOUSE_PAN_SPEED = 0.001f;
constexpr float VIEWPORT_CAMERA_MOUSE_ORBIT_SPEED = 3.0f * glm::pi<float>();

constexpr float SCALE_MIN = 0.01f;
constexpr float SCALE_MAX = std::numeric_limits<float>::max();

/* TODO: maybe move to mrsettings (or whatever the lib will be called)? */
constexpr int RENDER_RESOLUTION_DIM_MIN = 4;
constexpr int RENDER_RESOLUTION_DIM_MAX = 65536;
constexpr glm::ivec2 RENDER_RESOLUTION_DEFAULT = glm::ivec2(1920, 1080);

static EditorState state;
static settings::SettingsManager settings_manager;

static void init_state() {
    state.to.event_handler_cb = NULL;

    state.from.open = true;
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
    NFD::Init();

    /* TODO: decide if imgui.ini is needed */
    ImGui::GetIO().IniFilename = NULL;
    /* TODO: maybe setup logging */

    init_state();
    settings_manager.init(&state.from.settings);
}

void deinit() {
    NFD::Quit();
    rlImGuiShutdown();
}

/* TODO: add multi-selection */
obj::NodeRef selected_node = obj::NodeRef::null();

/* TODO: maybe handle objects with missing shapes */
struct ObjectTree {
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

        if (node_to_delete.exists()) {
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
            if (selected_node.exists()) {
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

static ObjectTree object_tree;

/* TODO: don't let adding more nodes than MR_MAX_OBJECTS, also display the current node count */
static void add_node(obj::NodeType node_type, std::string_view node_name) {
    obj::SceneRef parent;
    obj::NodeId prev_child_id;

    if (!selected_node.exists()) {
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

    selected_node = obj::NodeRef(evt_data.out_new_node_id);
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

    math::Transform camera_transform = math::Transform(
        VIEWPORT_INITIAL_CAMERA_POS,
        glm::quatLookAtRH(glm::normalize(camera_origin - VIEWPORT_INITIAL_CAMERA_POS), glm::vec3(0, 1, 0)),
        glm::vec3(1, 1, 1));

    glm::mat4 view = glm::inverse(camera_transform.to_mat4());

    glm::vec2 viewport_resolution;
    float camera_fovy = glm::radians(45.0f); /* TODO: make configurable */
    float camera_z_near = 0.1f;              /* TODO: maybe make configurable? */
    float camera_z_far = 1000.0f;            /* TODO: maybe make configurable? */
    glm::mat4 proj;

  public:
    /* if node was changed (pos, rot or scale) this frame by the viewport, */
    /* stores a reference to it, otherwise equals NodeRef::null() */
    obj::NodeRef manipulated_node = obj::NodeRef::null();

    void show() {
        update_viewport_resolution();
        update_proj();

        show_render_texture();
        show_guizmos_and_handle_viewport_interaction();
    }

  private:
    void update_viewport_resolution() {
        /* TODO: maybe should be multiplied by some dpi factor */
        viewport_resolution = helpers::ImVec2_to_vec2(ImGui::GetWindowSize());
    }

    void update_proj() {
        float aspect = viewport_resolution.x / glm::max(viewport_resolution.y, 1.0f);
        proj = glm::perspective(camera_fovy, aspect, camera_z_near, camera_z_far);
    }

    void show_render_texture() {
        EventDataViewportRender evt_data{
            .viewport_width = (int)viewport_resolution.x,
            .viewport_height = (int)viewport_resolution.y,

            .camera_view = view,
            .camera_fovy = camera_fovy,

            .out_viewport_texture = NULL,
            .out_error = "Unknown error",
        };

        dispatch_event(EventType::VIEWPORT_RENDER, &evt_data);

        RenderTexture2D *viewport_texture = evt_data.out_viewport_texture;

        if (viewport_texture != NULL) {
            /* TODO: maybe fit differently, so that there is no empth space */
            rlImGuiImageRenderTextureFit(viewport_texture, true);
        } else {
            ImGui::TextWrapped("Viewport texture is not available: %s", evt_data.out_error.c_str());
        }
    }

    void show_guizmos_and_handle_viewport_interaction() {
        ImVec2 window_pos = ImGui::GetWindowPos();
        ImVec2 window_size = ImGui::GetWindowSize();

        ImGuizmo::SetDrawlist();
        ImGuizmo::SetRect(window_pos.x, window_pos.y, window_size.x, window_size.y);

        bool is_manipulating_node = show_node_manipulate_guizmo();

        if (!show_view_guizmo(window_pos, window_size, is_manipulating_node) && !is_manipulating_node) {
            handle_camera_mouse(window_size);
        }

        /* TODO: maybe not allow selecting if currently moving camera? */
        /* TODO: maybe make it so that this is executed BEFORE rendering (so gpu could run them in parallel) */
        if (!ImGuizmo::IsViewManipulateHovered() && !ImGuizmo::IsUsingAny())
            handle_mouse_node_selection();

        view = glm::inverse(camera_transform.to_mat4());
    }

    void set_node_matrix(obj::NodeRef node, const glm::mat4 &m_global) {
        glm::mat4 m_local;

        if (node.get_parent().exists()) {
            m_local = glm::inverse(node.get_parent()->get_model_global()) * m_global;
        } else {
            m_local = m_global;
        }

        EventDataNodeUpdate evt_data;
        evt_data.node_id = node->id;
        evt_data.upd_flags = EventDataNodeUpdate::FLAG_TRANSFORM;
        evt_data.transform = math::UniformTransform(m_local);
        dispatch_event(EventType::NODE_UPDATE, &evt_data);
    }

    /* returns wherther the guizmo is being used (not whether node transform is updated) */
    bool show_node_manipulate_guizmo() {
        manipulated_node = obj::NodeRef::null();

        obj::NodeRef node = selected_node;

        if (!node.exists())
            return false;

        /* TODO: make operation and mode selectable, ImGuizmo::LOCAL should be fine now that scaling is uniform */
        /* TODO: maybe vendor/fork ImGuizmo and add ability to have only the uniform scaling guizmo */
        ImGuizmo::OPERATION operation = ImGuizmo::TRANSLATE | ImGuizmo::ROTATE;
        ImGuizmo::MODE mode = ImGuizmo::WORLD;

        glm::mat4 m = node->get_model_global();

        /* TODO: add snapping */
        /* FIXME: while rotating around 1 axis the other 2 change, maybe do something about this */
        if (ImGuizmo::Manipulate((float *)&view, (float *)&proj, operation, mode, (float *)&m)) {
            manipulated_node = node;
            set_node_matrix(node, m);
        }

        return ImGuizmo::IsUsingAny();
    }

    bool show_view_guizmo(ImVec2 window_pos, ImVec2 window_size, bool is_manipulating_node) {
        ImVec2 guizmo_size(150, 150);
        ImVec2 guizmo_pos(window_pos.x + window_size.x - guizmo_size.x, window_pos.y);
        ImColor guizmo_bg_color = ImColor(0.0f, 0.0f, 0.0f, 0.0f);

        glm::mat4 view_copy = view;
        glm::mat4 model_dummy = glm::identity<glm::mat4>();

        ImGuizmo::ViewManipulate((float *)&view_copy, (float *)&proj, ImGuizmo::ROTATE, ImGuizmo::WORLD,
                                 (float *)&model_dummy, camera_length, guizmo_pos, guizmo_size, guizmo_bg_color);

        bool is_manipulating = ImGuizmo::IsUsingViewManipulate() && !is_manipulating_node;

        if (is_manipulating) {
            glm::mat4 view_inv = glm::inverse(view_copy);

            camera_transform = math::Transform(view_inv);
        }

        return is_manipulating;
    }

    void handle_camera_mouse(ImVec2 window_size) {
        ImGuiIO &io = ImGui::GetIO();

        /* FIXME: should check if action started while hovering over viewport and not anywhere or over overlapping
         * window */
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
            orbit_delta *= VIEWPORT_CAMERA_MOUSE_ORBIT_SPEED / glm::max(window_size.y, 1.0f);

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

    void handle_mouse_node_selection() {
        bool clicked =
            ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows) && ImGui::IsMouseClicked(ImGuiMouseButton_Left);

        if (!clicked)
            return;

        ImGuiIO &io = ImGui::GetIO();

        glm::vec2 p = helpers::ImVec2_to_vec2(io.MousePos) - helpers::ImVec2_to_vec2(ImGui::GetWindowPos());

        EventDataViewportSelectNode evt_data = {
            .p = p,
            .out_node = obj::NodeRef::null(),
        };

        dispatch_event(EventType::VIEWPORT_SELECT_NODE, &evt_data);

        /* if clicked on nothing - remove selection */
        selected_node = evt_data.out_node;
    }
};

static Viewport viewport;

static void show_viewport() {
    viewport.show();
}

struct NodeUiTransform {
    glm::vec3 pos;
    glm::vec3 rot_euler_degrees;
    float scale;

    NodeUiTransform() : NodeUiTransform(math::UniformTransform()) {};

    explicit NodeUiTransform(math::UniformTransform ut)
        : pos(ut.pos), rot_euler_degrees(glm::degrees(glm::eulerAngles(ut.rot))), scale(ut.scale) {}

    math::UniformTransform get_uniform_transform() {
        return math::UniformTransform(pos, glm::quat(glm::radians(rot_euler_degrees)), scale);
    }

    NodeUiTransform normalize() {
        NodeUiTransform t = *this;
        t.rot_euler_degrees = glm::mod(t.rot_euler_degrees + 180.0f, glm::vec3(360.0f)) - 180.0f;
        return t;
    }
};

struct ObjectProperties {
  private:
    obj::NodeRef shown_node = obj::NodeRef::null();

    std::string node_name_str;
    NodeUiTransform node_ui_transform;
    obj::NodeOperation node_op;
    float node_op_factor;
    obj::ShapeId node_shape_id;
    glm::vec4 node_attr0;

    bool changed = false;
    bool selection_changed = false;
    bool shown_node_transform_manipulated = false;

  public:
    /* TODO: add padding, other style fixes */
    void show() {
        selection_changed = shown_node != selected_node;

        if (selection_changed) {
            obj::NodeRef prev_shown_node = shown_node;
            shown_node = selected_node;

            /* previously shown node might already be deleted */
            if (prev_shown_node.exists()) {
                MR_LOG_DEBUG("Updating node because another node is selected (node_id = " MR_OBJ_FS_NODE_ID ")",
                             prev_shown_node->id);

                EventDataNodeUpdate evt_data = get_upd_event_data(prev_shown_node);
                dispatch_event(EventType::NODE_UPDATE, &evt_data);
            }

            if (shown_node.exists()) {
                node_name_str = shown_node->name;
                node_ui_transform = NodeUiTransform(shown_node->get_transform());
                node_op = shown_node->op;
                node_op_factor = shown_node->op_factor;

                if (shown_node->type == obj::NodeType::OBJECT) {
                    node_attr0 = shown_node->data.object.attr0;
                    node_shape_id = shown_node->data.object.shape_id;
                }
            } else {
                /* reset JIC */
                node_name_str = "";
                node_ui_transform = NodeUiTransform();
                node_op = obj::NodeOperation::NONE;
                node_op_factor = 0;
                node_attr0 = {};
                node_shape_id = obj::SHAPE_ID_NULL;
            }
        }

        shown_node_transform_manipulated =
            viewport.manipulated_node.exists() && viewport.manipulated_node == shown_node;

        if (shown_node_transform_manipulated) {
            node_ui_transform = NodeUiTransform(shown_node->get_transform());
        }

        if (!shown_node.exists()) {
            ImGui::TextWrapped("Nothing is selected");
            ImGui::SetItemTooltip("Select something to view its properties");
            return;
        }

        changed = false;

        ImGui::PushID(((void *)(intptr_t)obj::get_gen(shown_node->id)));

        show_type();
        ImGui::Separator();
        show_name();
        ImGui::Separator();
        show_transform();
        ImGui::Separator();
        show_op();
        ImGui::Separator();
        show_op_factor();

        if (shown_node->type == obj::NodeType::OBJECT) {
            ImGui::Separator();
            show_shape_id();
            ImGui::Separator();
            show_attributes();
        }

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

    void show_transform() {
        ImGuiSliderFlags flags = ImGuiSliderFlags_NoRoundToFormat;
        const char *fs = "%.3f";
        bool transform_updated = false;

        ImGui::Text("Position:");
        ImGui::SameLine();
        if (ImGui::DragFloat3("##pos", (float *)&node_ui_transform.pos, 0.05, 0, 0, fs, flags) ||
            ImGui::IsItemDeactivated()) {
            transform_updated = true;
        }

        /* FIXME: y axis value is initially displayed as -0 for some reason */
        ImGui::Text("Rotation:");
        ImGui::SameLine();
        if (ImGui::DragFloat3("##rot", (float *)&node_ui_transform.rot_euler_degrees, 1, 0, 0, fs, flags) ||
            ImGui::IsItemDeactivated()) {
            node_ui_transform = node_ui_transform.normalize();
            transform_updated = true;
        }

        ImGui::Text("Scale:");
        ImGui::SameLine();
        if (ImGui::DragFloat("##scale", (float *)&node_ui_transform.scale, 0.05, SCALE_MIN, SCALE_MAX, fs, flags) ||
            ImGui::IsItemDeactivated()) {
            transform_updated = true;
        }

        if (transform_updated && !selection_changed && !shown_node_transform_manipulated) {
            changed = true;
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

    void show_shape_id() {
        obj::ShapeRegistry &reg = obj::get_shape_registry();

        ImGui::Text("Shape:");
        if (ImGui::BeginCombo("##shape_id", reg.get_shape(node_shape_id).data.visible_name.c_str())) {
            const auto &shapes = reg.get_shapes();

            for (const auto &[_, shape] : shapes) {
                static_assert(std::is_same_v<obj::ShapeId, uint32_t>, "ShapeId must be uint32_t!");
                ImGui::PushID(((void *)(intptr_t)shape->id));

                const bool is_selected = shape->id == node_shape_id;

                if (ImGui::Selectable(shape->data.visible_name.c_str(), is_selected) && !is_selected) {
                    node_shape_id = shape->id;
                    node_attr0 = shape->data.attr0_default;
                    changed = true;
                }

                if (is_selected)
                    ImGui::SetItemDefaultFocus();

                ImGui::PopID();
            }

            ImGui::EndCombo();
        }
    }

    /* TODO: make shape parameters be defined in shape.json and show them instead of attr0 */
    void show_attributes() {
        ImGui::Text("Operation smoothness:");
        if (ImGui::DragFloat4("##attr0", (float *)&node_attr0, 0.01, 0, 0, "%.3f", ImGuiSliderFlags_NoRoundToFormat)) {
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
            .transform = node_ui_transform.get_uniform_transform(),
            .op = node_op,
            .op_factor = node_op_factor,
            .shape_id = node_shape_id,
            .attr0 = node_attr0,
        };
    }
};

static ObjectProperties object_properties;

/* TODO: maybe add moving/rotating camera as an object in space (and previewing it's view) */
/* TODO: make this part of the saved project configuration, like object properties */
struct RenderProperties {
    glm::ivec2 resolution = RENDER_RESOLUTION_DEFAULT; /* TODO: use */

    void show() {
        ImGui::Text("Resolution:");
        ImGui::SameLine();
        ImGui::DragInt2("##resolution", (int *)&resolution, 1.0f, RENDER_RESOLUTION_DIM_MIN, RENDER_RESOLUTION_DIM_MAX,
                        "%d px");
    }
};

static RenderProperties render_properties;

static void show_inspector_tab() {
    if (ImGui::BeginTabBar("##inspector_tab_bar")) {
        if (ImGui::BeginTabItem("Object")) {
            object_properties.show();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Render")) {
            render_properties.show();
            ImGui::EndTabItem();
        }

        ImGui::EndTabBar();
    }
}

/* TODO: maybe define minimum width for columns */
static void show_main_layout() {
    /* ImGuiTableFlags_Resizable forces ImGuiTableFlags_BordersInnerV even if it is not present */
    ImGuiTableFlags table_flags =
        ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_Resizable | ImGuiTableFlags_BordersInnerV;

    /* handle selected node being deleted, e.g. when loading project */
    if (!selected_node.exists()) {
        selected_node = obj::NodeRef::null();
    }

    if (ImGui::BeginTable("main_layout", 3, table_flags)) {
        ImGui::TableSetupColumn("column_objects_tab", ImGuiTableColumnFlags_WidthFixed, 250);
        ImGui::TableSetupColumn("column_viewport", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("column_inspector_tab", ImGuiTableColumnFlags_WidthFixed, 250);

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
            if (ImGui::BeginChild("Object properties###inspector_tab", ImVec2(0, 0))) {
                show_inspector_tab(); /* depends on show_objects_tab() */
            }
            ImGui::EndChild();
        }
        ImGui::EndTable();
    }
}

enum class NativeDialogResult {
    OK,
    CANCEL,
    ERROR,
};

static NativeDialogResult handle_nfd_result(nfdresult_t result, const NFD::UniquePath &nfd_path, std::string &path,
                                            std::string &error) {
    switch (result) {
    case NFD_ERROR: {
        const char *nfd_error = NFD::GetError();
        error = (nfd_error == NULL ? "Unknown error" : nfd_error);
        return NativeDialogResult::ERROR;
    }
    case NFD_OKAY:
        path = nfd_path.get();
        return NativeDialogResult::OK;
    case NFD_CANCEL:
        return NativeDialogResult::CANCEL;

    default:
        error = std::format("Unknown result code: {}", (int)result);
        return NativeDialogResult::ERROR;
    }
}

/* blocks and waits for user input */
static NativeDialogResult show_native_dialog_project_load(std::string &path, std::string &error) {
    constexpr std::array filters = {
        nfdfilteritem_t{"March project", "march"},
    };

    NFD::UniquePath nfd_path;
    nfdresult_t result = NFD::OpenDialog(nfd_path, filters.data(), filters.size());

    return handle_nfd_result(result, nfd_path, path, error);
}

/* blocks and waits for user input */
/* warns if file already exists (at least on Windows) */
static NativeDialogResult show_native_dialog_project_save_as(std::string &path, std::string &error) {
    constexpr std::array filters = {
        nfdfilteritem_t{"March project", "march"},
    };

    NFD::UniquePath nfd_path;
    nfdresult_t result = NFD::SaveDialog(nfd_path, filters.data(), filters.size());

    return handle_nfd_result(result, nfd_path, path, error);
}

/* blocks and waits for user input */
/* warns if file already exists (at least on Windows) */
static NativeDialogResult show_native_dialog_render_image_destination(std::string &path, std::string &error) {
    constexpr std::array filters = {
        nfdfilteritem_t{"PNG", "png"},
    };

    NFD::UniquePath nfd_path;
    nfdresult_t result = NFD::SaveDialog(nfd_path, filters.data(), filters.size());

    return handle_nfd_result(result, nfd_path, path, error);
}

static void handle_project_save_as() {
    std::string path, dialog_error;
    NativeDialogResult dialog_ret = show_native_dialog_project_save_as(path, dialog_error);

    if (dialog_ret == NativeDialogResult::ERROR) {
        MR_LOG_ERROR("Failed to show project save as dialog: %s", dialog_error.data());
        return;
    }

    if (dialog_ret == NativeDialogResult::CANCEL) {
        MR_LOG_DEBUG("Project save as canceled");
        return;
    }

    EventDataProjectSave evt_data = {
        .path = path,

        .out_status = Status::ERROR,
        .out_error = "Unknown error",
    };

    dispatch_event(EventType::PROJECT_SAVE, &evt_data);

    /* TODO: show errors better, especially file related ones */
    if (evt_data.out_status != Status::OK) {
        MR_LOG_ERROR("Failed to save project as: %s", evt_data.out_error.data());
    }
}

static void handle_project_save() {
    if (project::get().state == project::ProjectState::UNSAVED) {
        handle_project_save_as();
        return;
    }

    EventDataProjectSave evt_data = {
        .path = "",

        .out_status = Status::ERROR,
        .out_error = "Unknown error",
    };

    dispatch_event(EventType::PROJECT_SAVE, &evt_data);

    /* TODO: show errors better, especially file related ones */
    if (evt_data.out_status != Status::OK) {
        MR_LOG_ERROR("Failed to save project: %s", evt_data.out_error.data());
    }
}

/* TODO: maybe save/load viewport camera transform (also reset to default on "New project") */
static void handle_project_load() {
    /* TODO: if project is unsaved, ask for confirmation */

    std::string path, dialog_error;
    NativeDialogResult dialog_ret = show_native_dialog_project_load(path, dialog_error);

    if (dialog_ret == NativeDialogResult::ERROR) {
        MR_LOG_ERROR("Failed to show project load dialog: %s", dialog_error.data());
        return;
    }

    if (dialog_ret == NativeDialogResult::CANCEL) {
        MR_LOG_DEBUG("Project load canceled");
        return;
    }

    EventDataProjectLoad evt_data = {
        .path = path,

        .out_status = Status::ERROR,
        .out_error = "Unknown error",
    };

    dispatch_event(EventType::PROJECT_LOAD, &evt_data);

    /* TODO: show errors better, especially file related ones */
    if (evt_data.out_status != Status::OK) {
        MR_LOG_ERROR("Failed to load project: %s", evt_data.out_error.data());
    }
}

static void handle_project_new() {
    /* TODO: if project is unsaved, ask for confirmation */
    dispatch_event(EventType::PROJECT_NEW, NULL);
}

static void handle_shapes_reload() {
    /* TODO: if project is unsaved, ask for confirmation */
    EventDataProjectReload evt_data = {
        .out_status = Status::ERROR,
        .out_error = "Unknown error",
    };

    dispatch_event(EventType::PROJECT_RELOAD, &evt_data);

    if (evt_data.out_status != Status::OK) {
        /* TODO: show errors better */
        MR_LOG_ERROR("Failed to load project: %s", evt_data.out_error.data());
    }
}

static void handle_render_image() {
    std::string path, dialog_error;
    NativeDialogResult dialog_ret = show_native_dialog_render_image_destination(path, dialog_error);

    if (dialog_ret == NativeDialogResult::ERROR) {
        MR_LOG_ERROR("Failed to show render image destination dialog: %s", dialog_error.data());
        return;
    }

    if (dialog_ret == NativeDialogResult::CANCEL) {
        MR_LOG_DEBUG("Render image canceled");
        return;
    }

    EventDataRenderImage evt_data = {
        .path = path,

        .out_status = Status::ERROR,
        .out_error = "Unknown error",
    };

    dispatch_event(EventType::RENDER_IMAGE, &evt_data);

    /* TODO: show errors better, especially file related ones */
    if (evt_data.out_status != Status::OK) {
        MR_LOG_ERROR("Failed to render image: %s", evt_data.out_error.data());
    }
}

/* TODO: add fullscreen toggle */
static void show_menu_bar() {
    if (ImGui::BeginMenu("File")) {
        if (ImGui::MenuItem("New project")) {
            handle_project_new();
        }

        if (ImGui::MenuItem("Load project...")) {
            handle_project_load();
        }

        if (ImGui::MenuItem("Save project")) {
            handle_project_save();
        }

        if (ImGui::MenuItem("Save project as...")) {
            handle_project_save_as();
        }

        if (ImGui::MenuItem("Reload project", NULL, false, project::get().state != project::ProjectState::UNSAVED)) {
            handle_shapes_reload();
        }

        if (ImGui::MenuItem("Settings")) {
            settings_manager.open();
        }

        if (ImGui::MenuItem("Quit")) {
            state.from.open = false;
        }

        /* TODO: more options */

        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("Render")) {
        if (ImGui::MenuItem("Render image")) {
            handle_render_image();
        }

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
        settings_manager.show();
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

    rlImGuiEnd();
}

EditorState *get_state() {
    return &state;
}

} // namespace mr::ui
