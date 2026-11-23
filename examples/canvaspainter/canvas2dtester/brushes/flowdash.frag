#version 440

QC_BRUSH

uniform color startColor = "#d9f720";
uniform color endColor = "#2cde85";
uniform float dashLength = 30.0;
uniform float speed = 60.0; // Movement of the dashes, per second

void main()
{
    // Dashes moving along the stroke, colored by the position on the stroke
    float x = mod(qc_strokeDistance - speed * qc_time, 2.0 * dashLength);
    float aa = max(fwidth(qc_strokeDistance), 1.0e-3);
    float dash = smoothstep(0.0, aa, x) * (1.0 - smoothstep(dashLength - aa, dashLength, x));
    float t = qc_strokeDistance / max(qc_strokeLength, 1.0);
    fragColor = mix(startColor, endColor, t) * dash;
}
