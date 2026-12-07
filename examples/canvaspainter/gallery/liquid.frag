// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

#version 440

// A glass container filled with liquid up to a level, with a wavy surface
// and rising bubbles. The brush fills the whole container, the level is a
// uniform. Adapted from the bars of the Orbit example.

QC_BRUSH

const float TAU = 6.28318530718;

uniform color liquidColor = "#5ad2ff";
uniform float level = 0.5; // Of the liquid, from 0 at the bottom to 1 at the top
uniform float seed = 0.0;  // Makes the waves and bubbles move differently

float hash(vec2 p)
{
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

// A bubble: a thin bright rim, a clear middle, and a highlight up left.
// d is the position from the center, y up.
float bubble(vec2 d, float radius)
{
    float len = length(d);
    float rim = exp(-pow((len - radius) / 0.6, 2.0));
    float inside = (1.0 - smoothstep(radius - 0.6, radius, len)) * 0.15;
    vec2 spot = d - vec2(-0.4, 0.4) * radius;
    float highlight = exp(-dot(spot, spot) / max(radius * radius * 0.06, 0.15));
    return rim * 0.8 + inside + highlight;
}

void main()
{
    float x = qc_objectPosition.x * qc_size.x;
    float y = (1.0 - qc_objectPosition.y) * qc_size.y; // Up from the bottom
    float t = qc_time;

    // Waves on the surface
    float surface = level * qc_size.y + 2.0 * sin(x * 0.09 + t * 3.5 + seed * 5.0);
    float aa = max(fwidth(y), 1.0e-3);
    float liquid = 1.0 - smoothstep(surface - aa, surface + aa, y);

    // Deeper towards the bottom, a bright line at the surface
    vec3 color = liquidColor.rgb * mix(0.55, 1.1, clamp(y / max(surface, 1.0), 0.0, 1.0));
    color = mix(color, vec3(1.0), 0.7 * exp(-abs(y - surface) / 1.8) * liquid);

    // Bubbles rising in columns, wobbling and growing on the way up
    const float column = 14.0;
    const float rowHeight = 28.0;
    float bubbles = 0.0;
    for (int i = 0; i < 2; ++i) {
        // Two staggered sets of columns, so that the bubbles do not line up
        float cx = x + float(i) * column * 0.5;
        float col = floor(cx / column);
        float speed = 18.0 + 22.0 * hash(vec2(col, seed + float(i)));
        float rise = y - t * speed;
        float row = floor(rise / rowHeight);
        float h = hash(vec2(col + seed * 13.0 + float(i) * 71.0, row));
        float radius = 0.8 + 3.4 * pow(fract(h * 7.0), 3.0);
        radius *= 0.75 + 0.4 * clamp(y / max(surface, 1.0), 0.0, 1.0);
        float wobble = 1.5 * sin(rise * 0.18 + h * TAU);
        vec2 d = vec2(fract(cx / column) * column - column * 0.5 - wobble,
                      fract(rise / rowHeight) * rowHeight - rowHeight * 0.5);
        bubbles += step(0.55, h) * bubble(d, radius);
    }
    // No bubbles in the air, and they fade out at the surface
    bubbles *= liquid * smoothstep(0.0, 5.0, surface - y);
    color = mix(color, vec3(1.0), clamp(bubbles, 0.0, 1.0) * 0.75);

    // The glass: a highlight along the longer side, faint where empty
    float side = qc_size.x > qc_size.y ? qc_objectPosition.y - 0.18 : qc_objectPosition.x - 0.28;
    float gloss = exp(-pow(side * 7.0, 2.0));
    float alpha = mix(0.10, 0.95, liquid);
    color = mix(liquidColor.rgb * 0.5, color, liquid) + gloss * 0.22;
    fragColor = vec4(min(color, vec3(1.0)) * alpha, alpha);
}
