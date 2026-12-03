// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#version 440

QC_BRUSH

uniform int mode = 0;

// Mode 0: the tangent in red and green, across in blue.
// Mode 1: the normal in red and green.
// Mode 2: an image tiled along the stroke, u = distance and v = across.
void main()
{
    if (mode == 1) {
        fragColor = vec4(qc_strokeNormal * 0.5 + 0.5, 0.5, 1.0);
    } else if (mode == 2) {
        const vec2 uv = vec2(fract(qc_strokeDistance / 64.0), qc_strokeAcross * 0.5 + 0.5);
        fragColor = vec4(uv, uv.x * uv.y, 1.0);
    } else {
        fragColor = vec4(qc_strokeTangent * 0.5 + 0.5, qc_strokeAcross * 0.5 + 0.5, 1.0);
    }
}
