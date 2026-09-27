#version 330 core

in vec4 fragColor;

out vec4 out_color;

uniform vec2 u_resolution;

float union_sdf(float a, float b) {
    return min(a, b);
}

float intersect_sdf(float a, float b) {
    return max(a, b);
}

float sdf_sphere(vec3 p, vec3 center, float r) {
    return distance(p, center) - r;
}

float sdf_wall(vec3 p, float z, float r) {
    return abs(z - p.z) - r;
}

float sdf_scene(vec3 p) {
    return intersect_sdf(
            sdf_sphere(p, vec3(0, 0, -10), 4),
            sdf_sphere(p, vec3(5, 2, -10), 4)
        );
    return union_sdf(
        intersect_sdf(
            sdf_sphere(p, vec3(0, 0, -10), 4),
            sdf_sphere(p, vec3(5, 2, -10), 4)
        ),
        sdf_wall(p, -20, 1)
    );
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
            return END;
        }
    }

    return END;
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
    // out_color = vec4(uv * fragColor.xy, 0, 1);

    vec2 uv_centered = uv - (u_resolution / u_resolution.y) * 0.5;

    vec3 eye_pos = vec3(0, 0, 0);
    vec3 ray_dir = normalize(vec3(uv_centered, -1));

    float depth = march_ray(eye_pos, ray_dir);
    vec3 p = eye_pos + ray_dir * depth; /* surface point */
    vec3 normal = estimate_normal(p);

    // out_color = vec4(vec3(depth * 0.01), 1);
    out_color = vec4(normal, 1);
}
