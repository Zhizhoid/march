#include <mrsettings.hpp>

#include <mrlogs.hpp>

namespace mr::settings::project {

constexpr glm::ivec2 RENDER_RESOLUTION_DEFAULT = glm::ivec2(1920, 1080);

static ProjectSettings settings;
static Gen gen;

ProjectSettings get_default_settings() {
    ProjectSettings s;

    s.resolution = RENDER_RESOLUTION_DEFAULT;

    return s;
}

void init() {
    settings = get_default_settings();
    gen = 0;
}

const ProjectSettings &get() {
    return settings;
}

void set(const ProjectSettings &_settings) {
    Gen gen_new = gen + 1;
    MR_LOG_TRACE("Updating project settings (" MR_SETTINGS_FS_GEN " -> " MR_SETTINGS_FS_GEN ")", gen, gen_new);
    settings = _settings;
    gen = gen_new;
}

void reset_to_defaults() {
    set(get_default_settings());
}

Gen get_gen() {
    return gen;
}

} // namespace mr::settings::project
