// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#version 440

QC_BRUSH

uniform float amplitude = 6.0;
uniform color color = "#2cde85";

// Shaded from the top to the bottom, more with larger waves
void main()
{
    fragColor = vec4(color.rgb * (1.0 - 0.04 * amplitude * qc_objectPosition.y), color.a);
}
