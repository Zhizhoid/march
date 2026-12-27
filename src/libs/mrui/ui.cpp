#include <mrui.hpp>

#include "popup.hpp"
#include "render_properties.hpp"
#include "scheduled.hpp"
#include "ui.hpp"

#include <ImGuizmo.h>
#include <array>
#include <cassert>
#include <cstdint>
#include <functional>
#include <imgui.h>
#include <imgui_internal.h>
#include <imgui_stdlib.h>
#include <limits>
#include <mrcommon.hpp>
#include <mrlogs.hpp>
#include <mrmath.hpp>
#include <mrobj.hpp>
#include <mrproject.hpp>
#include <mrsettings.hpp>
#include <rlImGui.h>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

/* TODO: maybe add selectable color theme */
/* TODO: use different font */
/* TODO: customize styles */
/* TODO: add shortcuts to various actions */
/* TODO: add shortcuts moving/scaling/rotating */
/* TODO: maybe add holding Alt to temporarily make every object operation union (to be able to select them) */
/* TODO: maybe add some shortcut for selecting parent scene (to be able to select scenes without touching the tree) */
/* TODO: add copying/duplicating nodes (deep copy), also shortcuts for that */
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

constexpr const char *DND_OBJ_TREE_NODE = "DND_OBJ_TREE_NODE";

static EditorState state;
static editor_settings::SettingsManager settings_manager;
static RenderProperties render_properties;

Status dispatch_event(EventType type, void *data) {
    if (state.to.event_handler_cb != NULL) {
        return state.to.event_handler_cb(type, data);
    } else {
        MR_LOG_ERROR("Event handler is not set!");
        return Status::ERROR;
    }
}

void commit() {
    dispatch_event(EventType::UB_COMMIT, NULL);
}

static void init_state() {
    state.to.event_handler_cb = NULL;
    state.to.window_should_close = false;

    state.from.open = true;
}

static void init_theme() {
    ImGuiStyle &style = ImGui::GetStyle();

    ImGuiStyle style_classic;
    ImGui::StyleColorsClassic(&style_classic);

    style.Colors[ImGuiCol_ModalWindowDimBg] = style_classic.Colors[ImGuiCol_ModalWindowDimBg];
}

/* raylib InitWindow must already be called before this function */
void init() {
    rlImGuiSetup(true);
    init_theme();
    NFD::Init();

    ImGui::GetIO().IniFilename = NULL;

    init_state();
    settings_manager.init(&state.from.settings);
    render_properties.init();
}

void deinit() {
    NFD::Quit();
    rlImGuiShutdown();
}

/* returned prev_child may be null() */
static std::pair<obj::SceneRef, obj::NodeRef> get_target_parent_and_prev_child_by_selected_node(obj::NodeRef node) {
    obj::SceneRef parent;
    obj::NodeRef prev_child;

    if (!node.exists()) {
        parent = obj::SceneRef(obj::get_root_node_id());
        prev_child = parent.get_last_child();
    } else if (node->type == obj::NodeType::SCENE) {
        parent = obj::SceneRef(node);
        prev_child = parent.get_last_child();
    } else {
        parent = node.get_parent();
        prev_child = node;
    }

    return {parent, prev_child};
}

/* TODO: add multi-selection */
obj::NodeRef selected_node = obj::NodeRef::null();

class DNDDrawer {
  public:
    static constexpr float DND_TARGET_OUTLINE_THICKNESS = 2.0;

    struct DrawData {
        ImRect draw_rect;
        bool is_line;
    };

    void begin() {
        draw_vec.clear();
    }

    void push(const DrawData &data) {
        draw_vec.push_back(data);
    }

    void end() {
        for (const auto &[draw_rect, is_line] : draw_vec) {
            ImDrawList *draw_list = ImGui::GetWindowDrawList();
            if (is_line) {
                draw_list->AddLine(draw_rect.Min, draw_rect.Max, ImGui::GetColorU32(ImGuiCol_DragDropTarget),
                                   DND_TARGET_OUTLINE_THICKNESS);
            } else {
                draw_list->AddRect(draw_rect.Min, draw_rect.Max, ImGui::GetColorU32(ImGuiCol_DragDropTarget), 0, 0,
                                   DND_TARGET_OUTLINE_THICKNESS);
            }
        }
    }

  private:
    std::vector<DrawData> draw_vec;
};

DNDDrawer dnd_drawer;

/* TODO: maybe handle objects with missing shapes */
struct ObjectTree {
  private:
    static constexpr float NODE_FRAME_PADDING = 3.0;
    static constexpr float PRE_NODE_GAP_DND_TARGET_HOVER_AREA_HEIGHT = 10.0;
    static constexpr float DND_AREA_PADDING = 5.0f;

    obj::NodeRef node_to_delete = obj::NodeRef::null();

  public:
    void show() {
        ImGuiStyle &style = ImGui::GetStyle();
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(style.ItemSpacing.x, 0.0f));

        show_scene_children(obj::SceneRef(obj::get_root_node_id()));

        ImGui::PopStyleVar();

        ImGui::Separator();

        /* clicked outside of any node */
        if (ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows) && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            selected_node = obj::NodeRef::null();
        }

        ImVec2 empty_space_after_size = ImGui::GetContentRegionAvail();
        empty_space_after_size.y = glm::max(empty_space_after_size.y, 60.0f);
        show_empty_space_after(empty_space_after_size);

        if (node_to_delete.exists()) {
            if (selected_node == node_to_delete) {
                selected_node = obj::NodeRef::null();
            }

            EventDataNodeDelete evt_data = {
                .node = node_to_delete,
            };

            if (dispatch_event(EventType::NODE_DELETE, &evt_data) == Status::OK)
                commit();

            node_to_delete = obj::NodeRef::null();
        }
    }

    void handle_delete_active_node() {
        if (selected_node.exists()) {
            schedule_node_delete(selected_node);
        }
    }

  private:
    void show_empty_space_after(ImVec2 size) {
        /* draw child window so that it affects scroll if there are a lot of nodes */
        if (ImGui::BeginChild("##empty_space_after", size, 0, ImGuiWindowFlags_NoBackground)) {
            ImVec2 pos = ImGui::GetCursorScreenPos();
            ImVec2 avail = ImGui::GetContentRegionAvail();

            /* left, right, down (not up) */
            float padding_lrd = glm::min(DND_AREA_PADDING, glm::min(avail.x, avail.y) / 2);

            ImRect hover_rect = ImRect(pos, ImVec2(pos.x + avail.x, pos.y + avail.y));
            ImRect draw_rect = ImRect(ImVec2(pos.x + padding_lrd, pos.y),
                                      ImVec2(pos.x + avail.x - padding_lrd, pos.y + avail.y - padding_lrd));

            show_node_dnd_target_area("##dnd_target_empty_space", obj::NodeRef::null(), false, hover_rect, draw_rect);
        }
        ImGui::EndChild();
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
                                   ImGuiTreeNodeFlags_DrawLinesToNodes | ImGuiTreeNodeFlags_FramePadding;

        if (node == selected_node) {
            flags |= ImGuiTreeNodeFlags_Selected;
        }

        if (node->type == obj::NodeType::OBJECT) {
            flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen | ImGuiTreeNodeFlags_Bullet;
        }

        helpers::PushID_u32(obj::get_gen(node->id));

        show_pre_node_dnd_target_area(node);

        ImGuiStyle &style = ImGui::GetStyle();
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(style.FramePadding.x, NODE_FRAME_PADDING));

        bool is_open_scene =
            ImGui::TreeNodeEx("##node", flags, "%s", node->name.c_str()) && node->type == obj::NodeType::SCENE;

        ImGui::PopStyleVar();

        if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceNoHoldToOpenOthers)) {
            ImGui::SetDragDropPayload(DND_OBJ_TREE_NODE, &node->id, sizeof(obj::NodeId));
            ImGui::EndDragDropSource();
        }

        show_in_node_dnd_target_area(node);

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

        helpers::PopID_u32();
    }

    void show_in_node_dnd_target_area(obj::NodeRef node) {
        ImVec2 pos = ImGui::GetItemRectMin();
        ImVec2 size = ImGui::GetItemRectSize();

        float padding_x = glm::min(DND_AREA_PADDING, size.x);

        ImRect hover_rect = ImRect(pos, ImVec2(pos.x + size.x, pos.y + size.y));
        ImRect draw_rect = ImRect(ImVec2(pos.x + padding_x, pos.y), ImVec2(pos.x + size.x - padding_x, pos.y + size.y));

        show_node_dnd_target_area("##dnd_target_node", node, false, hover_rect, draw_rect, false);
    }

    void show_pre_node_dnd_target_area(obj::NodeRef node) {
        ImVec2 hover_pos = ImVec2(ImGui::GetWindowPos().x, ImGui::GetCursorScreenPos().y);
        float hover_width = ImGui::GetWindowWidth();
        float extend = PRE_NODE_GAP_DND_TARGET_HOVER_AREA_HEIGHT / 2;

        ImRect hover_rect =
            ImRect(ImVec2(hover_pos.x, hover_pos.y - extend), ImVec2(hover_pos.x + hover_width, hover_pos.y + extend));

        ImVec2 draw_pos = ImGui::GetCursorScreenPos();
        float draw_width = ImGui::GetContentRegionAvail().x;
        float padding_r = glm::min(DND_AREA_PADDING, draw_width);

        ImRect draw_rect = ImRect(draw_pos, ImVec2(draw_pos.x + draw_width - padding_r, draw_pos.y));

        show_node_dnd_target_area("##dnd_target_before_node", node, true, hover_rect, draw_rect, true);
    }

    void show_node_dnd_target_area(const char *label, obj::NodeRef node, bool drop_before, ImRect hover_rect,
                                   ImRect draw_rect, bool is_line = false) {
        /* WARNING: imgui_internal.h API! */
        if (ImGui::BeginDragDropTargetCustom(hover_rect, ImGui::GetID(label))) {
            ImGuiDragDropFlags flags =
                ImGuiDragDropFlags_AcceptBeforeDelivery | ImGuiDragDropFlags_AcceptNoDrawDefaultRect;
            const ImGuiPayload *payload;
            if ((payload = ImGui::AcceptDragDropPayload(DND_OBJ_TREE_NODE, flags)) != NULL) {
                if (payload->IsDelivery()) {
                    assert(payload->DataSize == sizeof(obj::NodeId));
                    obj::NodeRef dropped_node(*(obj::NodeId *)payload->Data);
                    handle_node_dnd(dropped_node, node, drop_before);
                } else if (payload->IsPreview()) {
                    dnd_drawer.push({draw_rect, is_line});
                }
            }
            ImGui::EndDragDropTarget();
        }
    }

    void handle_node_dnd(obj::NodeRef dropped_node, obj::NodeRef target_node, bool drop_before) {
        if (!dropped_node.exists()) {
            MR_LOG_DEBUG("Dropped node (" MR_OBJ_FS_NODE_ID ") (to " MR_OBJ_FS_NODE_ID ") no longer exists",
                         dropped_node.node_id, target_node.node_id);
            return;
        }

        MR_LOG_DEBUG("Dropped node " MR_OBJ_FS_NODE_ID " to " MR_OBJ_FS_NODE_ID " (drop_before=%d)", dropped_node->id,
                     target_node.node_id, (int)drop_before);

        obj::SceneRef parent;
        obj::NodeRef prev_child;
        if (drop_before) {
            if (!target_node.exists()) {
                MR_LOG_ERROR("DND target node (" MR_OBJ_FS_NODE_ID ") does not exist when drop_before=1",
                             target_node.node_id);
                return;
            }

            parent = target_node.get_parent();
            prev_child = target_node.get_prev_child();
        } else {
            std::tie(parent, prev_child) = get_target_parent_and_prev_child_by_selected_node(target_node);
        }

        if (parent.is_descendant_of_incl(dropped_node)) {
            MR_LOG_DEBUG("Cannot reparent node: " MR_OBJ_FS_NODE_ID " is a descendant of " MR_OBJ_FS_NODE_ID,
                         dropped_node.node_id, parent.node_id);
            return;
        }

        /* prev_child == dropped_node implies prev_child.exists() */
        if (prev_child == dropped_node) {
            prev_child = prev_child.get_prev_child();
        }

        EventDataNodeReparent evt_data = {
            .node = dropped_node,
            .parent = parent,
            .prev_child = prev_child,

            .out_error = "Unknown error",
        };

        scheduled::push([evt_data] mutable { //
            if (dispatch_event(EventType::NODE_REPARENT, &evt_data) == Status::OK) {
                commit();
            } else {
                popup::msg::push(popup::msg::Level::ERROR, "Cannot reparent node: %s", evt_data.out_error.c_str());
            }
        });
    }

    void schedule_node_delete(obj::NodeRef node) {
        node_to_delete = node;
    }
};

static ObjectTree object_tree;

static void try_add_node(obj::NodeType node_type, std::string_view node_name) {
    auto [parent, prev_child] = get_target_parent_and_prev_child_by_selected_node(selected_node);

    EventDataNodeCreate evt_data{
        .node_type = node_type,
        .node_name = node_name,
        .parent = parent,
        .prev_child = prev_child,

        .out_new_node = obj::NodeRef::null(),
        .out_error = "Unknown error",
    };

    if (dispatch_event(EventType::NODE_CREATE, &evt_data) == Status::OK) {
        commit();
        selected_node = evt_data.out_new_node;
    } else {
        popup::msg::push(popup::msg::Level::ERROR, "Cannot create node: %s", evt_data.out_error.c_str());
    }
}

static void show_objects_tab() {
    dnd_drawer.begin();

    /* TODO: show icons instead of labels and show action names in via ImGui::SetItemTooltip */
    /* TODO: add padding, center buttons, other style fixes */
    if (ImGui::BeginChild("object_actions", ImVec2(0, 25))) {
        if (ImGui::Button("Add object")) {
            obj::NodeType node_type = obj::NodeType::OBJECT;
            std::string_view node_name = "Object"; /* FIXME: placeholder, changed based on type and maybe increment */

            try_add_node(node_type, node_name);
        }

        ImGui::SameLine();

        if (ImGui::Button("Add scene")) {
            obj::NodeType node_type = obj::NodeType::SCENE;
            std::string_view node_name = "Scene"; /* FIXME: placeholder, maybe increment */

            try_add_node(node_type, node_name);
        }
    }
    ImGui::EndChild();

    if (ImGui::BeginChild("object_tree", ImVec2(0, 0))) {
        object_tree.show();
    }
    ImGui::EndChild();

    dnd_drawer.end();
}

static void draw_checker_pattern(ImDrawList *draw_list, ImVec2 im_pos, ImVec2 im_size) {
    constexpr float CELL_SIZE = 64.0f;
    constexpr std::array colors{
        ImColor(128, 128, 128),
        ImColor(204, 204, 204),
    };

    glm::vec2 vpos = helpers::ImVec2_to_vec2(im_pos);
    glm::vec2 vend = vpos + helpers::ImVec2_to_vec2(im_size);

    for (int iy = 0;; iy++) {
        glm::vec2 p;
        p.y = vpos.y + iy * CELL_SIZE;
        if (p.y >= vend.y)
            break;

        for (int ix = 0;; ix++) {
            p.x = vpos.x + ix * CELL_SIZE;
            if (p.x >= vend.x)
                break;

            glm::vec2 p2 = glm::min(p + CELL_SIZE, vend);
            draw_list->AddRectFilled(helpers::vec2_to_ImVec2(p), helpers::vec2_to_ImVec2(p2), colors[(iy + ix) & 1]);
        }
    }
}

static void draw_render_texture_fit(RenderTexture2D *texture) {
    ImVec2 pos = ImGui::GetCursorScreenPos();
    ImVec2 avail = ImGui::GetContentRegionAvail();

    draw_checker_pattern(ImGui::GetWindowDrawList(), pos, avail);
    rlImGuiImageRenderTextureFit(texture, true);
}

/* TODO: add toggling orthgonal/perspective */
/* TODO: maybe add setting camera parameters directly (as numbers) */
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

    bool node_guizmo_using_stored = false;
    bool node_dirty = false;

  public:
    /* if node was changed (pos, rot or scale) this frame by the viewport, */
    /* stores a reference to it, otherwise equals NodeRef::null() */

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

        Status ret = dispatch_event(EventType::VIEWPORT_RENDER, &evt_data);
        RenderTexture2D *viewport_texture = evt_data.out_viewport_texture;

        if (ret == Status::OK) {
            draw_render_texture_fit(viewport_texture);
        } else {
            ImGui::TextWrapped("Viewport texture is not available: %s", evt_data.out_error.c_str());
        }
    }

    void show_guizmos_and_handle_viewport_interaction() {
        /* don't draw guizmos or handle viewport interaction if a modal popup is open */
        /* WARNING: imgui_internal.h API! */
        if (ImGui::GetTopMostPopupModal() != NULL)
            return;

        ImVec2 window_pos = ImGui::GetWindowPos();
        ImVec2 window_size = ImGui::GetWindowSize();

        ImGuizmo::SetDrawlist();
        ImGuizmo::SetRect(window_pos.x, window_pos.y, window_size.x, window_size.y);

        bool is_manipulating_node = show_node_manipulate_guizmo();

        if (!show_view_guizmo(window_pos, window_size, is_manipulating_node) && !is_manipulating_node) {
            handle_camera_mouse(window_size);
        }

        /* TODO: maybe not allow selecting if currently moving camera? */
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
        evt_data.node = node;
        evt_data.upd_flags = EventDataNodeUpdate::FLAG_TRANSFORM;
        evt_data.transform = math::UniformTransform(m_local);

        /* assume update always succeeds (only fails if node does not exist) */
        dispatch_event(EventType::NODE_UPDATE, &evt_data);
    }

    /* returns wherther the guizmo is being used (not whether node transform is updated) */
    bool show_node_manipulate_guizmo() {
        obj::NodeRef node = selected_node;

        if (!node.exists()) {
            if (node_dirty) {
                commit();
            }

            node_dirty = false;
            node_guizmo_using_stored = false;

            return false;
        }

        /* TODO: make operation and mode selectable, ImGuizmo::LOCAL should be fine now that scaling is uniform */
        /* TODO: maybe vendor/fork ImGuizmo and add ability to have only the uniform scaling guizmo */
        ImGuizmo::OPERATION operation = ImGuizmo::TRANSLATE | ImGuizmo::ROTATE;
        ImGuizmo::MODE mode = ImGuizmo::WORLD;

        glm::mat4 m = node->get_model_global();

        /* TODO: add snapping */
        /* FIXME: while rotating around 1 axis the other 2 change, maybe do something about this */

        bool changed = ImGuizmo::Manipulate((float *)&view, (float *)&proj, operation, mode, (float *)&m);
        bool is_using = ImGuizmo::IsUsing();

        if (changed) {
            set_node_matrix(node, m);
            node_dirty = true;
        }

        if (node_guizmo_using_stored && !is_using && node_dirty) {
            commit();
            node_dirty = false;
        }

        node_guizmo_using_stored = is_using;

        return is_using;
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

        if (!ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows))
            return;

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
    obj::NodeRevision shown_revision = obj::NODE_REVISION_INVALID;

    std::string node_name_str;
    NodeUiTransform node_ui_transform;
    obj::NodeOperation node_op;
    float node_op_factor;
    obj::ShapeId node_shape_id;
    glm::vec4 node_color;
    glm::vec4 node_attr0;

    bool node_color_was_popup_open = false;

    bool _changed = false;     /* should send update this frame */
    bool _need_commit = false; /* should send commit & clear _dirty this frame */
    bool _dirty = false;       /* should send update & commit if selection_changed */

  public:
    /* TODO: add padding, other style fixes */
    void show() {
        bool selection_changed = shown_node != selected_node;

        if (selection_changed) {
            obj::NodeRef prev_shown_node = shown_node;
            shown_node = selected_node;

            shown_revision = obj::NODE_REVISION_INVALID;

            /* previously shown node might already be deleted */
            if (_dirty && prev_shown_node.exists()) {
                MR_LOG_DEBUG("Updating node because another node is selected (node_id = " MR_OBJ_FS_NODE_ID ")",
                             prev_shown_node->id);

                EventDataNodeUpdate evt_data = get_upd_event_data(prev_shown_node);
                /* assume update always succeeds (only fails if node does not exist) */
                dispatch_event(EventType::NODE_UPDATE, &evt_data);
                commit();
            }

            if (!shown_node.exists()) {
                /* reset JIC */
                node_name_str = "";
                node_ui_transform = NodeUiTransform();
                node_op = obj::NodeOperation::NONE;
                node_op_factor = 0;
                node_shape_id = obj::SHAPE_ID_NULL;
                node_color = {};
                node_attr0 = {};
            }

            _dirty = false;
        }

        if (!shown_node.exists()) {
            ImGui::TextWrapped("Nothing is selected");
            ImGui::SetItemTooltip("Select something to view its properties");
            return;
        }

        /* TODO: is ImGui::ClearActiveID() after each field needed? */
        bool changed_external = !selection_changed && shown_revision != shown_node->revision;

        if (selection_changed || changed_external) {
            if (changed_external) {
                MR_LOG_TRACE("Updating stored object properties because revision changed (" MR_OBJ_FS_NODE_REVISION
                             " -> " MR_OBJ_FS_NODE_REVISION ")",
                             shown_revision, shown_node->revision);
            }

            shown_revision = shown_node->revision;

            node_name_str = shown_node->name;
            node_ui_transform = NodeUiTransform(shown_node->get_transform());
            node_op = shown_node->op;
            node_op_factor = shown_node->op_factor;

            if (shown_node->type == obj::NodeType::OBJECT) {
                node_shape_id = shown_node->data.object.shape_id;
                node_color = shown_node->data.object.color;
                node_attr0 = shown_node->data.object.attr0;
            }
        }

        _changed = false;
        _need_commit = false;

        helpers::PushID_u32(obj::get_gen(shown_node->id));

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
            show_color();
            ImGui::Separator();
            show_attributes();
        }

        helpers::PopID_u32();

        if (_changed) {
            /* shown must exist, no need to check */
            EventDataNodeUpdate evt_data = get_upd_event_data(shown_node);
            /* assume update always succeeds (only fails if node does not exist) */
            dispatch_event(EventType::NODE_UPDATE, &evt_data);
            shown_revision = shown_node->revision;
        }

        if (_need_commit) {
            commit();
            _dirty = false;
        }
    }

  private:
    void upd_weak() {
        _changed = true;
        _dirty = true;
    }

    void upd_strong() {
        _changed = true;
        _dirty = true;
        _need_commit = true;
    }

    /* do not apply update right away but mark dirty so that update is not lost on changed selection */
    void no_upd_dirty() {
        _dirty = true;
    }

    void no_upd_commit() {
        _need_commit = true;
    }

    void show_type() {
        ImGui::Text("Type:");
        ImGui::SameLine();
        ImGui::Text(shown_node->type == obj::NodeType::OBJECT ? "Object" : "Scene");
    }

    void show_name() {
        ImGui::Text("Name:");
        ImGui::SameLine();
        if (ImGui::InputText("##input_name", &node_name_str)) {
            no_upd_dirty();
        }

        if (ImGui::IsItemDeactivatedAfterEdit()) {
            upd_strong();
        }
    }

    void show_transform() {
        ImGuiSliderFlags flags = ImGuiSliderFlags_NoRoundToFormat;
        const char *fs = "%.3f";

        ImGui::Text("Position:");
        ImGui::SameLine();
        if (ImGui::DragFloat3("##pos", (float *)&node_ui_transform.pos, 0.05, 0, 0, fs, flags)) {
            upd_weak();
        }

        if (ImGui::IsItemDeactivatedAfterEdit()) {
            no_upd_commit();
        }

        /* FIXME: y axis value is initially displayed as -0 for some reason */
        ImGui::Text("Rotation:");
        ImGui::SameLine();
        if (ImGui::DragFloat3("##rot", (float *)&node_ui_transform.rot_euler_degrees, 1, 0, 0, fs, flags)) {
            node_ui_transform = node_ui_transform.normalize();
            upd_weak();
        }

        if (ImGui::IsItemDeactivatedAfterEdit()) {
            no_upd_commit();
        }

        ImGui::Text("Scale:");
        ImGui::SameLine();
        if (ImGui::DragFloat("##scale", (float *)&node_ui_transform.scale, 0.05, SCALE_MIN, SCALE_MAX, fs, flags)) {
            upd_weak();
        }

        if (ImGui::IsItemDeactivatedAfterEdit()) {
            no_upd_commit();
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

            bool is_selected = node_op == op;

            if (helpers::ToggleButton(label, is_selected, ImVec2(0, 0), true) && !is_selected) {
                node_op = op;
                upd_strong();
            }

            if (i != ops.size() - 1)
                ImGui::SameLine();
        }
    }

    void show_op_factor() {
        /* TODO: maybe reset value on double-click? */
        ImGui::Text("Operation smoothness:");
        if (ImGui::DragFloat("##op_factor", &node_op_factor, 0.01, 0, 1, "%.3f", ImGuiSliderFlags_NoRoundToFormat)) {
            upd_weak();
        }

        if (ImGui::IsItemDeactivatedAfterEdit()) {
            no_upd_commit();
        }
    }

    void show_shape_id() {
        obj::ShapeRegistry &reg = obj::get_shape_registry();

        ImGui::Text("Shape:");
        if (ImGui::BeginCombo("##shape_id", reg.get_shape(node_shape_id).data.visible_name.c_str())) {
            /* get shapes ordered by key for consistent ordering in ui */
            const auto &shapes = reg.get_map_key_shape();

            for (const auto &[_, shape] : shapes) {
                static_assert(std::is_same_v<obj::ShapeId, uint32_t>, "ShapeId must be uint32_t!");
                helpers::PushID_u32(shape->id);

                const bool is_selected = shape->id == node_shape_id;

                std::string shown_name = shape->data.visible_name;
                if (shape->id == reg.get_default_shape())
                    shown_name += " (default)";

                if (ImGui::Selectable(shown_name.c_str(), is_selected) && !is_selected) {
                    node_shape_id = shape->id;
                    node_attr0 = shape->data.attr0_default;
                    upd_strong();
                }

                ImGui::SetItemTooltip("%s", shape->data.key.c_str());

                if (is_selected)
                    ImGui::SetItemDefaultFocus();

                helpers::PopID_u32();
            }

            ImGui::EndCombo();
        }
    }

    void show_color() {
        ImGui::Text("Object color");
        ImGui::SameLine();

        const char *popup_label = "Object color##color_popup";

        if (ImGui::ColorButton("Background ##color_button", helpers::vec4_to_ImVec4(node_color),
                               ImGuiColorEditFlags_None, ImVec2(50, 0))) {
            ImGui::OpenPopup(popup_label);
        }

        bool is_popup_open;

        if ((is_popup_open = ImGui::BeginPopup(popup_label))) {
            ImGui::TextUnformatted("Object color");
            ImGui::Separator();

            /* even though only RGB components are needed, (float *)&node_color is still valid */
            if (ImGui::ColorPicker3("##color_picker", (float *)&node_color)) {
                node_color.a = 1.0f;
                upd_weak();
            }
            ImGui::EndPopup();
        }

        if (node_color_was_popup_open && !is_popup_open) {
            no_upd_commit();
        }

        node_color_was_popup_open = is_popup_open;
    }

    /* TODO: make shape parameters be defined in shape.json and show them instead of attr0 */
    void show_attributes() {
        ImGui::Text("Attribute 0:");
        if (ImGui::DragFloat4("##attr0", (float *)&node_attr0, 0.01, 0, 0, "%.3f", ImGuiSliderFlags_NoRoundToFormat)) {
            upd_weak();
        }

        if (ImGui::IsItemDeactivatedAfterEdit()) {
            no_upd_commit();
        }
    }

    EventDataNodeUpdate get_upd_event_data(obj::NodeRef node) {
        return EventDataNodeUpdate{
            .node = node,

            .upd_flags = EventDataNodeUpdate::FLAGS_ALL,

            .name = node_name_str,
            .transform = node_ui_transform.get_uniform_transform(),
            .op = node_op,
            .op_factor = node_op_factor,
            .shape_id = node_shape_id,
            .color = node_color,
            .attr0 = node_attr0,
        };
    }
};

static ObjectProperties object_properties;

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

static void handle_undo() {
    scheduled::push([] {
        /* don't handle error in any special way */
        dispatch_event(EventType::UB_UNDO, NULL);
    });
}

static void handle_redo() {
    scheduled::push([] {
        /* don't handle error in any special way */
        dispatch_event(EventType::UB_REDO, NULL);
    });
}

static void handle_shortcuts() {
    if (ImGui::Shortcut(ImGuiKey_Delete)) {
        object_tree.handle_delete_active_node();
    }

    if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_S)) {
        handle_project_save();
    }

    if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_S)) {
        handle_project_save_as();
    }

    if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_Z)) {
        handle_undo();
    }

    if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_Z) || ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_Y)) {
        handle_redo();
    }
}

/* TODO: maybe define minimum width for columns */
static void show_main_layout() {
    /* If the selected node no longer exists, it can still be brought back via undo/redo. */
    /* The desired behavior is for selection not to be returned to it after the node has been brought back. */
    /* Because of this the selection is cleared if selected node no longer exists. */
    if (!selected_node.exists()) {
        selected_node = obj::NodeRef::null();
    }

    handle_shortcuts();

    /* ImGuiTableFlags_Resizable forces ImGuiTableFlags_BordersInnerV even if it is not present */
    ImGuiTableFlags table_flags =
        ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_Resizable | ImGuiTableFlags_BordersInnerV;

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

/* blocks and waits for user input */
/* warns if file already exists (at least on Windows) */
static NativeDialogResult show_native_dialog_render_image_destination(std::string &path, std::string &error) {
    constexpr std::array filters = {
        nfdfilteritem_t{"PNG", "png"},
    };

    nfd_op_begin();
    NFD::UniquePath nfd_path;
    nfdresult_t result = NFD::SaveDialog(nfd_path, filters.data(), filters.size());
    nfd_op_end();

    return handle_nfd_result(result, nfd_path, path, error);
}

static void render_image_for_real() {
    std::string path, dialog_error;
    NativeDialogResult dialog_ret = show_native_dialog_render_image_destination(path, dialog_error);

    if (dialog_ret == NativeDialogResult::ERROR) {
        MR_LOG_ERROR("Failed to show render image destination dialog: %s", dialog_error.data());
        popup::msg::push(popup::msg::Level::ERROR, "Failed to show render image destination dialog: %s",
                         dialog_error.data());
        return;
    }

    if (dialog_ret == NativeDialogResult::CANCEL) {
        MR_LOG_DEBUG("Render image canceled");
        return;
    }

    EventDataRenderImage evt_data = {
        .path = path,

        .out_error = "Unknown error",
    };

    if (dispatch_event(EventType::RENDER_IMAGE, &evt_data) != Status::OK) {
        popup::msg::push(popup::msg::Level::ERROR, "Failed to render image: %s", evt_data.out_error.data());
    }
}

static void handle_render_image() {
    scheduled::push(render_image_for_real);
}

static void quit_for_real() {
    state.from.open = false;
}

static void handle_quit() {
    unsaved_changes_confirm_action(quit_for_real);
}

static void show_menu_bar() {
    if (ImGui::BeginMenu("File")) {
        if (ImGui::MenuItem("New project"))
            handle_project_new();

        if (ImGui::MenuItem("Load project..."))
            handle_project_load();

        if (ImGui::MenuItem("Save project"))
            handle_project_save();

        if (ImGui::MenuItem("Save project as..."))
            handle_project_save_as();

        if (ImGui::MenuItem("Reload project", NULL, false, project::get().has_location))
            handle_project_reload();

        if (ImGui::MenuItem("Settings"))
            settings_manager.open();

        if (ImGui::MenuItem("Quit"))
            handle_quit();

        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("Edit")) {
        if (ImGui::MenuItem("Undo"))
            handle_undo();

        if (ImGui::MenuItem("Redo"))
            handle_redo();

        ImGui::EndMenu();
    }

    if (ImGui::BeginMenu("Render")) {
        if (ImGui::MenuItem("Render image"))
            handle_render_image();

        ImGui::EndMenu();
    }

    /* TODO: FPS counter and other performance info */
}

static void show_main() {
    const ImGuiViewport *viewport = ImGui::GetMainViewport();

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

    if (state.to.window_should_close)
        handle_quit();

    if (ret) {
        if (ImGui::BeginMenuBar()) {
            show_menu_bar();
            ImGui::EndMenuBar();
        }

        show_main_layout();
        settings_manager.show();

        /* must be at the end, so that all actions scheduled by the popups are executed this frame */
        popup::show_popups();
    }

    ImGui::End();
}

void draw_ui() {
    scheduled::begin();
    rlImGuiBegin();

    ImGuizmo::BeginFrame();

    /* remove padding for all tables, because they are used for layout */
    ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(0, 0));
    show_main();
    ImGui::PopStyleVar();

    rlImGuiEnd();
    scheduled::end();
}

EditorState *get_state() {
    return &state;
}

} // namespace mr::ui
