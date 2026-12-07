// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

#version 440

QC_BRUSH

uniform float period = 48.0; // Length of one dash and gap
uniform float speed = 45.0;  // Movement along the stroke, per second
uniform color colorA = "#27c6f2";
uniform color colorB = "#8b5cf6";
uniform color colorC = "#ff4d8d";
uniform color outline = "#ffffff";

// Dashes that no setLineDash() could draw: each one is a chevron with its own
// fill and outline, size and color that depend on the position on the stroke.
void main()
{
    float s = qc_strokeDistance - speed * qc_time;
    float idx = floor(s / period);
    float x = s - idx * period - 0.5 * period;
    float v = qc_strokeAcross * 0.5 * qc_strokeWidth; // Across the stroke, in the drawing direction
    float t = clamp(qc_strokeDistance / max(qc_strokeLength, 1.0), 0.0, 1.0);

    // Each dash breathes at its own phase, as a wave running along the stroke
    float wave = 0.5 + 0.5 * sin(0.9 * idx - 3.5 * qc_time);
    float h = 0.5 * qc_strokeWidth * (0.55 + 0.4 * wave);
    float slant = 0.85;
    float thick = period * (0.26 + 0.1 * wave);

    // Chevron pointing along the stroke, with rounded corners
    float r = 3.0;
    float band = abs(x - 0.5 * h * slant + abs(v) * slant) * inversesqrt(1.0 + slant * slant)
                 - 0.5 * thick + r;
    float len = abs(v) - h + r;
    float d = length(max(vec2(band, len), 0.0)) + min(max(band, len), 0.0) - r;

    // Fill color moves between three colors along the stroke
    vec4 fillCol = t < 0.5 ? mix(colorA, colorB, t * 2.0) : mix(colorB, colorC, t * 2.0 - 1.0);
    fillCol *= 0.55 + 0.6 * wave;
    fillCol += 0.25 * smoothstep(0.0, h, -v) * vec4(1.0, 1.0, 1.0, 0.0);

    float aa = max(fwidth(d), 0.7);
    float inside = 1.0 - smoothstep(-0.5 * aa, 0.5 * aa, d);
    float core = 1.0 - smoothstep(-2.6 - 0.5 * aa, -2.6 + 0.5 * aa, d);
    vec4 col = mix(outline, fillCol, core) * inside;

    // Soft glow around the dashes
    float glow = (1.0 - inside) * 0.5 * exp(-max(d, 0.0) / 4.0) * (0.4 + 0.6 * wave);
    col += mix(colorA, colorC, t) * glow;
    fragColor = min(col, vec4(1.0));
}
