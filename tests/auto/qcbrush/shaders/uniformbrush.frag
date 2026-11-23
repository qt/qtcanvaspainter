// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#version 440

QC_BRUSH

QC_UNIFORMS {
    vec4 color;
    vec2 center;
    float radius;
    int count;
    vec3 tint;
    mat3 paintMatrix;
    mat4 projection;
    float weights[4];
    ivec2 cells;
    bool enabled;
};

QC_TEXTURE(0, grain);
QC_TEXTURE(2, pattern);

void main()
{
    vec2 p = qc_objectPosition;
    float w = weights[0] + weights[1] + weights[2] + weights[3];
    vec3 m = paintMatrix * vec3(p, 1.0);
    vec4 proj = projection * vec4(m, 1.0);
    vec4 c = color * texture(grain, p) * texture(pattern, center + radius * p);
    c += vec4(tint, 0.0) * float(count + cells.x + cells.y) * w + 0.0 * proj;
    fragColor = enabled ? c : vec4(0.0);
}
