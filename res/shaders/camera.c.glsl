#pragma once

vec3 get_eye_pos(mat4 camera_view_inv) {
    return (camera_view_inv * vec4(0.0, 0.0, 0.0, 1.0)).xyz;
}

vec3 get_ray_dir(vec2 uv_centered, float camera_fovy, mat4 camera_view_inv) {
    /* non-normalized ray vector in camera-local coords */
    vec3 ray_vec_local = vec3(uv_centered * tan(u_camera_fovy / 2.0), -1.0);
    /* prevent moving ray_dir by setting w to 0 */
    return normalize((u_camera_view_inv * vec4(ray_vec_local, 0.0)).xyz);
}
