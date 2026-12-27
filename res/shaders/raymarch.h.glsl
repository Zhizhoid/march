#pragma once

float march_ray(vec3 eye_pos, vec3 ray_dir, out bool hit);
vec3 estimate_normal(vec3 p);
uint get_nid(vec3 p);
vec3 get_color(vec3 p);
