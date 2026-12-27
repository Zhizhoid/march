#pragma once

#include "common.h.glsl"
#include "assert.h.glsl"
#include "dispatch_sdf.h.glsl"

/* TODO: maybe add other smooth min functions */

/* handles regular objects (not scene_beg/scene_end) */
float sdf_object(vec3 p, ObjectData obj) {
    /* scaling must be uniform */
    p = (obj.model_inv * vec4(p, 1.0)).xyz;

    float d = dispatch_sdf(p, obj.type, obj.attr0);

    return d * obj.scale;
}

/* quadratic polynomial */
/* near-zero k results in non-smooth min */
float smin(float a, float b, float k) {
    k = max(k, EPSILON_TINY);
    k *= 4.0;
    float h = max(k - abs(a - b), 0.0) / k;
    return min(a, b) - h * h * k * (1.0 / 4.0);
}

/* .x - same as smin(a, b, k) */
/* .y - mix factor */
vec2 smin_mix(float a, float b, float k)
{
    k = max(k, EPSILON_TINY);
    float h = 1.0 - min(abs(a - b) / (4.0 * k), 1.0);
    float w = h * h;
    float m = w * 0.5;
    float s = w * k;
    return (a < b) ? vec2(a - s, m) : vec2(b - s, 1.0 - m);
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

float union_sdf_nid(float a, float b, float k, uint a_nid, uint b_nid, out uint out_nid) {
    out_nid = (a <= b ? a_nid : b_nid);
    return union_sdf(a, b, k);
}

float intersect_sdf_nid(float a, float b, float k, uint a_nid, uint b_nid, out uint out_nid) {
    out_nid = a_nid;
    return intersect_sdf(a, b, k);
}

float subtract_sdf_nid(float a, float b, float k, uint a_nid, uint b_nid, out uint out_nid) {
    out_nid = a_nid;
    return subtract_sdf(a, b, k);
}

float do_op_nid(uint op, float a, float b, float k, uint a_nid, uint b_nid, out uint out_nid) {
    switch (op) {
    case MR_OBJECT_OP_NONE:
        out_nid = a_nid;
        return a;
    case MR_OBJECT_OP_UNION:
        return union_sdf_nid(a, b, k, a_nid, b_nid, out_nid);
    case MR_OBJECT_OP_INTERSECT:
        return intersect_sdf_nid(a, b, k, a_nid, b_nid, out_nid);
    case MR_OBJECT_OP_SUBTRACT:
        return subtract_sdf_nid(a, b, k, a_nid, b_nid, out_nid);
    }
}

/* out_color shadows out_color from render.glsl, but that's ok */

float union_sdf_color(float a, float b, float k, vec3 a_color, vec3 b_color, out vec3 out_color) {
    vec2 m = smin_mix(a, b, k);
    out_color = mix(a_color, b_color, m.y);
    return m.x;
}

float intersect_sdf_color(float a, float b, float k, vec3 a_color, vec3 b_color, out vec3 out_color) {
    out_color = a_color;
    return intersect_sdf(a, b, k);
}

float subtract_sdf_color(float a, float b, float k, vec3 a_color, vec3 b_color, out vec3 out_color) {
    out_color = a_color;
    return subtract_sdf(a, b, k);
}

float do_op_color(uint op, float a, float b, float k, vec3 a_color, vec3 b_color, out vec3 out_color) {
    switch (op) {
    case MR_OBJECT_OP_NONE:
        out_color = a_color;
        return a;
    case MR_OBJECT_OP_UNION:
        return union_sdf_color(a, b, k, a_color, b_color, out_color);
    case MR_OBJECT_OP_INTERSECT:
        return intersect_sdf_color(a, b, k, a_color, b_color, out_color);
    case MR_OBJECT_OP_SUBTRACT:
        return subtract_sdf_color(a, b, k, a_color, b_color, out_color);
    }
}

float dstack[MR_MAX_SCENE_DEPTH + 1];

/* may set error if MR_DEBUG_SHADERS is defined */
float sdf_root(vec3 p) {
    int stack_frame = 0;
    dstack[0] = INF;

    for (int i = 0; i < u_object_count; i++) {
        ObjectData obj = objects[i];

        switch (obj.type) {
        case MR_OBJECT_TYPE_SCENE_BEG:
            MR_ASSERT(stack_frame < MR_MAX_SCENE_DEPTH, INF); /* if false: scene depth limit exceeded */

            stack_frame++;
            dstack[stack_frame] = INF;
            break;
        case MR_OBJECT_TYPE_SCENE_END:
            MR_ASSERT(stack_frame > 0, INF); /* if false: invalid object buffer */

            stack_frame--;
            dstack[stack_frame] = do_op(obj.op, dstack[stack_frame], dstack[stack_frame + 1], obj.op_factor);
            break;
        default:
            dstack[stack_frame] = do_op(obj.op, dstack[stack_frame], sdf_object(p, obj), obj.op_factor);
        }
    }

    MR_ASSERT(stack_frame == 0, INF); /* if false: there are less scene_end's the scene_beg's */

    return dstack[0];
}

uint nidstack[MR_MAX_SCENE_DEPTH + 1];

/* may set error if MR_DEBUG_SHADERS is defined */
uint get_nid(vec3 p) {
    int stack_frame = 0;
    dstack[0] = INF;
    nidstack[0] = MR_NID_NULL;

    for (int i = 0; i < u_object_count; i++) {
        ObjectData obj = objects[i];

        switch (obj.type) {
        case MR_OBJECT_TYPE_SCENE_BEG:
            MR_ASSERT(stack_frame < MR_MAX_SCENE_DEPTH, MR_NID_NULL); /* if false: scene depth limit exceeded */

            stack_frame++;
            dstack[stack_frame] = INF;
            nidstack[stack_frame] = MR_NID_NULL;
            break;
        case MR_OBJECT_TYPE_SCENE_END:
            MR_ASSERT(stack_frame > 0, MR_NID_NULL); /* if false: invalid object buffer */

            stack_frame--;
            dstack[stack_frame] = do_op_nid(obj.op, dstack[stack_frame], dstack[stack_frame + 1], obj.op_factor,
                    nidstack[stack_frame], nidstack[stack_frame + 1], nidstack[stack_frame]);
            break;
        default:
            dstack[stack_frame] = do_op_nid(obj.op, dstack[stack_frame], sdf_object(p, obj), obj.op_factor,
                    nidstack[stack_frame], obj.nid, nidstack[stack_frame]);
        }
    }

    MR_ASSERT(stack_frame == 0, MR_NID_NULL); /* if false: there are less scene_end's the scene_beg's */

    return nidstack[0];
}

vec3 colstack[MR_MAX_SCENE_DEPTH + 1];

/* may set error if MR_DEBUG_SHADERS is defined */
vec3 get_color(vec3 p) {
    const vec3 COLOR_NULL = vec3(0.0, 0.0, 0.0);
    int stack_frame = 0;
    dstack[0] = INF;
    colstack[0] = COLOR_NULL;

    for (int i = 0; i < u_object_count; i++) {
        ObjectData obj = objects[i];

        switch (obj.type) {
        case MR_OBJECT_TYPE_SCENE_BEG:
            MR_ASSERT(stack_frame < MR_MAX_SCENE_DEPTH, COLOR_NULL); /* if false: scene depth limit exceeded */

            stack_frame++;
            dstack[stack_frame] = INF;
            colstack[stack_frame] = COLOR_NULL;
            break;
        case MR_OBJECT_TYPE_SCENE_END:
            MR_ASSERT(stack_frame > 0, COLOR_NULL); /* if false: invalid object buffer */

            stack_frame--;
            dstack[stack_frame] = do_op_color(obj.op, dstack[stack_frame], dstack[stack_frame + 1], obj.op_factor,
                    colstack[stack_frame], colstack[stack_frame + 1], colstack[stack_frame]);
            break;
        default:
            dstack[stack_frame] = do_op_color(obj.op, dstack[stack_frame], sdf_object(p, obj), obj.op_factor,
                    colstack[stack_frame], obj.color.rgb, colstack[stack_frame]);
        }
    }

    MR_ASSERT(stack_frame == 0, COLOR_NULL); /* if false: there are less scene_end's the scene_beg's */

    return colstack[0];
}

/* may set error if MR_DEBUG_SHADERS is defined */
float march_ray(vec3 eye_pos, vec3 ray_dir, out bool hit) {
    float depth = 0.0;

    for (int i = 0; i < MAX_MARCHING_STEPS; i++) {
        float dist = sdf_root(eye_pos + ray_dir * depth);
        MR_PROPAGATE_ASSERT(INF);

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
