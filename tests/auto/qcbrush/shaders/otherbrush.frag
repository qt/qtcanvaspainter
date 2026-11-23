// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#version 440

QC_BRUSH

QC_UNIFORMS {
    float radius;
    vec4 color;
    vec2 center3D;
};

QC_TEXTURE(1, pattern);

void main()
{
    fragColor = color * radius * texture(pattern, center3D);
}
