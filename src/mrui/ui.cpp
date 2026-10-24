#include <mrui.hpp>

#include <array>
#include <imgui.h>
#include <mrlogs.hpp>
#include <mrobj.hpp>
#include <rlImGui.h>
#include <utility>

/* TODO: maybe add selectable color theme */
/* TODO: use different font */
/* TODO: customize styles */
namespace mr::ui {

EditorState state;

static void init_state() {
    state.to.get_viewport_texture_cb = NULL;

    state.from.open = true;
    state.from.log_level_threshold = logs::Level::INFO;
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
    obj::NodeId selected_node_id = obj::NODE_ID_NULL;

    void show() {
        show_scene_children(obj::get_root_node_id());
    }

  private:
    void show_scene_children(obj::NodeId node_id) {
        obj::Node &node = obj::get_node(node_id);
        obj::NodeId child_id = node.data.scene.first_child_id;

        while (child_id != obj::NODE_ID_NULL) {
            show_node(child_id);
            child_id = obj::get_node(child_id).next_child_id;
        }
    }

    void show_node(obj::NodeId node_id) {
        ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_OpenOnArrow |
                                   ImGuiTreeNodeFlags_OpenOnDoubleClick | ImGuiTreeNodeFlags_SpanFullWidth |
                                   ImGuiTreeNodeFlags_DrawLinesToNodes;

        obj::Node &node = obj::get_node(node_id);

        if (node_id == selected_node_id) {
            flags |= ImGuiTreeNodeFlags_Selected;
        }

        ImGui::SetNextItemStorageID((ImGuiID)node_id);

        if (node.type == obj::NodeType::OBJECT) {
            flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen | ImGuiTreeNodeFlags_Bullet;
        }

        bool is_open_scene = ImGui::TreeNodeEx((void *)(intptr_t)node_id, flags, "%s", node.name.c_str()) &&
                             node.type == obj::NodeType::SCENE;

        if (ImGui::IsItemFocused()) {
            selected_node_id = node_id;
        }

        if (is_open_scene) {
            show_scene_children(node_id);
            ImGui::TreePop();
        }
    }
};

static void show_objects_tab() {
    static ObjectTree object_tree;

    /* TODO: show add_object/add_scene buttons */
    if (ImGui::BeginChild("actions", ImVec2(0, 25))) {
        ImGui::Text("TODO: action buttons");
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

static void show_object_properties_tab() {
    /* TODO */
    ImGui::Text("TODO: object_properties_tab");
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
                show_object_properties_tab();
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
        /* TODO: add shortcuts to actions in menu bar */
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
