#pragma once

#include <cstddef>
#include <mrobj.hpp>
#include <mrprot.hpp>
#include <raylib.h>
#include <vector>

namespace mr::render {

class Renderer {
  public:
    /* prohibit copying since Renderer owns resources */
    Renderer(const Renderer &) = delete;
    Renderer &operator=(const Renderer &) = delete;

    /* use init() and deinit() */
    Renderer() = default;

    void init(size_t max_object_count);
    void deinit();

    void flush_objects();
    void set_render_texture_resolution(int w, int h);
    void set_camera(const glm::mat4 &view, float fovy);

    void render();
    RenderTexture2D &get_render_texture();

    obj::NodeRef select_node(glm::vec2 p);

  private:
    std::vector<prot::ObjectData> objects;
    uint32_t selected_node_id; /* actually pool_idx */

    Shader shader_render;
    unsigned int compute_shader;
    unsigned int compute_program;

    /* shader uniforms */
    int u_object_count_loc;
    int u_resolution_loc;
    int u_camera_view_inv_loc;
    int u_camera_fovy_loc;
    int u_bg_color_loc;

    unsigned int ssbo_objects;
    unsigned int ssbo_out_selected_node_id;

    RenderTexture2D render_texture;

    void init_shader_render();
    void init_shader_compute();
};

} // namespace mr::render
