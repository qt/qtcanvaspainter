// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

#version 440

QC_BRUSH

// Flames along strokes, or rising from the bottom of fills. The noise texture
// holds three independent, tileable noises in its color channels, so a few
// texture reads replace the procedural noise octaves.

uniform sampler2D noiseTexture;
uniform color coreColor = "#fff6d0"; // Color of the hottest part of the flames
uniform color flameColor = "#ff8a1c"; // Color of the flames
uniform color tipColor = "#d0200a"; // Color of the flame tips
uniform float speed = 1.0; // Speed of the flames
uniform float flameSize = 1.0; // Scale of the flame details
uniform float drift = 1.0; // Speed of the flow along the stroke, negative reverses it

void main()
{
    // p.x is along the flame source and p.y across it. across is 0 at the
    // source and 1 at the edge of the flames.
    vec2 p;
    float across;
    if (qc_drawType == QC_DRAW_STROKE) {
        across = abs(qc_strokeAcross);
        p = vec2(qc_strokeDistance, qc_strokeAcross * 0.5 * qc_strokeWidth);
    } else {
        across = 1.0 - qc_objectPosition.y;
        p = vec2(qc_position.x, -qc_position.y);
    }

    // Flames are longer along the source than across it. The layers of noise
    // move at different speeds, so the flames change their shape.
    vec2 uv = p / (flameSize * vec2(160.0, 50.0));
    float t = qc_time * speed;
    vec2 warp = texture(noiseTexture, 0.5 * uv + t * vec2(-0.08 * drift, 0.15)).rg - 0.5;
    float n1 = texture(noiseTexture, uv + t * vec2(-0.3 * drift, -0.6) + 0.6 * warp).b;
    float n2 = texture(noiseTexture, 2.3 * uv + t * vec2(-0.8 * drift, 0.9) + warp).r;
    float n = smoothstep(0.15, 0.85, 0.6 * n1 + 0.4 * n2);

    // Flame tongues reach further where the noise is higher
    float reach = 0.2 + 0.9 * n;
    float body = clamp(1.0 - across / reach, 0.0, 1.0);
    float heat = body * (0.6 + 0.7 * n);
    // A thin, flickering core along the source
    float core = smoothstep(0.22, 0.0, across + 0.25 * (0.5 - n2)) * (0.2 + 0.9 * n1);
    // A faint haze between the flames
    float haze = 0.3 * (1.0 - across) * (1.0 - across);

    vec4 color = mix(tipColor, flameColor, smoothstep(0.15, 0.7, heat));
    color = mix(color, coreColor, clamp(core + smoothstep(0.9, 1.3, heat), 0.0, 1.0));
    float alpha = clamp(max(max(smoothstep(0.0, 1.0, heat) * 0.85, haze), core), 0.0, 1.0);
    // Colors are premultiplied. A lower alpha adds the flames on top of what
    // is under them, so they glow.
    fragColor = color * alpha * vec4(1.0, 1.0, 1.0, 0.7);
}
