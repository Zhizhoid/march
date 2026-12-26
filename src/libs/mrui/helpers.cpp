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

void PushID_u64(uint64_t x) {
    static_assert(sizeof(int) >= sizeof(uint32_t), "int must be at least 32 bits");
    ImGui::PushID((int)(x >> 32));
    ImGui::PushID((int)(x & 0xFFFFFFFFu));
}

void PopID_u64() {
    ImGui::PopID();
    ImGui::PopID();
}

void PushID_u32(uint32_t x) {
    static_assert(sizeof(int) >= sizeof(uint32_t), "int must be at least 32 bits");
    ImGui::PushID((int)x);
}

void PopID_u32() {
    ImGui::PopID();
}

glm::vec2 ImVec2_to_vec2(const ImVec2 &imv2) {
    return glm::vec2(imv2.x, imv2.y);
}

ImVec2 vec2_to_ImVec2(const glm::vec2 &v2) {
    return ImVec2(v2.x, v2.y);
}

glm::vec4 ImVec4_to_vec4(const ImVec4 &imv4) {
    return glm::vec4(imv4.x, imv4.y, imv4.z, imv4.w);
}

ImVec4 vec4_to_ImVec4(const glm::vec4 &v4) {
    return ImVec4(v4.x, v4.y, v4.z, v4.w);
}

} // namespace mr::ui::helpers
