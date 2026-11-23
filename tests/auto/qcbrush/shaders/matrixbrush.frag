// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#version 440

QC_BRUSH

// mat2 columns are padded to 16 bytes in std140
QC_UNIFORMS {
    mat2 rotation;
    mat2 steps[9];
};

void main()
{
    vec2 p = rotation * qc_objectPosition;
    for (int i = 0; i < 9; ++i)
        p = steps[i] * p;
    fragColor = vec4(p, 0.0, 1.0);
}
