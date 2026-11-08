#pragma once

#include <cstddef>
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

  private:
    std::vector<prot::ObjectData> objects;

    Shader shader;

    /* shader uniforms */
    int u_object_count_loc;
    int u_resolution_loc;
    int u_camera_view_inv_loc;
    int u_camera_fovy_loc;
    int u_bg_color_loc;

    unsigned int ssbo_objects;

    RenderTexture2D render_texture;
};

} // namespace mr::render
