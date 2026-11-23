// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

#version 440

// Bends a horizontal stroke from center.x - radius to center.x + radius into
// an arc around the center.

QC_BRUSH

uniform vec2 center = vec2(0.0);
uniform float radius = 100.0;     // Of the middle of the stroke
uniform float startAngle = 0.0;   // In radians, clockwise from the right
uniform float spanAngle = 6.2832; // In radians

//! [vertex]
void main()
{
    float along = (qc_position.x - center.x + radius) / (2.0 * radius);
    float angle = startAngle + along * spanAngle;
    // The right edge of the stroke, below the line, goes outwards
    float r = radius + qc_position.y - center.y;
    qc_position = center + r * vec2(cos(angle), sin(angle));
}
//! [vertex]
