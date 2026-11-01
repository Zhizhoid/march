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

#include <glm/ext/matrix_clip_space.hpp>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/matrix_transform.hpp>
#include <glm/glm.hpp>

/* TODO: maybe add selectable color theme */
/* TODO: use different font */
/* TODO: customize styles */
/* TODO: add shortcuts to various actions */
namespace mr::ui {

constexpr float VIEWPORT_INITIAL_ORBIT_RADIUS = 20.0f;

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

/* TODO: add configuring camera FOV */
/* TODO: maybe add setting camera parameters directly (as numbers) */
/* TODO: add rotating camera and changing orbit_radius by using mouse on the main part of viewport */
/* TODO: maybe fix gimbal lock in the ViewManipulate */
struct Viewport {
  private:
    float orbit_radius = VIEWPORT_INITIAL_ORBIT_RADIUS;
    glm::mat4 view = glm::mat4(           //
        glm::vec4(1, 0, 0, 0),            //
        glm::vec4(0, 1, 0, 0),            //
        glm::vec4(0, 0, 1, 0),            //
        glm::vec4(0, 0, -orbit_radius, 1) //
    );

    /* FIXME: placeholder projection matrix, should be changed (and update on resolution change) when other gizmos are
     * added */
    glm::mat4 proj = glm::perspective(45.0f, 1.0f, 0.1f, 1000.0f);

  public:
    void show() {
        show_render_texture();

        /* FIXME: there is a 1 frame lag between getting info from ViewManipulate and rendering with that info */
        show_view_guizmo();
    }

  private:
    void show_render_texture() {
        /* TODO: maybe should be multiplied by some dpi factor */
        ImVec2 viewport_resolution = ImGui::GetWindowSize();

        EventDataViewportRender evt_data{
            .viewport_width = (int)viewport_resolution.x,
            .viewport_height = (int)viewport_resolution.y,

            .camera_view = view,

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

    void show_view_guizmo() {
        ImVec2 window_pos = ImGui::GetWindowPos();
        ImVec2 window_size = ImGui::GetWindowSize();

        ImGuizmo::SetDrawlist();
        ImGuizmo::SetRect(window_pos.x, window_pos.y, window_size.x, window_size.y);

        ImVec2 guizmo_size(150, 150);
        ImVec2 guizmo_pos(window_pos.x + window_size.x - guizmo_size.x, window_pos.y);
        ImColor guizmo_bg_color = ImColor(0, 0, 0, 1);

        glm::mat4 model_dummy = glm::identity<glm::mat4>();

        ImGuizmo::ViewManipulate((float *)&view, (float *)&proj, ImGuizmo::ROTATE, ImGuizmo::WORLD,
                                 (float *)&model_dummy, orbit_radius, guizmo_pos, guizmo_size, guizmo_bg_color);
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
    bool selected_node_changed = false;

  public:
    /* TODO: add padding, other style fixes */
    void show() {
        selected_node_changed = shown_node != object_tree.selected_node;

        if (selected_node_changed) {
            obj::NodeRef prev_shown_node = shown_node;
            shown_node = object_tree.selected_node;

            /* previously shown node might already be deleted */
            if (prev_shown_node.exists()) {
                EventDataNodeUpdate evt_data;
                evt_data.node_id = prev_shown_node->id;
                fill_upd_event_data(evt_data);
                MR_LOG_DEBUG("Updating node because another node is selected (node_id = " MR_OBJ_FS_NODE_ID ")",
                             prev_shown_node->id);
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
            EventDataNodeUpdate evt_data;
            evt_data.node_id = shown_node->id;
            fill_upd_event_data(evt_data);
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
        if (ImGui::DragFloat3("##pos", (float *)&node_pos, 0.05, 0, 0, "%.3f", ImGuiSliderFlags_NoRoundToFormat)) {
            changed = true;
        } else {
            change_on_deact_if_needed();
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
        if (ImGui::IsItemDeactivated() && !selected_node_changed) {
            changed = true;
        }
    }

    void fill_upd_event_data(EventDataNodeUpdate &evt_data) {
        evt_data.name = node_name_str;
        evt_data.pos = node_pos;
        evt_data.op = node_op;
        evt_data.op_factor = node_op_factor;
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
