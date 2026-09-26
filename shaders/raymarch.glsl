#version 330 core

in vec4 fragColor;

out vec4 out_color;

uniform vec2 u_resolution;

void main() {
    vec2 pos = gl_FragCoord.xy / u_resolution;

    out_color = vec4(pos * fragColor.xy, 0, 1);
}
