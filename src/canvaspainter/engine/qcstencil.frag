// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#version 440

// The stencil-only passes of custom brushes, which must not discard any
// fragments, and must not use the resources of the vertex shader of a brush.

layout(location = 0) out vec4 fragColor;

void main()
{
    fragColor = vec4(0.0);
}
