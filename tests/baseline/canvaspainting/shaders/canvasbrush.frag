// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#version 440

QC_BRUSH

uniform float speed = 1.0;

// Colors of the canvas position, with waves moving in time
void main()
{
    const vec2 c = qc_canvasPosition / qc_canvasSize;
    const float wave = 0.5 + 0.5 * sin(30.0 * c.x + 20.0 * c.y + speed * qc_time);
    fragColor = vec4(c.x, wave, 1.0 - c.y, 1.0);
}
