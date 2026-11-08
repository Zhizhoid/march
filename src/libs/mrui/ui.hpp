#include <glm/glm.hpp>
#include <imgui.h>

namespace mr::ui::helpers {

bool ToggleButton(const char *label, bool active, const ImVec2 &size = ImVec2(0, 0), bool activate_on_pressed = false);

glm::vec2 ImVec2_to_vec2(const ImVec2 &imv2);
ImVec2 vec2_to_ImVec2(const glm::vec2 &v2);

} // namespace mr::ui::helpers
