#version 430 core

#include "common.h.glsl"

uniform int u_object_count;
uniform vec2 u_resolution;
uniform mat4 u_camera_view_inv;
uniform float u_camera_fovy; /* vertical camera FOV */

uniform vec2 u_query_screen_point;

layout (local_size_x = 16, local_size_y = 16, local_size_z = 1) in;

layout(std430, binding = MR_SSBO_INDEX_OBJECTS) readonly restrict buffer ssbo_objects {
    ObjectData objects[];
};

layout(std430, binding = MR_SSBO_INDEX_OUT_SELECTED_NID) writeonly restrict buffer ssbo_out_selected_nid {
    uint nid;
};

#include "raymarch.h.glsl"
#include "assert.h.glsl"
#include "camera.h.glsl"

void main() {
    vec2 uv = u_query_screen_point / u_resolution.y;

    /* y from -1 to 1 */
    vec2 uv_centered = uv * 2 - (u_resolution / u_resolution.y);

    vec3 eye_pos = get_eye_pos(u_camera_view_inv);
    vec3 ray_dir = get_ray_dir(uv_centered, u_camera_fovy, u_camera_view_inv);

    /* TODO: maybe mimic near plane and sync MARCHING_END plane with gizmos far plane */

    bool hit;
    float depth = march_ray(eye_pos, ray_dir, hit);
    MR_ASSERT_CATCH_UINT_RET(nid, MR_NID_ERRCODE_ASSERT);

    if (!hit) {
        nid = MR_NID_NULL;
        return;
    }

    vec3 p = eye_pos + ray_dir * depth; /* surface point */
    uint ret_nid = get_nid(p);
    MR_ASSERT_CATCH_UINT_RET(nid, MR_NID_ERRCODE_ASSERT);

    nid = ret_nid;

    MR_ASSERT_NO_RET(ret_nid != MR_NID_NULL);
    MR_ASSERT_CATCH_UINT_RET(nid, MR_NID_ERRCODE_ASSERT);
}

#include "raymarch.c.glsl"
#include "camera.c.glsl"
