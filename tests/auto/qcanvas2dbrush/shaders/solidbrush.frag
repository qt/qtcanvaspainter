#version 440

QC_BRUSH

uniform color baseColor = "#ff0000";
uniform vec2 offset = vec2(0.0, 0.0);
uniform float weights[2];
uniform ivec2 cells = ivec2(0);

void main()
{
    fragColor = baseColor;
}
