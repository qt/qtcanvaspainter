// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

#version 440

// The links of the node graph, all stroked as one path: a thin core in a soft
// glow, with comets of light flowing from the start of each link to its end.

QC_BRUSH

uniform color lineColor = "#ffb454";
uniform color pulseColor = "#ffffff";
uniform float coreWidth = 2.0;  // The stroke is wider for the glow
uniform float speed = 90.0;     // Of the comets, per second
uniform float spacing = 240.0;  // Between the comets
uniform float glow = 1.0;       // Less on light backgrounds
uniform float highlight = 0.0;  // The links of the node under the mouse

void main()
{
    float halfWidth = qc_strokeWidth * 0.5;
    float d = abs(qc_strokeAcross) * halfWidth;
    float core = 1.0 - smoothstep(coreWidth * 0.5 - 0.7, coreWidth * 0.5 + 0.7, d);
    float halo = exp(-3.0 * d / halfWidth) * (1.0 - smoothstep(0.7, 1.0, d / halfWidth));

    // Comets with long tails, phased smoothly by the length of the link
    float s = qc_strokeDistance - qc_time * speed * (1.0 + highlight) - qc_strokeLength * 0.5;
    float f = fract(s / spacing);
    float comet = pow(f, 10.0) * (1.0 - smoothstep(0.97, 1.0, f));
    // Fading at the connectors
    float ends = smoothstep(0.0, 14.0, qc_strokeDistance) * smoothstep(0.0, 14.0, qc_strokeLength - qc_strokeDistance);
    comet *= ends;

    float line = core * (0.55 + 0.45 * highlight) + halo * glow * (0.25 + 0.35 * highlight);
    vec3 rgb = lineColor.rgb * line + mix(lineColor.rgb, pulseColor.rgb, 0.6) * comet * (core + halo * glow);
    float alpha = clamp(max(core * (0.6 + 0.4 * highlight), max(rgb.r, max(rgb.g, rgb.b))), 0.0, 1.0);
    fragColor = vec4(min(rgb, vec3(alpha)), alpha);
}
