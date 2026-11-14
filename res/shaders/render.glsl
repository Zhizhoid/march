#version 430 core

/* TODO: namespace all names */

#include "common.h.glsl"
#include "assert.h.glsl"

struct ObjectData {
    uint type;
    uint op;
    float op_factor;
    float scale;
    mat4 model_inv;
    vec4 attr0;
};

in vec4 fragColor;

out vec4 out_color;

uniform int u_object_count;
uniform vec2 u_resolution;
uniform mat4 u_camera_view_inv;
uniform float u_camera_fovy; /* vertical camera FOV */
uniform vec4 u_bg_color;

layout(std430, binding = MR_SSBO_INDEX_OBJECTS) readonly restrict buffer ssbo_objects {
    ObjectData objects[];
};

#include "raymarch.h.glsl"

void main() {
    vec2 uv = gl_FragCoord.xy / u_resolution.y;

    /* y from -1 to 1 */
    vec2 uv_centered = uv * 2 - (u_resolution / u_resolution.y);

    vec3 eye_pos = (u_camera_view_inv * vec4(0.0, 0.0, 0.0, 1.0)).xyz;
    /* non-normalized ray vector in camera-local coords */
    vec3 ray_vec_local = vec3(uv_centered * tan(u_camera_fovy / 2.0), -1.0);
    /* prevent moving ray_dir by setting w to 0 */
    vec3 ray_dir = normalize((u_camera_view_inv * vec4(ray_vec_local, 0.0)).xyz);

    /* TODO: maybe mimic near plane and sync MARCHING_END plane with gizmos far plane */

    bool hit;
    float depth = march_ray(eye_pos, ray_dir, hit);
    MR_ASSERT_CATCH_COLOR_RET(uv_centered, out_color);

    if (!hit) {
        out_color = u_bg_color;
        return;
    }

    vec3 p = eye_pos + ray_dir * depth; /* surface point */
    vec3 normal = estimate_normal(p);
    MR_ASSERT_CATCH_COLOR_RET(uv_centered, out_color);

    vec3 light_dir = normalize(vec3(-0.7, 0.9, 1.0)); /* FIXME: placeholder */
    float light_intensity = 0.5;

    float lambertian = max(dot(normal, light_dir), 0.0) * light_intensity;

    out_color = vec4(vec3(lambertian), 1);
}

#include "raymarch.c.glsl"
