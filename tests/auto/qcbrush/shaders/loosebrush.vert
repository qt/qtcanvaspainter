// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#version 440

QC_BRUSH

// Shared with the fragment shader
uniform float radius = 2.5;
// Only in this shader, still part of the same uniform block
uniform vec2 offset;
uniform sampler2D displacement;

void main()
{
    qc_position = qc_position + offset * radius + textureLod(displacement, vec2(0.5), 0.0).xy;
}
