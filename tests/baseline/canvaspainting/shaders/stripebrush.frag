// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#version 440

QC_BRUSH

QC_UNIFORMS {
    vec4 color1;
    vec4 color2;
    float stripes;
    float angle;
};

// Stripes across the bounds of the shape, darker in strokes
void main()
{
    const vec2 p = qc_objectPosition - 0.5;
    const float t = dot(p, vec2(cos(angle), sin(angle))) * stripes;
    const float s = smoothstep(0.4, 0.6, abs(fract(t) * 2.0 - 1.0));
    fragColor = mix(color1, color2, s);
    if (qc_drawType == QC_DRAW_STROKE)
        fragColor.rgb *= 0.6;
}
