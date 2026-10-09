#version 430 core

#define MR_SSBO_INDEX_OBJECTS 0

const float INF = 1.0 / 0.0;

struct ObjectDataSphere {
    vec4 pos_rad;
};

in vec4 fragColor;

out vec4 out_color;

uniform int u_object_count;
uniform vec2 u_resolution;

layout(std430, binding = MR_SSBO_INDEX_OBJECTS) readonly buffer ssbo_objects {
    ObjectDataSphere objects[];
};

float smin(float a, float b, float k)
{
    k *= 1.0;
    float r = exp2(-a / k) + exp2(-b / k);
    return -(k * log2(r));
}

float union_sdf(float a, float b) {
    return min(a, b);
}

float intersect_sdf(float a, float b) {
    return max(a, b);
}

float sdf_sphere(vec3 p, float r) {
    return length(p) - r;
}

/* rounded box with raduis r with dimensions (without rounded corners) equal to 2*b */
float sdf_box(vec3 p, vec3 b, float r) {
    vec3 q = abs(p) - b + r;
    return length(max(q, 0)) + min(max(q.x, max(q.y, q.z)), 0) - r;
}

float sdf_scene(vec3 p) {
    float d = INF;

    for (int i = 0; i < u_object_count; i++) {
        vec3 pos = objects[i].pos_rad.xyz;
        float r = objects[i].pos_rad.w;

        d = smin(
            d,
            sdf_sphere(p - pos, r),
            0.6
        );
        // d = union_sdf(
        //     d,
        //     sdf_sphere(p - pos, r)
        // );
    }

    return d;
}

const int MAX_MARCHING_STEPS = 64;
const float EPSILON = 0.01;
const float END = 1000;

float march_ray(vec3 eye_pos, vec3 ray_dir) {
    float depth = 0;

    int i;
    for (i = 0; i < MAX_MARCHING_STEPS; i++) {
        float dist = sdf_scene(eye_pos + ray_dir * depth);

        if (dist < EPSILON) {
            return depth;
        }

        depth += dist;

        if (depth >= END) {
            return INF;
        }
    }

    return INF;
}

vec3 estimate_normal(vec3 p) {
    float e = EPSILON;
    return normalize(vec3(
        sdf_scene(vec3(p.x + e, p.y, p.z)) - sdf_scene(vec3(p.x - e, p.y, p.z)),
        sdf_scene(vec3(p.x, p.y + e, p.z)) - sdf_scene(vec3(p.x, p.y - e, p.z)),
        sdf_scene(vec3(p.x, p.y, p.z + e)) - sdf_scene(vec3(p.x, p.y, p.z - e))
    ));
}

void main() {
    vec2 uv = gl_FragCoord.xy / u_resolution.y;

    vec2 uv_centered = uv - (u_resolution / u_resolution.y) * 0.5;

    vec3 eye_pos = vec3(0, 0, 0);
    vec3 ray_dir = normalize(vec3(uv_centered, -1));

    float depth = march_ray(eye_pos, ray_dir);
    vec3 p = eye_pos + ray_dir * depth; /* surface point */
    vec3 normal = estimate_normal(p);

    vec3 light_dir = normalize(vec3(-1, 1, 1));
    float light_intensity = 0.5;

    float lambertian = max(dot(normal, light_dir), 0) * light_intensity;

    out_color = vec4(vec3(lambertian), 1);
}
