#pragma once

#include <glm/glm.hpp>
#include <mrsettings.hpp>

namespace mr::ui {

/* TODO: maybe add moving/rotating camera as an object in space (and previewing it's view) */
/* TODO: if more project settings are added, ProjectSettingsManager or similar should be added */
class RenderProperties {
  public:
    void init();
    void show();

  private:
    settings::project::Gen gen;

    bool _changed_internal;
    bool _need_commit;

    void upd_weak();
    void no_upd_commit();

    glm::ivec2 resolution;
    glm::vec4 bg_color;
    bool bg_color_was_popup_open;

    void show_resolution();
    void show_bg_color();
};

} // namespace mr::ui