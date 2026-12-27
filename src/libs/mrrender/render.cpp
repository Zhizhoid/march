#include <mrrender.hpp>

#include <bit>
#include <cstddef>
#include <glm/glm.hpp>
#include <mrcommon.hpp>
#include <mrfs.hpp>
#include <mrlogs.hpp>
#include <mrobj.hpp>
#include <mrprot.hpp>
#include <mrshpp.hpp>
#include <raylib.h>
#include <rlgl.h>
#include <string>
#include <string_view>

#include <external/glad.h>

namespace mr::render {

/* TODO: embed shaders into the binary */
static constexpr std::array includes{
    std::pair{"common.h.glsl", "res/shaders/common.h.glsl"},
    std::pair{"assert.h.glsl", "res/shaders/assert.h.glsl"},
    /* "dispatch_sdf.c.glsl" is generated */
    std::pair{"dispatch_sdf.h.glsl", "res/shaders/dispatch_sdf.h.glsl"},
    std::pair{"raymarch.c.glsl", "res/shaders/raymarch.c.glsl"},
    std::pair{"raymarch.h.glsl", "res/shaders/raymarch.h.glsl"},
    std::pair{"camera.c.glsl", "res/shaders/camera.c.glsl"},
    std::pair{"camera.h.glsl", "res/shaders/camera.h.glsl"},
};

/* FIXME: placeholder, unneeded when uniform handling is cleaned up */
static void set_raw_shader_uniform(unsigned int shader, int locIndex, const void *value, int uniformType) {
    /* mimicking SetShaderValue raylib function */
    if (locIndex > -1) {
        rlEnableShader(shader);
        rlSetUniform(locIndex, value, uniformType, 1);
        /* intentionally not using rlDisableShader() */
    }
}

/* FIXME: placeholder, unneeded when uniform handling is cleaned up */
static void set_raw_shader_uniform_matrix(unsigned int shader, int locIndex, Matrix mat) {
    /* mimicking SetShaderValueMatrix raylib function */
    if (locIndex > -1) {
        rlEnableShader(shader);
        rlSetUniformMatrix(locIndex, mat);
        /* intentionally not using rlDisableShader() */
    }
}

static bool is_raw_shader_valid(unsigned int shader) {
    return shader > 0;
}

static bool is_raw_program_valid(unsigned int program) {
    return program > 0;
}

static Status get_shader_code(std::string &shader_code, std::string_view shader_rpath, std::string_view shader_key,
                              std::string &error) {
    Status ret = Status::OK;
    std::vector<char *> loaded_includes;
    shpp::IncludeMap im;

    for (const auto &[include_key, include_rpath] : includes) {
        char *text = LoadFileText(fs::to_utf8(fs::resolve_rpath(include_rpath)).c_str());

        if (text == NULL) {
            MR_LOG_ERROR("Failed to load include file: %s", include_rpath);
            /* if the file was needed, preprocess_str will fail, so not failing here */
            continue;
        }

        loaded_includes.push_back(text);
        im.add_sv(include_key, text);
    }

    std::string code_dispatch_sdf_c_glsl;
    prot::generate_code_dispatch_sdf_c_glsl(code_dispatch_sdf_c_glsl);
    im.add_sv("dispatch_sdf.c.glsl", code_dispatch_sdf_c_glsl);

    char *initial_code = LoadFileText(fs::to_utf8(fs::resolve_rpath(shader_rpath)).c_str());

    if (initial_code != NULL) {
        if (Status::ERROR == shpp::preprocess_str(shader_code, initial_code, im, shader_key, error))
            ret = Status::ERROR;

        UnloadFileText(initial_code);
    } else {
        MR_LOG_ERROR("Failed to load shader code: " MR_LOG_FS_SV, MR_LOG_ARG_SV(shader_rpath));
        ret = Status::ERROR;
    }

    for (char *text : loaded_includes) {
        UnloadFileText(text);
    }

    return ret;
}

Status Renderer::init_shader_render(std::string &error) {
    std::string shader_code;
    if (get_shader_code(shader_code, "res/shaders/render.glsl", "render.glsl", error) != Status::OK) {
        error = std::format("Failed to compile the render shader: {}", error);
        MR_LOG_ERROR("%s", error.c_str());
        return Status::ERROR;
    }

    shader_render = LoadShaderFromMemory(NULL, shader_code.c_str());
    if (!IsShaderValid(shader_render)) {
        error = "Failed to load the render shader";
        return Status::ERROR;
    }

    u_object_count_loc = GetShaderLocation(shader_render, "u_object_count");
    u_resolution_loc = GetShaderLocation(shader_render, "u_resolution");
    u_camera_view_inv_loc = GetShaderLocation(shader_render, "u_camera_view_inv");
    u_camera_fovy_loc = GetShaderLocation(shader_render, "u_camera_fovy");
    u_bg_color_loc = GetShaderLocation(shader_render, "u_bg_color");

    return Status::OK;
}

void Renderer::deinit_shader_render() {
    if (IsShaderValid(shader_render))
        UnloadShader(shader_render);

    shader_render = {};
}

Status Renderer::init_shader_compute(std::string &error) {
    std::string shader_code;
    if (get_shader_code(shader_code, "res/shaders/compute_select_node.glsl", "compute_select_node.glsl", error) !=
        Status::OK) {
        error = std::format("Failed to compile the compute shader: {}", error);
        MR_LOG_ERROR("%s", error.c_str());
        return Status::ERROR;
    }

    compute_shader = rlLoadShader(shader_code.data(), RL_COMPUTE_SHADER);
    if (!is_raw_shader_valid(compute_shader)) {
        error = "Failed to load the compute shader";
        return Status::ERROR;
    }

    compute_program = rlLoadShaderProgramCompute(compute_shader);
    if (!is_raw_program_valid(compute_program)) {
        rlUnloadShader(compute_shader);
        error = "Failed to load the compute shader program";
        return Status::ERROR;
    }

    /* FIXME: placeholder, move out uniform handling to some some struct and don't store each uniform here separately */
    /* TODO: when that is done, also debug log the uniform locations */
    compute_u_object_count_loc = rlGetLocationUniform(compute_program, "u_object_count");
    compute_u_resolution_loc = rlGetLocationUniform(compute_program, "u_resolution");
    compute_u_camera_view_inv_loc = rlGetLocationUniform(compute_program, "u_camera_view_inv");
    compute_u_camera_fovy_loc = rlGetLocationUniform(compute_program, "u_camera_fovy");
    compute_u_query_screen_point_loc = rlGetLocationUniform(compute_program, "u_query_screen_point");

    return Status::OK;
}

void Renderer::deinit_shader_compute() {
    if (is_raw_shader_valid(compute_shader))
        rlUnloadShader(compute_shader);
    if (is_raw_program_valid(compute_program))
        rlUnloadShaderProgram(compute_program);

    compute_shader = 0;
    compute_program = 0;
}

void Renderer::init(size_t max_object_count) {
    status = RendererStatus::OK;

    objects.resize(max_object_count);

    shader_render = {};
    compute_shader = 0;
    compute_program = 0;

    if (init_shader_render(status_error) != Status::OK)
        status = RendererStatus::INVALID_SHADERS;
    else if (init_shader_compute(status_error) != Status::OK)
        status = RendererStatus::INVALID_SHADERS;

    ssbo_objects = rlLoadShaderBuffer(sizeof(prot::ObjectData) * objects.size(), objects.data(), RL_DYNAMIC_DRAW);
    rlBindShaderBuffer(ssbo_objects, MR_SSBO_INDEX_OBJECTS);

    /* TODO: is this the correct usage hint? */
    ssbo_out_selected_nid = rlLoadShaderBuffer(sizeof(selected_nid), &selected_nid, RL_DYNAMIC_COPY);
    rlBindShaderBuffer(ssbo_out_selected_nid, MR_SSBO_INDEX_OUT_SELECTED_NID);

    render_texture = {}; /* let render_texture.id be 0 initially */
}

void Renderer::deinit() {
    if (render_texture.id != 0)
        UnloadRenderTexture(render_texture);

    rlUnloadShaderBuffer(ssbo_objects);
    rlUnloadShaderBuffer(ssbo_out_selected_nid);

    deinit_shader_render();
    deinit_shader_compute();

    objects.clear();
    objects.shrink_to_fit();
}

void Renderer::reload_shaders() {
    status = RendererStatus::OK;

    deinit_shader_render();
    deinit_shader_compute();

    if (init_shader_render(status_error) != Status::OK)
        status = RendererStatus::INVALID_SHADERS;
    else if (init_shader_compute(status_error) != Status::OK)
        status = RendererStatus::INVALID_SHADERS;
}

void Renderer::flush_objects() {
    size_t obj_cnt;
    std::string error;
    if (prot::compile(objects.data(), objects.size(), obj_cnt, error) == Status::OK) {
        rlUpdateShaderBuffer(ssbo_objects, objects.data(), sizeof(prot::ObjectData) * obj_cnt, 0);

        int obj_cnt_i = (int)obj_cnt;
        SetShaderValue(shader_render, u_object_count_loc, &obj_cnt_i, SHADER_UNIFORM_INT);
        set_raw_shader_uniform(compute_program, compute_u_object_count_loc, &obj_cnt_i, SHADER_UNIFORM_INT);
    } else {
        MR_LOG_ERROR("Failed to compile scene: %s", error.c_str());
    }
}

/* TODO: maybe add an option to render in half resolution when something is moving or windows is being resized */
/* TODO: maybe add an option to only reload the texture if user finished resizing the window */
Status Renderer::set_render_texture_resolution(int w, int h) {
    if (w <= 0 || h <= 0)
        return Status::OK;

    if (render_texture.id != 0 && w == render_texture.texture.width && h == render_texture.texture.height)
        return Status::OK;

    if (IsRenderTextureValid(render_texture))
        UnloadRenderTexture(render_texture);

    render_texture = LoadRenderTexture(w, h);
    return IsRenderTextureValid(render_texture) ? Status::OK : Status::ERROR;
}

static Matrix mat4_to_raylib_matrix(const glm::mat4 &m) {
    glm::mat4 m_tr = glm::transpose(m);
    return std::bit_cast<Matrix>(m_tr);
}

void Renderer::set_camera(const glm::mat4 &view, float fovy) {
    glm::mat4 view_inv = glm::inverse(view);
    Matrix m = mat4_to_raylib_matrix(view_inv);
    SetShaderValueMatrix(shader_render, u_camera_view_inv_loc, m);
    set_raw_shader_uniform_matrix(compute_program, compute_u_camera_view_inv_loc, m);
    SetShaderValue(shader_render, u_camera_fovy_loc, &fovy, SHADER_UNIFORM_FLOAT);
    set_raw_shader_uniform(compute_program, compute_u_camera_fovy_loc, &fovy, SHADER_UNIFORM_FLOAT);
}

void Renderer::set_bg_color(const glm::vec4 &bg_color) {
    SetShaderValue(shader_render, u_bg_color_loc, &bg_color, SHADER_UNIFORM_VEC4);
}

void Renderer::render_to_texture(RenderTexture2D &custom_texture) {
    glm::vec2 resolution(custom_texture.texture.width, custom_texture.texture.height);
    SetShaderValue(shader_render, u_resolution_loc, &resolution, SHADER_UNIFORM_VEC2);

    BeginTextureMode(custom_texture);

    BeginShaderMode(shader_render);
    ClearBackground(BLANK);
    DrawRectangle(0, 0, custom_texture.texture.width, custom_texture.texture.height, WHITE);
    EndShaderMode();

    EndTextureMode();
}

void Renderer::render() {
    render_to_texture(render_texture);
}

RenderTexture2D &Renderer::get_render_texture() {
    return render_texture;
}

obj::NodeRef Renderer::select_node(glm::vec2 p) {
    glm::vec2 resolution(render_texture.texture.width, render_texture.texture.height);
    set_raw_shader_uniform(compute_program, compute_u_resolution_loc, &resolution, SHADER_UNIFORM_VEC2);

    glm::vec2 query_screen_point(p.x, (float)render_texture.texture.height - p.y);
    set_raw_shader_uniform(compute_program, compute_u_query_screen_point_loc, &query_screen_point, SHADER_UNIFORM_VEC2);

    rlEnableShader(compute_program);
    rlComputeShaderDispatch(1, 1, 1);
    rlDisableShader();

    glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT);

    rlReadShaderBuffer(ssbo_out_selected_nid, &selected_nid, sizeof(selected_nid), 0);

    MR_LOG_DEBUG("Dispatched node selection compute shader:\n- in: p = (%f, %f)\n- out: nid = %u", p.x, p.y,
                 selected_nid);

    if (selected_nid == MR_NID_NULL) {
        MR_LOG_DEBUG("No node selected");
        return obj::NodeRef::null();
    }

    if (selected_nid == MR_NID_ERRCODE_ASSERT) {
        MR_LOG_ERROR("Node selection query failed: compute shader triggered logical assertion!");
        return obj::NodeRef::null();
    }

    if (!obj::is_valid_pool_idx(selected_nid)) {
        MR_LOG_ERROR("Received invalid node pool idx: %u", selected_nid);
        return obj::NodeRef::null();
    }

    obj::NodeId node_id = obj::get_node_id_by_pool_idx(selected_nid);

    /* do not allow selecting root node */
    if (node_id == obj::get_root_node_id()) {
        MR_LOG_ERROR("Received root node pool idx! (%u)", selected_nid);
        return obj::NodeRef::null();
    }

    return obj::NodeRef(node_id);
}

RendererStatus Renderer::get_status() {
    return status;
}

std::string Renderer::get_error() {
    return status_error;
}

size_t Renderer::get_max_object_count() {
    return objects.size();
}

} // namespace mr::render
