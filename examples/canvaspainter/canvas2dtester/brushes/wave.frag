#version 440

QC_BRUSH

uniform sampler2D logo;
uniform float tiles = 4.0; // Number of images across the shape

void main()
{
    // Tiled image, waving over time
    vec2 p = qc_objectPosition * tiles;
    p += 0.1 * vec2(sin(3.0 * p.y + 2.0 * qc_time), cos(3.0 * p.x + 2.0 * qc_time));
    fragColor = texture(logo, p);
}
