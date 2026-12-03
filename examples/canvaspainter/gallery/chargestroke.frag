#version 440

QC_BRUSH

uniform float progress = 0.5; // Charged part of the stroke, from 0 to 1
uniform color startColor = "#2f6bff";
uniform color endColor = "#35f2a0";
uniform color emptyColor = "#2a2e38";
uniform color headColor = "#ffffff";
uniform float headSize = 14.0; // Size of the glow at the head

void main()
{
    float head = progress * qc_strokeLength;
    float aa = max(fwidth(qc_strokeDistance), 1.0e-3);
    float charged = 1.0 - smoothstep(head - aa, head + aa, qc_strokeDistance);

    // The color changes along the stroke, with energy flowing towards the head
    float t = clamp(qc_strokeDistance / max(qc_strokeLength, 1.0), 0.0, 1.0);
    float flow = 0.85 + 0.15 * sin(0.12 * (qc_strokeDistance - 80.0 * qc_time));
    vec4 color = mix(emptyColor, mix(startColor, endColor, t) * flow, charged);

    // Glowing head
    float glow = progress > 0.0 ? exp(-abs(qc_strokeDistance - head) / headSize) : 0.0;
    fragColor = min(color + headColor * glow, vec4(1.0));
}
