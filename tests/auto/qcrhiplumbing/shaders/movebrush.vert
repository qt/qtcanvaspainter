// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#version 440

QC_BRUSH

uniform vec2 offset;
uniform vec2 bandY = vec2(-1.0e9, 1.0e9);

// Moves the vertices inside the vertical band by offset
void main()
{
    if (qc_position.y > bandY.x && qc_position.y < bandY.y)
        qc_position += offset;
}
