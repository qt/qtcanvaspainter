// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#version 440

QC_BRUSH

// The same members as in layoutb.frag, in another order
QC_UNIFORMS {
    vec4 first;
    vec4 second;
};

void main()
{
    fragColor = first + second;
}
