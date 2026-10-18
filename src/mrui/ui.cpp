#include <mrui.hpp>

#include <imgui.h>
#include <rlImGui.h>

namespace ui {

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
}

void deinit() {
    rlImGuiShutdown();
}

static void show_object_list() {
    /* TODO */
    ImGui::Text("TODO: object_list");
}

static void show_viewport() {
    /* TODO */
    ImGui::Text("TODO: viewport");
}

static void show_object_properties() {
    /* TODO */
    ImGui::Text("TODO: object_properties");
}

/* TODO: maybe define minimum width for columns */
static void show_main_layout() {
    ImGuiTableFlags table_flags = ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_Resizable |
                                  ImGuiTableFlags_BordersOuter | ImGuiTableFlags_BordersInner;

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
static void show_menu_bar(bool *p_open) {
    if (ImGui::BeginMenu("File")) {
        if (ImGui::MenuItem("Quit")) {
            if (p_open)
                *p_open = false;
        }

        /* TODO: more options */

        ImGui::EndMenu();
    }

    /* TODO: "Edit" and "View" menus */
}

/* TODO: maybe make sections like object_list and object_properties dockable? */
static void show_main(bool *p_open) {
    const ImGuiViewport *viewport = ImGui::GetMainViewport();

    /* TODO: change style to make window backgrounds opaque */
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDecoration |
                             ImGuiWindowFlags_NoMove | ImGuiWindowFlags_MenuBar;

    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);

    if (ImGui::Begin("Main###main", NULL, flags)) {
        /* TODO: add shortcuts to actions in menu bar */
        if (ImGui::BeginMenuBar()) {
            show_menu_bar(p_open);
            ImGui::EndMenuBar();
        }

        show_main_layout();
    }
    ImGui::End();
}

/* TODO: have some state struct and/or command queue instead of p_open */
void draw_ui(bool *p_open) {
    rlImGuiBegin();

    // ImGui::ShowDemoWindow(NULL);
    // rlImGuiEnd();
    // return;

    show_main(p_open);

    rlImGuiEnd();
}

} // namespace ui
