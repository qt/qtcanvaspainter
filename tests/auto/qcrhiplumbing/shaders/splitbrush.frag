// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#version 440

QC_BRUSH

uniform float split = 0.5; // Fraction of the stroke length drawn red

// Red until split * length along the stroke, green after it. Fills and text
// have zero distance and length, so they are green.
void main()
{
    fragColor = qc_strokeDistance < split * qc_strokeLength ? vec4(1.0, 0.0, 0.0, 1.0)
                                                     : vec4(0.0, 1.0, 0.0, 1.0);
}
