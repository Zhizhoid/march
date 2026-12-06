#pragma once

#include <glm/glm.hpp>
#include <imgui.h>
#include <mrui.hpp>

namespace mr::ui {

namespace helpers {

bool ToggleButton(const char *label, bool active, const ImVec2 &size = ImVec2(0, 0), bool activate_on_pressed = false);

glm::vec2 ImVec2_to_vec2(const ImVec2 &imv2);
ImVec2 vec2_to_ImVec2(const glm::vec2 &v2);

} // namespace helpers

namespace settings {

class SettingsManager {
  public:
    void init(EditorSettings *settings);
    void open();
    void close();
    void show();

  private:
    bool is_open = false;
    EditorSettings *settings;
};

} // namespace settings

} // namespace mr::ui
