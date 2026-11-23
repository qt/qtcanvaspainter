// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#version 440

QC_BRUSH

uniform float amplitude = 6.0;
uniform float wavelength = 80.0;

// Waves of the vertices in the user space
void main()
{
    qc_position.y += amplitude * sin(6.2831853 * qc_position.x / wavelength + qc_time);
}
