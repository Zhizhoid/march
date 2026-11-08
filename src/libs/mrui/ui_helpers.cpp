#include "ui.hpp"
#include <imgui.h>

namespace mr::ui::helpers {

bool ToggleButton(const char *label, bool active, const ImVec2 &size, bool activate_on_pressed) {
    if (active) {
        ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyle().Colors[ImGuiCol_ButtonActive]);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImGui::GetStyle().Colors[ImGuiCol_ButtonActive]);
    }

    bool clicked = ImGui::Button(label, size);

    if (activate_on_pressed) {
        clicked = ImGui::IsItemActivated();
    }

    if (active) {
        ImGui::PopStyleColor(2);
    }

    return clicked;
}

} // namespace mr::ui::helpers
