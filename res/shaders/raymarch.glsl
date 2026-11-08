#version 430 core

/* TODO: inject MR_DEBUG_SHADERS before compilation */
// #define MR_DEBUG_SHADERS

/* shared defines */
#define MR_SSBO_INDEX_OBJECTS 0
#define MR_SSBO_INDEX_OUT_SELECTED_NODE_ID 1
#define MR_SSBO_INDEX_IN_SELECTED_NODE_ID 2

#define MR_OBJECT_TYPE_SCENE_BEG 0
#define MR_OBJECT_TYPE_SCENE_END 1
#define MR_OBJECT_TYPE_SPHERE 2
#define MR_OBJECT_TYPE_ROUNDED_BOX 3

#define MR_OBJECT_OP_NONE 0
#define MR_OBJECT_OP_UNION 1
#define MR_OBJECT_OP_INTERSECT 2
#define MR_OBJECT_OP_SUBTRACT 3

#define MR_MAX_SCENE_DEPTH 64

/* constants */
const float INF = 1.0 / 0.0;

/* TODO: tune parameters, maybe set with uniforms to allow controlling quality */

/* lower EPSILON_RAYMARCH_DIST to improve quality, requires higher MAX_MARCHING_STEPS to avoid artifacts */
const float EPSILON_RAYMARCH_DIST = 1e-4;

const float EPSILON_NORMALS = 1e-5;
const float EPSILON_TINY = 1e-20;

const int MAX_MARCHING_STEPS = 128;
const float MARCHING_END = 1000.0;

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

/* handles regular objects (not scene_beg/scene_end) */
float sdf_object(vec3 p, ObjectData obj) {
    /* scaling must be uniform */
    p = (obj.model_inv * vec4(p, 1.0)).xyz;

    float d;

    switch (obj.type) {
    case MR_OBJECT_TYPE_SPHERE:
        d = sdf_object_sphere(p, obj.attr0);
        break;
    case MR_OBJECT_TYPE_ROUNDED_BOX:
        d = sdf_object_rounded_box(p, obj.attr0);
        break;
    default:
        d = INF;
        break;
    }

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

#ifdef MR_DEBUG_SHADERS
vec4 get_err_color(vec2 uv_centered) {
    float x = clamp(sign(uv_centered.x * uv_centered.y), 0.0, 1.0);
    return vec4(x, 0.0, x, 1);
}
#endif /* MR_DEBUG_SHADERS */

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

#ifdef MR_DEBUG_SHADERS
    if (err_flag) {
        out_color = get_err_color(uv_centered);
        return;
    }
#endif /* MR_DEBUG_SHADERS */

    if (!hit) {
        out_color = u_bg_color;
        return;
    }

    vec3 p = eye_pos + ray_dir * depth; /* surface point */
    vec3 normal = estimate_normal(p);

#ifdef MR_DEBUG_SHADERS
    if (err_flag) {
        out_color = get_err_color(uv_centered);
        return;
    }
#endif /* MR_DEBUG_SHADERS */

    vec3 light_dir = normalize(vec3(-0.7, 0.9, 1.0)); /* FIXME: placeholder */
    float light_intensity = 0.5;

    float lambertian = max(dot(normal, light_dir), 0.0) * light_intensity;

    out_color = vec4(vec3(lambertian), 1);
}
