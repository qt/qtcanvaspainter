// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#version 440

QC_BRUSH

QC_UNIFORMS {
    vec4 leftColor;
    vec2 offset;
};

// Moves the geometry by offset, the brush stays in the original coordinates
void main()
{
    qc_position += offset;
}
