#include "render_properties.hpp"

#include "ui.hpp"

#include <imgui.h>
#include <mrlogs.hpp>
#include <mrsettings.hpp>
#include <mrui.hpp>

namespace mr::ui {

constexpr int RENDER_RESOLUTION_DIM_MIN = 4;
constexpr int RENDER_RESOLUTION_DIM_MAX = 65536;

void RenderProperties::init() {
    const auto &s = settings::project::get();
    resolution = s.resolution;
    bg_color = s.bg_color;
    bg_color_was_popup_open = false;
    gen = settings::project::get_gen();
}

void RenderProperties::show() {
    settings::project::Gen gen_new = settings::project::get_gen();
    bool changed_external = gen != gen_new;

    _changed_internal = false;
    _need_commit = false;

    show_resolution();
    show_bg_color();

    if (changed_external) {
        MR_LOG_DEBUG("Updating stored resolution because settings gen changed (" MR_SETTINGS_FS_GEN
                     " -> " MR_SETTINGS_FS_GEN ")",
                     gen, gen_new);

        const auto &s = settings::project::get();
        resolution = s.resolution;
        bg_color = s.bg_color;
        gen = gen_new;
    } else if (_changed_internal) {
        /* TODO: if more project settings are added, ProjectSettingsManager or similar should be added, which should
         * call PROJECT_SETTINGS_UPDATE */

        EventDataProjectSettingsUpdate evt_data = {
            .settings = settings::project::get(),
        };

        evt_data.settings.resolution = resolution;
        evt_data.settings.bg_color = bg_color;

        dispatch_event(EventType::PROJECT_SETTINGS_UPDATE, &evt_data);

        /* gen is updated after PROJECT_SETTINGS_UPDATE */
        gen = settings::project::get_gen();
    }

    if (_need_commit)
        commit();
}

void RenderProperties::upd_weak() {
    _changed_internal = true;
}

void RenderProperties::no_upd_commit() {
    _need_commit = true;
}

void RenderProperties::show_resolution() {
    ImGui::Text("Resolution:");
    ImGui::SameLine();

    if (ImGui::DragInt2("##resolution", (int *)&resolution, 1.0f, RENDER_RESOLUTION_DIM_MIN, RENDER_RESOLUTION_DIM_MAX,
                        "%d px")) {
        upd_weak();
    }

    if (ImGui::IsItemDeactivatedAfterEdit()) {
        no_upd_commit();
    }
}

void RenderProperties::show_bg_color() {
    ImGui::Text("Background color");
    ImGui::SameLine();

    const char *popup_label = "Background color##bg_color_popup";

    if (ImGui::ColorButton("Background ##bg_color_button", helpers::vec4_to_ImVec4(bg_color), ImGuiColorEditFlags_None,
                           ImVec2(50, 0))) {
        ImGui::OpenPopup(popup_label);
    }

    bool is_popup_open;

    if ((is_popup_open = ImGui::BeginPopup(popup_label))) {
        ImGui::TextUnformatted("Background color");
        ImGui::Separator();

        if (ImGui::ColorPicker4("##bg_color_picker", (float *)&bg_color, ImGuiColorEditFlags_AlphaBar)) {
            upd_weak();
        }
        ImGui::EndPopup();
    }

    if (bg_color_was_popup_open && !is_popup_open) {
        no_upd_commit();
    }

    bg_color_was_popup_open = is_popup_open;
}

} // namespace mr::ui
