#pragma once

#include <cinttypes>
#include <cstdint>
#include <glm/glm.hpp>

namespace mr::settings::project {

using Gen = uint64_t;

#define MR_SETTINGS_FS_GEN "%" PRIu64

struct ProjectSettings {
    glm::ivec2 resolution;
};

void init();
const ProjectSettings &get();
void set(const ProjectSettings &settings);
void reset_to_defaults();
Gen get_gen();
ProjectSettings get_default_settings();

} // namespace mr::settings::project
