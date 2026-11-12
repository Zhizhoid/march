#pragma once

#include "defines.h.glsl"
#include "dispatch_sdf.h.glsl"

/* TODO: maybe add other smooth min functions */

/* quadratic polynomial */
/* near-zero k results in non-smooth min */
float smin(float a, float b, float k)
{
    k *= 4.0;
    float h = max(k-abs(a-b), 0.0) / max(k, EPSILON_TINY);
    return min(a,b) - h * h * k * (1.0 / 4.0);
}

float union_sdf(float a, float b, float k) {
    return smin(a, b, k);
}

float intersect_sdf(float a, float b, float k) {
    return -smin(-a, -b, k);
}

float subtract_sdf(float a, float b, float k) {
    return -smin(-a, b, k);
}

/* handles regular objects (not scene_beg/scene_end) */
float sdf_object(vec3 p, ObjectData obj) {
    /* scaling must be uniform */
    p = (obj.model_inv * vec4(p, 1.0)).xyz;

    float d = dispatch_sdf(p, obj.type, obj.attr0);

    return d * obj.scale;
}

float do_op(uint op, float a, float b, float k) {
    switch (op) {
    case MR_OBJECT_OP_NONE:
        return a;
    case MR_OBJECT_OP_UNION:
        return union_sdf(a, b, k);
    case MR_OBJECT_OP_INTERSECT:
        return intersect_sdf(a, b, k);
    case MR_OBJECT_OP_SUBTRACT:
        return subtract_sdf(a, b, k);
    }
}

float dstack[MR_MAX_SCENE_DEPTH];

#ifdef MR_DEBUG_SHADERS
bool err_flag = false;
#endif /* MR_DEBUG_SHADERS */

/* may set error if MR_DEBUG_SHADERS is defined */
float sdf_root(vec3 p) {
    int stack_frame = 0;
    dstack[0] = INF;

    for (int i = 0; i < u_object_count; i++) {
        ObjectData obj = objects[i];

        switch (obj.type) {
        case MR_OBJECT_TYPE_SCENE_BEG:
#ifdef MR_DEBUG_SHADERS
            if (stack_frame == MR_MAX_SCENE_DEPTH - 1) {
                /* scene depth limit exceeded */
                err_flag = true;
                return INF;
            }
#endif /* MR_DEBUG_SHADERS */

            stack_frame++;
            dstack[stack_frame] = INF;
            break;
        case MR_OBJECT_TYPE_SCENE_END:
#ifdef MR_DEBUG_SHADERS
            if (stack_frame == 0) {
                /* invalid object buffer */
                err_flag = true;
                return INF;
            }
#endif /* MR_DEBUG_SHADERS */

            stack_frame--;
            dstack[stack_frame] = do_op(obj.op, dstack[stack_frame], dstack[stack_frame + 1], obj.op_factor);
            break;
        default:
            dstack[stack_frame] = do_op(obj.op, dstack[stack_frame], sdf_object(p, obj), obj.op_factor);
        }
    }

#ifdef MR_DEBUG_SHADERS
    if (stack_frame != 0) {
        /* there are less scene_end's the scene_beg's */
        err_flag = true;
        return INF;
    }
#endif /* MR_DEBUG_SHADERS */

    return dstack[0];
}

/* may set error if MR_DEBUG_SHADERS is defined */
float march_ray(vec3 eye_pos, vec3 ray_dir, out bool hit) {
    float depth = 0.0;

    for (int i = 0; i < MAX_MARCHING_STEPS; i++) {
        float dist = sdf_root(eye_pos + ray_dir * depth);

#ifdef MR_DEBUG_SHADERS
        if (err_flag) return INF;
#endif /* MR_DEBUG_SHADERS */

        if (dist < EPSILON_RAYMARCH_DIST) {
            hit = true;
            return depth;
        }

        depth += dist;

        if (depth >= MARCHING_END) {
            hit = false;
            return INF;
        }
    }

    hit = false;
    return INF;
}

/* may set error if MR_DEBUG_SHADERS is defined */
vec3 estimate_normal(vec3 p) {
    float e = EPSILON_NORMALS;
    return normalize(vec3(
        sdf_root(vec3(p.x + e, p.y, p.z)) - sdf_root(vec3(p.x - e, p.y, p.z)),
        sdf_root(vec3(p.x, p.y + e, p.z)) - sdf_root(vec3(p.x, p.y - e, p.z)),
        sdf_root(vec3(p.x, p.y, p.z + e)) - sdf_root(vec3(p.x, p.y, p.z - e))
    ));
}

#include "dispatch_sdf.c.glsl"
