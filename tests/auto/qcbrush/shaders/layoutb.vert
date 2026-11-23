// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#version 440

QC_BRUSH

QC_UNIFORMS {
    vec4 second;
    vec4 first;
};

void main()
{
    qc_position += first.xy + second.xy;
}
