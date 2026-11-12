#pragma once

#include "defines.h.glsl"

float sdf_sphere(vec3 p, float r) {
    return length(p) - r;
}

float sdf_object_sphere(vec3 p, vec4 attr0) {
    return sdf_sphere(p, attr0.x);
}

float sdf_rounded_box(vec3 p, vec3 b, float r) {
    vec3 q = abs(p) - b + r;
    return length(max(q, 0.0)) + min(max(q.x, max(q.y, q.z)), 0.0) - r;
}

float sdf_object_rounded_box(vec3 p, vec4 attr0) {
    return sdf_rounded_box(p, attr0.xyz, attr0.w);
}

float dispatch_sdf(vec3 p, uint type, vec4 attr0) {
    switch (type) {
    case MR_OBJECT_TYPE_SPHERE:
        return sdf_object_sphere(p, attr0);
    case MR_OBJECT_TYPE_ROUNDED_BOX:
        return sdf_object_rounded_box(p, attr0);
    default:
        return INF;
    }
}
