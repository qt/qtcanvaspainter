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

void main()
{
    qc_position += radius * sin(qc_time) * center;
}
