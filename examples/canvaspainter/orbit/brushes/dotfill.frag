// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

#version 440

// The areas under the lines of the throughput chart: a grid of glowing dots,
// like a LED display, fading down from the line. A sweep lights up the dots
// as it runs over them.

QC_BRUSH

const float TAU = 6.28318530718;

uniform color fillColor = "#785ef2ff"; // The alpha is the opacity at the top
uniform vec2 range = vec2(0.0, 300.0); // The top and the bottom of the fade
uniform float spacing = 8.0;           // Of the dots

float hash(vec2 p)
{
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

void main()
{
    float y = clamp((qc_position.y - range.x) / max(range.y - range.x, 1.0), 0.0, 1.0);
    float fade = pow(1.0 - y, 1.3);

    // Round, antialiased dots, each flickering slowly on its own
    vec2 cell = floor(qc_position / spacing);
    vec2 d = qc_position - (cell + 0.5) * spacing;
    float aa = max(fwidth(qc_position.x), 1.0e-3);
    float dotMask = 1.0 - smoothstep(spacing * 0.2 - aa, spacing * 0.2 + aa, length(d));
    float h = hash(cell);
    float flicker = 0.55 + 0.45 * sin(qc_time * (0.8 + 1.5 * h) + h * TAU);

    // The sweep runs from left to right and wraps outside the area
    float sweepX = fract(qc_time * 0.15) * 1.6 - 0.3;
    float sweep = exp(-pow((qc_objectPosition.x - sweepX) * 6.0, 2.0));

    float alpha = fillColor.a * fade * (0.3 + dotMask * (1.1 * flicker + 1.6 * sweep));
    alpha = min(alpha, 1.0);
    // Mixed with white unpremultiplied, the colors are premultiplied
    vec3 rgb = fillColor.rgb / max(fillColor.a, 1.0e-4);
    vec3 color = mix(rgb, vec3(1.0), dotMask * sweep * 0.6);
    fragColor = vec4(color * alpha, alpha);
}
