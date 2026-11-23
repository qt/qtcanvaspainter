// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#version 440

// A vertex shader built against the 6.12 custom brush include, whose uniform
// block at binding 0 is called vertUBuf. Must be rejected at run time.

layout(location = 0) in vec2 vertex;

layout(std140, binding = 0) uniform vertUBuf {
    vec4 viewRect;
    int ndcIsYDown;
    vec4 customMatrix;
};

void main()
{
    gl_Position = vec4(vertex / viewRect.zw + customMatrix.xy * float(ndcIsYDown), 0.0, 1.0);
}
