#include <mrrender.hpp>

#include <cstddef>
#include <filesystem>
#include <glm/glm.hpp>
#include <mrlogs.hpp>
#include <rlgl.h>
#include <string>
#include <string_view>

namespace mr::render {

/* TODO: add a lib for interacting with file system and move this there */
/**
 * @brief Resolves a resource path relative to the executable location to an UTF-8 encoded absolute path.
 *
 * @param resource_path
 * @return std::string
 */
static std::string resolve_resource_path(std::string_view resource_path) {
    static thread_local std::filesystem::path exec_path = GetApplicationDirectory();

    auto abs_path_u8 = (exec_path / resource_path).u8string();
    return std::string(reinterpret_cast<const char *>(abs_path_u8.data()));
}

void Renderer::init(size_t max_object_count) {
    objects.resize(max_object_count);

    shader = LoadShader(NULL, resolve_resource_path("res/shaders/raymarch.glsl").data());

    u_object_count_loc = GetShaderLocation(shader, "u_object_count");
    u_resolution_loc = GetShaderLocation(shader, "u_resolution");
    u_camera_view_inv_loc = GetShaderLocation(shader, "u_camera_view_inv");
    u_camera_fovy_loc = GetShaderLocation(shader, "u_camera_fovy");
    u_bg_color_loc = GetShaderLocation(shader, "u_bg_color");

    ssbo_objects = rlLoadShaderBuffer(sizeof(prot::ObjectData) * objects.size(), objects.data(), RL_DYNAMIC_DRAW);

    render_texture = {}; /* let render_texture.id be 0 initially */

    glm::vec4 bg_color = glm::vec4(0.125, 0.125, 0.175, 1); /* TODO: maybe make configurable */
    SetShaderValue(shader, u_bg_color_loc, &bg_color, SHADER_UNIFORM_VEC4);
}

void Renderer::deinit() {
    if (render_texture.id != 0)
        UnloadRenderTexture(render_texture);

    rlUnloadShaderBuffer(ssbo_objects);
    UnloadShader(shader);

    objects.clear();
    objects.shrink_to_fit();
}

void Renderer::flush_objects() {
    size_t obj_cnt;
    std::string error;
    if (prot::compile(objects.data(), objects.size(), obj_cnt, error) == Status::OK) {
        rlUpdateShaderBuffer(ssbo_objects, objects.data(), sizeof(prot::ObjectData) * obj_cnt, 0);
        SetShaderValue(shader, u_object_count_loc, &obj_cnt, SHADER_UNIFORM_INT);
    } else {
        MR_LOG_ERROR("Failed to compile scene: %s", error.c_str());
    }
}

/* TODO: maybe add an option to render in half resolution when something is moving or windows is being resized */
/* TODO: maybe add an option to only reload the texture if user finished resizing the window */
void Renderer::set_render_texture_resolution(int w, int h) {
    if (w <= 0 || h <= 0)
        return;

    if (render_texture.id != 0 && w == render_texture.texture.width && h == render_texture.texture.height)
        return;

    if (render_texture.id != 0)
        UnloadRenderTexture(render_texture);

    render_texture = LoadRenderTexture(w, h);

    glm::vec2 resolution = glm::vec2(w, h);
    SetShaderValue(shader, u_resolution_loc, &resolution, SHADER_UNIFORM_VEC2);
}

static Matrix mat4_to_raylib_matrix(const glm::mat4 &m) {
    glm::mat4 m_tr = glm::transpose(m);
    return *(Matrix *)&m_tr;
}

void Renderer::set_camera(const glm::mat4 &view, float fovy) {
    glm::mat4 view_inv = glm::inverse(view);
    Matrix m = mat4_to_raylib_matrix(view_inv);
    SetShaderValueMatrix(shader, u_camera_view_inv_loc, m);
    SetShaderValue(shader, u_camera_fovy_loc, &fovy, SHADER_UNIFORM_FLOAT);
}

void Renderer::render() {
    BeginTextureMode(render_texture);

    BeginShaderMode(shader);
    ClearBackground(WHITE);
    rlBindShaderBuffer(ssbo_objects, MR_SSBO_INDEX_OBJECTS);
    DrawRectangle(0, 0, render_texture.texture.width, render_texture.texture.height, WHITE);
    EndShaderMode();

    EndTextureMode();
}

RenderTexture2D &Renderer::get_render_texture() {
    return render_texture;
}

} // namespace mr::render
