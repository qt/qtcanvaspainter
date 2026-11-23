#version 440

QC_BRUSH

uniform color innerColor = "#2cde85";
uniform color outerColor = "#00414a";
uniform float rings = 6.0; // Number of rings from the center to the edge

void main()
{
    // Rings moving out from the center of the shape
    vec2 p = qc_objectPosition - 0.5;
    p.x *= qc_size.x / max(qc_size.y, 1.0);
    float d = length(p) * 2.0;
    float ring = 0.5 + 0.5 * sin(6.2831853 * (rings * d - 0.5 * qc_time));
    fragColor = mix(outerColor, innerColor, ring);
}
