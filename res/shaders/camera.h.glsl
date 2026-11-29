#pragma once

vec3 get_eye_pos(mat4 camera_view_inv);
vec3 get_ray_dir(vec2 uv_centered, float camera_fovy, mat4 camera_view_inv);
