// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#version 440

QC_BRUSH

uniform float discardX = 200.0;

// Discards the pixels left of discardX, green elsewhere
void main()
{
    if (qc_position.x < discardX)
        discard;
    fragColor = vec4(0.0, 1.0, 0.0, 1.0);
}
