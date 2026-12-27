#version 430 core

/* TODO: namespace all names */
/* TODO: show outline around selected object */

#include "common.h.glsl"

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
#include "assert.h.glsl"
#include "camera.h.glsl"

vec3 calc_lighting(vec3 normal, vec3 albedo, vec3 surface_pos, vec3 eye_pos) {
    vec3 light_to_dir = normalize(vec3(-0.7, 0.9, 1.0)); /* FIXME: placeholder */
    vec3 light_color = vec3(1.0, 1.0, 1.0);

    float light_ambient_intensity = 0.1;
    float light_diffuse_intensity = 1.0;
    float light_specular_intensity = 0.5;
    float light_specular_shininess = 32.0;

    vec3 ambient = light_ambient_intensity * light_color;
    vec3 diffuse = max(dot(normal, light_to_dir), 0.0) * light_diffuse_intensity * light_color;

    vec3 view_to_dir = normalize(eye_pos - surface_pos);
    vec3 reflect_dir = reflect(-light_to_dir, normal);
    vec3 specular = pow(max(dot(view_to_dir, reflect_dir), 0.0), light_specular_shininess) * light_specular_intensity * light_color;

    return (ambient + diffuse + specular) * albedo;
}

void main() {
    vec2 uv = gl_FragCoord.xy / u_resolution.y;

    /* y from -1 to 1 */
    vec2 uv_centered = uv * 2 - (u_resolution / u_resolution.y);

    vec3 eye_pos = get_eye_pos(u_camera_view_inv);
    vec3 ray_dir = get_ray_dir(uv_centered, u_camera_fovy, u_camera_view_inv);

    /* TODO: maybe mimic near plane and sync MARCHING_END plane with gizmos far plane */

    bool hit;
    float depth = march_ray(eye_pos, ray_dir, hit);
    MR_ASSERT_CATCH_COLOR_RET(out_color, uv_centered);

    if (!hit) {
        out_color = u_bg_color;
        return;
    }

    vec3 p = eye_pos + ray_dir * depth; /* surface point */

    vec3 normal = estimate_normal(p);
    MR_ASSERT_CATCH_COLOR_RET(out_color, uv_centered);

    vec3 albedo = get_color(p);
    MR_ASSERT_CATCH_COLOR_RET(out_color, uv_centered);

    vec3 l = calc_lighting(normal, albedo, p, eye_pos);
    out_color = vec4(vec3(l), 1);
}

#include "raymarch.c.glsl"
#include "camera.c.glsl"
