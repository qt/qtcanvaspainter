// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#version 440

QC_BRUSH

uniform vec2 offset;
uniform vec2 scale = vec2(1.0); // Negative values mirror the shape

void main()
{
    qc_position = qc_position * scale + offset;
}
