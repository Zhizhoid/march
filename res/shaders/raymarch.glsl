#version 430 core

#define MR_SSBO_INDEX_OBJECTS 0

#define MR_OBJECT_TYPE_SCENE_BEG 0
#define MR_OBJECT_TYPE_SCENE_END 1
#define MR_OBJECT_TYPE_SPHERE 2
#define MR_OBJECT_TYPE_ROUNDED_BOX 3

#define MR_OBJECT_OP_NONE 0
#define MR_OBJECT_OP_UNION 1
#define MR_OBJECT_OP_INTERSECT 2
#define MR_OBJECT_OP_SUBTRACT 3

#define MR_MAX_SCENE_DEPTH 64

const float INF = 1.0 / 0.0;

struct ObjectData {
    uint type;
    uint op;
    /* 8 byte padding */
    vec4 pos;
    vec4 attr0;
};

in vec4 fragColor;

out vec4 out_color;

uniform int u_object_count;
uniform vec2 u_resolution;
uniform vec4 u_bg_color;

layout(std430, binding = MR_SSBO_INDEX_OBJECTS) readonly buffer ssbo_objects {
    ObjectData objects[];
};

/* TODO: maybe different smin function */
/* TODO: add other smooth variants */
// float smin(float a, float b, float k)
// {
//     k *= 1.0;
//     float r = exp2(-a / k) + exp2(-b / k);
//     return -(k * log2(r));
// }

float union_sdf(float a, float b) {
    return min(a, b);
}

float intersect_sdf(float a, float b) {
    return max(a, b);
}

float subtract_sdf(float a, float b) {
    return max(a, -b);
}

float sdf_sphere(vec3 p, float r) {
    return length(p) - r;
}

float sdf_object_sphere(vec3 p, ObjectData obj) {
    return sdf_sphere(p - obj.pos.xyz, obj.attr0.x);
}

float sdf_rounded_box(vec3 p, vec3 b, float r) {
    vec3 q = abs(p) - b + r;
    return length(max(q, 0)) + min(max(q.x, max(q.y, q.z)), 0) - r;
}

float sdf_object_rounded_box(vec3 p, ObjectData obj) {
    return sdf_rounded_box(p - obj.pos.xyz, obj.attr0.xyz, obj.attr0.w);
}

/* handles regular objects (not scene_beg/scene_end) */
float sdf_object(vec3 p, ObjectData obj) {
    switch (obj.type) {
    case MR_OBJECT_TYPE_SPHERE:
        return sdf_object_sphere(p, obj);
    case MR_OBJECT_TYPE_ROUNDED_BOX:
        return sdf_object_rounded_box(p, obj);
    default:
        return INF;
    }
}

float do_op(uint op, float a, float b) {
    switch (op) {
    case MR_OBJECT_OP_NONE:
        return a;
    case MR_OBJECT_OP_UNION:
        return union_sdf(a, b);
    case MR_OBJECT_OP_INTERSECT:
        return intersect_sdf(a, b);
    case MR_OBJECT_OP_SUBTRACT:
        return subtract_sdf(a, b);
    }
}

float dstack[MR_MAX_SCENE_DEPTH];

float sdf_root(vec3 p) {
    int scene_depth = 0;
    dstack[0] = INF;

    vec4 scene_offset_sum = vec4(0);

    for (int i = 0; i < u_object_count; i++) {
        ObjectData obj = objects[i];

        switch (obj.type) {
        case MR_OBJECT_TYPE_SCENE_BEG:
            if (scene_depth == MR_MAX_SCENE_DEPTH - 1) {
                /* scene depth limit exceeded */
                break;
            }

            scene_depth++;
            dstack[scene_depth] = INF;
            scene_offset_sum += obj.pos;
            break;
        case MR_OBJECT_TYPE_SCENE_END:
            if (scene_depth == 0) {
                /* invalid object buffer */
                break;
            }

            scene_depth--;
            scene_offset_sum -= obj.pos;

            dstack[scene_depth] = do_op(obj.op, dstack[scene_depth], dstack[scene_depth + 1]);
            break;
        default:
            obj.pos += scene_offset_sum;
            dstack[scene_depth] = do_op(obj.op, dstack[scene_depth], sdf_object(p, obj));
        }
    }

    /* if there are less scene_end's the scene_beg's data scene_depth will be non-0 at this point */
    /* this is not handled in any special way */
    return dstack[0];
}

const int MAX_MARCHING_STEPS = 64;
const float EPSILON = 0.01;
const float END = 1000;

float march_ray(vec3 eye_pos, vec3 ray_dir, out bool hit) {
    float depth = 0;

    int i;
    for (i = 0; i < MAX_MARCHING_STEPS; i++) {
        float dist = sdf_root(eye_pos + ray_dir * depth);

        if (dist < EPSILON) {
            hit = true;
            return depth;
        }

        depth += dist;

        if (depth >= END) {
            hit = false;
            return INF;
        }
    }

    hit = false;
    return INF;
}

vec3 estimate_normal(vec3 p) {
    float e = EPSILON;
    return normalize(vec3(
        sdf_root(vec3(p.x + e, p.y, p.z)) - sdf_root(vec3(p.x - e, p.y, p.z)),
        sdf_root(vec3(p.x, p.y + e, p.z)) - sdf_root(vec3(p.x, p.y - e, p.z)),
        sdf_root(vec3(p.x, p.y, p.z + e)) - sdf_root(vec3(p.x, p.y, p.z - e))
    ));
}

void main() {
    vec2 uv = gl_FragCoord.xy / u_resolution.y;

    vec2 uv_centered = uv - (u_resolution / u_resolution.y) * 0.5;

    vec3 eye_pos = vec3(0, 0, 0);
    vec3 ray_dir = normalize(vec3(uv_centered, -1));

    bool hit;
    float depth = march_ray(eye_pos, ray_dir, hit);

    if (!hit) {
        out_color = u_bg_color;
        return;
    }

    vec3 p = eye_pos + ray_dir * depth; /* surface point */
    vec3 normal = estimate_normal(p);

    vec3 light_dir = normalize(vec3(-1, 1, 1));
    float light_intensity = 0.5;

    float lambertian = max(dot(normal, light_dir), 0) * light_intensity;

    out_color = vec4(vec3(lambertian), 1);
}
