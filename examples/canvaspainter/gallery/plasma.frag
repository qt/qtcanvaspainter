#version 440

QC_BRUSH

uniform vec3 phase = vec3(1.0); // Phase offsets of the red, green, and blue channels
uniform float plasmaScale = 0.1;

void main()
{
    float time = qc_time * 0.1;
    vec2 c = 0.02 * qc_position + time * 0.45;
    float k = 0.25 + cos(c.y + sin(.148 - time)) + 3.2 * time;
    float w = 0.9 + sin(c.x + cos(.628 + time)) - 1.2 * time;
    float d = length(c);
    float s = (2.0 / (plasmaScale + 0.02)) * cos(d + w) * sin(k + w);
    fragColor = vec4(0.5 + 0.5 * cos(s + phase), 1.0);
}
