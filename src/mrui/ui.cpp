#include <mrui.hpp>

#include <imgui.h>
#include <mrlogs.hpp>
#include <rlImGui.h>

/* TODO: maybe add selectable color theme */
/* TODO: use different font */
/* TODO: customize styles */
namespace ui {

EditorState state;

static void init_state() {
    state.to.get_viewport_texture_cb = NULL;

    state.from.open = true;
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

static void show_object_list() {
    /* TODO */
    ImGui::Text("TODO: object_list");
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

static void show_object_properties() {
    /* TODO */
    ImGui::Text("TODO: object_properties");
}

/* TODO: maybe define minimum width for columns */
static void show_main_layout() {
    /* ImGuiTableFlags_Resizable forces ImGuiTableFlags_BordersInnerV even if it is not present */
    ImGuiTableFlags table_flags =
        ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_Resizable | ImGuiTableFlags_BordersInnerV;

    if (ImGui::BeginTable("main_layout", 3, table_flags)) {
        ImGui::TableSetupColumn("column_object_list", ImGuiTableColumnFlags_WidthFixed, 250);
        ImGui::TableSetupColumn("column_viewport", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("column_object_properties", ImGuiTableColumnFlags_WidthFixed, 250);

        ImGui::TableNextRow();

        if (ImGui::TableSetColumnIndex(0)) {
            if (ImGui::BeginChild("Objects###object_list", ImVec2(0, 0))) {
                show_object_list();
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
            if (ImGui::BeginChild("Object properties###object_properties", ImVec2(0, 0))) {
                show_object_properties();
            }
            ImGui::EndChild();
        }
        ImGui::EndTable();
    }
}

/* TODO: add fullscreen toggle */
static void show_menu_bar() {
    if (ImGui::BeginMenu("File")) {
        if (ImGui::MenuItem("Quit")) {
            state.from.open = false;
        }

        /* TODO: more options */

        ImGui::EndMenu();
    }

    /* TODO: "Edit" and "View" menus */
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

/* TODO: have some state struct and/or command queue instead of p_open */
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

} // namespace ui
