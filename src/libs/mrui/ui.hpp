#pragma once

#include <glm/glm.hpp>
#include <imgui.h>
#include <mrsettings.hpp>
#include <mrui.hpp>
#include <nfd.h>
#include <nfd.hpp>

namespace mr::ui {

Status dispatch_event(EventType type, void *data);
void commit();

namespace helpers {

bool ToggleButton(const char *label, bool active, const ImVec2 &size = ImVec2(0, 0), bool activate_on_pressed = false);

void PushID_u64(uint64_t x);
void PopID_u64();

void PushID_u32(uint32_t x);
void PopID_u32();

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

enum class NativeDialogResult {
    OK,
    CANCEL,
    ERROR,
};

void nfd_op_begin();
void nfd_op_end();
NativeDialogResult handle_nfd_result(nfdresult_t result, const NFD::UniquePath &nfd_path, std::string &path,
                                     std::string &error);

void handle_project_save_as();
void handle_project_save();
void handle_project_load();
void handle_project_new();
void handle_project_reload();
void unsaved_changes_confirm_action(std::function<void()> cb);

} // namespace mr::ui
