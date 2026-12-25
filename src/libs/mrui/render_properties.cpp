#include "ui.hpp"

#include <imgui.h>
#include <imgui_internal.h>
#include <mrlogs.hpp>
#include <mrsettings.hpp>
#include <mrui.hpp>

namespace mr::ui {

constexpr int RENDER_RESOLUTION_DIM_MIN = 4;
constexpr int RENDER_RESOLUTION_DIM_MAX = 65536;

void RenderProperties::init() {
    resolution = settings::project::get().resolution;
    gen = settings::project::get_gen();
}

void RenderProperties::show() {
    settings::project::Gen gen_new = settings::project::get_gen();
    bool changed_external = gen != gen_new;
    bool changed_internal = false;
    bool need_commit = false;

    ImGui::Text("Resolution:");
    ImGui::SameLine();
    if (ImGui::DragInt2("##resolution", (int *)&resolution, 1.0f, RENDER_RESOLUTION_DIM_MIN, RENDER_RESOLUTION_DIM_MAX,
                        "%d px")) {
        changed_internal = true;
    }
    need_commit |= ImGui::IsItemDeactivatedAfterEdit();

    if (changed_external && ImGui::IsItemActive()) {
        MR_LOG_DEBUG("Clearing selection because settings have been changed externally");
        /* WARNING: imgui_internal.h API! */
        ImGui::ClearActiveID();
    }

    if (changed_external) {
        MR_LOG_DEBUG("Updating stored resolution because settings gen changed (" MR_SETTINGS_FS_GEN
                     " -> " MR_SETTINGS_FS_GEN ")",
                     gen, gen_new);
        resolution = settings::project::get().resolution;
        gen = gen_new;
    } else if (changed_internal) {
        /* TODO: if more project settings are added, ProjectSettingsManager or similar should be added, which should
         * call PROJECT_SETTINGS_UPDATE */

        EventDataProjectSettingsUpdate evt_data = {
            .settings = settings::project::get(),
        };

        evt_data.settings.resolution = resolution;

        dispatch_event(EventType::PROJECT_SETTINGS_UPDATE, &evt_data);

        /* gen is updated after PROJECT_SETTINGS_UPDATE */
        gen = settings::project::get_gen();
    }

    if (need_commit)
        commit();
}

} // namespace mr::ui
