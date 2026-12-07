// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

#version 440

// Tubes with pulses of data flowing along the stroke. Adapted from the lines
// of the Orbit example.

QC_BRUSH

uniform color lineColor = "#5ef2ff";
uniform float speed = 220.0;   // Of the pulses, in pixels per second
uniform float spacing = 240.0; // Between the pulses, in pixels
uniform float fadeIn = 80.0;   // Length of the fade in at the start of the stroke

void main()
{
    // Lit from above: brighter in the middle of the tube. A little dimmed,
    // so that the pulses stand out.
    float across = qc_strokeAcross;
    float tube = 1.0 - across * across;
    vec3 color = lineColor.rgb * (0.45 + 0.4 * tube);

    // A pulse is a white hot head with a long tail of the line color
    // The spacing is rounded so that the pulses continue over the start of
    // closed subpaths.
    float gap = qc_strokeLength / max(round(qc_strokeLength / spacing), 1.0);
    float t = fract((qc_strokeDistance - qc_time * speed) / gap);
    float tail = pow(t, 4.0) * (1.0 - smoothstep(0.96, 1.0, t));
    float head = smoothstep(0.88, 0.97, t) * (1.0 - smoothstep(0.97, 1.0, t));
    // The pulses fade in at the start of the line
    float start = fadeIn > 0.0 ? smoothstep(0.0, fadeIn, qc_strokeDistance) : 1.0;
    color += lineColor.rgb * tail * 0.8 * start;
    color = mix(color, vec3(1.0), head * (0.5 + 0.5 * tube) * start);
    fragColor = vec4(min(color, vec3(1.0)), 1.0);
}
