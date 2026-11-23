// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#version 440

QC_BRUSH

uniform color tint = "#80ff0000"; // Tint of the brush
uniform float radius = 2.5;
uniform vec2 center = vec2(0.5);
uniform int count = 3;
uniform bool enabled = true;
uniform mat3 paintMatrix = mat3(1.0);
uniform ivec3 cells = ivec3(1, 2, 3);
uniform float weights[4];
uniform sampler2D grain;

/* uniform float commentedOut; */
// uniform float alsoCommentedOut;

void main()
{
    float d = distance(qc_objectPosition, center) * radius;
    vec3 p = paintMatrix * vec3(qc_position, 1.0);
    float w = weights[0] + weights[3] + float(cells.x + count);
    vec4 c = tint * texture(grain, p.xy) * (1.0 - d) * w;
    fragColor = enabled ? c * (0.5 + 0.5 * sin(qc_time)) : vec4(0.0);
}
