// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#version 440

QC_BRUSH

QC_UNIFORMS {
    layout(row_major) mat2 rowMajor;
    vec4 color;
};

void main()
{
    fragColor = color + vec4(rowMajor[0][1], rowMajor[1][0], 0.0, 0.0);
}
