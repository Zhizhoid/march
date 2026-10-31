#include <mrui.hpp>

#include <array>
#include <cstdint>
#include <imgui.h>
#include <imgui_stdlib.h>
#include <mrlogs.hpp>
#include <mrobj.hpp>
#include <rlImGui.h>
#include <utility>

/* TODO: maybe add selectable color theme */
/* TODO: use different font */
/* TODO: customize styles */
/* TODO: add shortcuts to various actions */
namespace mr::ui {

EditorState state;

static void init_state() {
    state.to.get_viewport_texture_cb = NULL;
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
    obj::NodeId selected_node_id = obj::NODE_ID_NULL;
    obj::NodeId node_id_to_delete = obj::NODE_ID_NULL;

    void show() {
        show_scene_children(obj::NodeRef(obj::get_root_node_id()));
        register_shortcuts();

        if (node_id_to_delete != obj::NODE_ID_NULL) {
            if (selected_node_id == node_id_to_delete) {
                selected_node_id = obj::NODE_ID_NULL;
            }

            EventDataNodeDelete evt_data = {
                .node_id = node_id_to_delete,
            };

            dispatch_event(EventType::NODE_DELETE, &evt_data);

            node_id_to_delete = obj::NODE_ID_NULL;
        }
    }

  private:
    void register_shortcuts() {
        /* TODO: maybe this shortcut should be on the main window and not ImGuiInputFlags_RouteGlobal */
        if (ImGui::Shortcut(ImGuiKey_Delete, ImGuiInputFlags_RouteGlobal)) {
            if (selected_node_id != obj::NODE_ID_NULL)
                schedule_node_delete(selected_node_id);
        }
    }

    void show_scene_children(obj::NodeRef node) {
        obj::NodeId child_id = node->data.scene.first_child_id;

        /* TODO: maybe NodeRef should be extended to make these kinds of things cleaner? */
        while (child_id != obj::NODE_ID_NULL) {
            show_node(obj::NodeRef(child_id));
            child_id = obj::get_node(child_id).next_child_id;
        }
    }

    /* TODO: do something to make scenes easier to distinguish from nodes in the tree (e.g. bold name) */
    void show_node(obj::NodeRef node) {
        ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_OpenOnArrow |
                                   ImGuiTreeNodeFlags_OpenOnDoubleClick | ImGuiTreeNodeFlags_SpanFullWidth |
                                   ImGuiTreeNodeFlags_DrawLinesToNodes;

        if (node->id == selected_node_id) {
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
                schedule_node_delete(node->id);
            }

            if (ImGui::MenuItem("Close")) {
                ImGui::CloseCurrentPopup();
            }

            ImGui::EndPopup();
        }

        if (ImGui::IsItemFocused()) {
            selected_node_id = node->id;
        }

        if (is_open_scene) {
            show_scene_children(node);
            ImGui::TreePop();
        }
    }

    void schedule_node_delete(obj::NodeId node_id) {
        /* cannot delete right away to not mess with tree while traversing it */
        node_id_to_delete = node_id;
    }
};

ObjectTree object_tree;

static void add_node(obj::NodeType node_type, std::string_view node_name) {
    obj::NodeId selected_node_id = object_tree.selected_node_id;

    obj::NodeId parent_id;

    if (selected_node_id == obj::NODE_ID_NULL) {
        parent_id = obj::get_root_node_id();
    } else if (obj::get_node(selected_node_id).type == obj::NodeType::SCENE) {
        parent_id = object_tree.selected_node_id;
    } else {
        /* TODO: maybe use  selected_node_id as prev_child_id instead? */
        parent_id = obj::get_node(selected_node_id).parent_id;
    }

    obj::NodeId prev_child_id = obj::get_node(parent_id).data.scene.last_child_id;

    EventDataNodeCreate evt_data{
        .node_type = node_type,
        .node_name = node_name,
        .parent_id = parent_id,
        .prev_child_id = prev_child_id,
    };

    dispatch_event(EventType::NODE_CREATE, &evt_data);
}

/* TODO: add removing selection when clicked outside of the nodes */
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

static void show_viewport() {
    /* TODO: maybe should be multiplied by some dpi factor */
    ImVec2 viewport_resolution = ImGui::GetWindowSize();
    int viewport_width = (int)viewport_resolution.x;
    int viewport_height = (int)viewport_resolution.y;

    RenderTexture2D *viewport_texture = NULL;

    if (state.to.get_viewport_texture_cb != NULL) {
        viewport_texture = state.to.get_viewport_texture_cb(viewport_width, viewport_height);
    } else {
        MR_LOG_ERROR("get_viewport_texture_cb is not set!");
    }

    if (viewport_texture != NULL) {
        /* TODO: maybe fit differently, so that there is no empth space */
        rlImGuiImageRenderTextureFit(viewport_texture, true);
    } else {
        ImGui::Text("Viewport texture is not available");
    }
}

struct ObjectProperties {
    obj::NodeId shown_node_id = obj::NODE_ID_NULL;
    std::string name_str;

    /* TODO: add padding, other style fixes */
    void show() {
        bool selected_node_changed = object_tree.selected_node_id != shown_node_id;

        if (selected_node_changed) {
            obj::NodeId prev_shown_node_id = shown_node_id;
            shown_node_id = object_tree.selected_node_id;

            /* previously shown node might already be deleted */
            if (prev_shown_node_id != obj::NODE_ID_NULL && obj::node_exists(prev_shown_node_id)) {
                EventDataNodeUpdate evt_data;
                evt_data.node_id = prev_shown_node_id;
                fill_upd_event_data(evt_data);
                MR_LOG_DEBUG("Updating node because another node is selected (node_id = " MR_OBJ_FS_NODE_ID ")",
                             prev_shown_node_id);
                dispatch_event(EventType::NODE_UPDATE, &evt_data);
            }

            if (shown_node_id != obj::NODE_ID_NULL) {
                obj::NodeRef selected_node(shown_node_id);
                name_str = selected_node->name;
            } else {
                /* reset JIC */
                name_str = "";
            }
        }

        if (shown_node_id == obj::NODE_ID_NULL) {
            ImGui::TextWrapped("Select something to view its properties");
            return;
        }

        obj::NodeRef node(shown_node_id);
        bool changed = false;

        ImGui::Text("Type:");
        ImGui::SameLine();
        ImGui::Text(node->type == obj::NodeType::OBJECT ? "Object" : "Scene");

        ImGui::Text("Name:");
        ImGui::SameLine();
        ImGui::PushID(((void *)(intptr_t)obj::get_gen(shown_node_id)));
        ImGui::InputText("##input_name", &name_str);
        ImGui::PopID();

        /* if item was deactivated by selecting a different node - data was already saved for the prev node */
        if (ImGui::IsItemDeactivated() && !selected_node_changed) {
            changed = true;
        }

        if (changed) {
            /* shown must exist, no need to check */
            EventDataNodeUpdate evt_data;
            evt_data.node_id = shown_node_id;
            fill_upd_event_data(evt_data);
            MR_LOG_DEBUG("Updating node (node_id = " MR_OBJ_FS_NODE_ID ")", shown_node_id);
            dispatch_event(EventType::NODE_UPDATE, &evt_data);
        }
    }

  private:
    void fill_upd_event_data(EventDataNodeUpdate &evt_data) {
        evt_data.name = name_str;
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

    for (const auto &[level, name] : levels) {
        if (ImGui::MenuItem(name, NULL, level == state.from.log_level_threshold)) {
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
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDecoration |
                             ImGuiWindowFlags_NoMove | ImGuiWindowFlags_MenuBar;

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

    // ImGui::ShowDemoWindow(NULL);
    // rlImGuiEnd();
    // return;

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
