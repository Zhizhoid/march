#pragma once

#include <cstddef>
#include <mrobj.hpp>
#include <mrprot.hpp>
#include <raylib.h>
#include <vector>

namespace mr::render {

enum class RendererStatus {
    UNINITIALIZED = 0,
    OK,
    INVALID_SHADERS,
};

class Renderer {
  public:
    /* prohibit copying since Renderer owns resources */
    Renderer(const Renderer &) = delete;
    Renderer &operator=(const Renderer &) = delete;

    /* use init() and deinit() */
    Renderer() = default;

    void init(size_t max_object_count);
    void deinit();

    void reload_shaders();

    void flush_objects();
    Status set_render_texture_resolution(int w, int h);
    void set_camera(const glm::mat4 &view, float fovy);
    void set_bg_color(const glm::vec4 &bg_color);

    void render();
    RenderTexture2D &get_render_texture();
    void render_to_texture(RenderTexture2D &custom_texture); /* render to custom texture */

    obj::NodeRef select_node(glm::vec2 p);

    RendererStatus get_status();
    std::string get_error();

    size_t get_max_object_count();

  private:
    RendererStatus status = RendererStatus::UNINITIALIZED;
    std::string status_error = "Renderer is not initialized";

    std::vector<prot::ObjectData> objects;
    uint32_t selected_nid; /* actually pool_idx */

    Shader shader_render;
    unsigned int compute_shader;
    unsigned int compute_program;

    /* shader uniforms */
    int u_object_count_loc;
    int u_resolution_loc;
    int u_camera_view_inv_loc;
    int u_camera_fovy_loc;
    int u_bg_color_loc;

    /* FIXME: placeholder */
    int compute_u_object_count_loc;
    int compute_u_resolution_loc;
    int compute_u_camera_view_inv_loc;
    int compute_u_camera_fovy_loc;
    int compute_u_query_screen_point_loc;

    unsigned int ssbo_objects;
    unsigned int ssbo_out_selected_nid;

    RenderTexture2D render_texture;

    Status init_shader_render(std::string &error);
    void deinit_shader_render();
    Status init_shader_compute(std::string &error);
    void deinit_shader_compute();
};

} // namespace mr::render
