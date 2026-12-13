#pragma once

#include <glm/glm.hpp>
#include <imgui.h>
#include <mrsettings.hpp>
#include <mrui.hpp>

namespace mr::ui {

void dispatch_event(EventType type, void *data);

namespace helpers {

bool ToggleButton(const char *label, bool active, const ImVec2 &size = ImVec2(0, 0), bool activate_on_pressed = false);

glm::vec2 ImVec2_to_vec2(const ImVec2 &imv2);
ImVec2 vec2_to_ImVec2(const glm::vec2 &v2);

} // namespace helpers

namespace editor_settings {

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

} // namespace editor_settings

/* TODO: maybe add moving/rotating camera as an object in space (and previewing it's view) */
/* TODO: if more project settings are added, ProjectSettingsManager or similar should be added */
class RenderProperties {
  private:
    settings::project::Gen gen;
    glm::ivec2 resolution;

  public:
    void init();
    void show();
};

} // namespace mr::ui
