// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

#version 440

// A ring of bars lit up to a value, in a glow with streaming stars. Drawn
// along the straight stroke that the vertex shader bends into the ring.

QC_BRUSH

uniform color color1 = "#ffffff";    // Of the lit bars at the start
uniform color color2 = "#ffffff";    // Of the lit bars at the end
uniform color offColor = "#20808080";
uniform color glowColor = "#00000000"; // Alpha 0 makes the glow the color of the bars
uniform float value = 0.5;           // The lit part, from 0 to 1
uniform float bars = 20.0;
uniform float thickness = 10.0;      // Of the bars, the stroke is wider for the glow
uniform float distribution = 0.5;    // The width of a bar, relative to its slot
uniform float smoothness = 1.0;      // Of the edges of the bars, in pixels
uniform float glowSize = 6.0;        // In pixels, 0 for no glow or stars
uniform float glowBloom = 1.0;
uniform float stars = 1.0;           // 0 for no stars
uniform sampler2D rain;              // Tiling streaks in the alpha, heads down, for the stars

void main()
{
    float u = clamp(qc_strokeDistance / max(qc_strokeLength, 1.0), 0.0, 1.0);
    float signedAcross = qc_strokeAcross * qc_strokeWidth * 0.5;
    float across = abs(signedAcross);
    // The length of a slot along the bent ring, at this distance from the center
    float arc = spanAngle * (radius + signedAcross);
    float slot = arc / bars;
    float along = u * bars;
    float k = floor(along);
    float halfWidth = distribution * slot * 0.5;

    // The bar of this slot. The bar at the end of the lit part lights up
    // gradually.
    float s = max(smoothness, 0.5);
    float dx = abs(fract(along) - 0.5) * slot;
    float mask = (1.0 - smoothstep(halfWidth - s, halfWidth + s, dx))
            * (1.0 - smoothstep(thickness * 0.5 - s, thickness * 0.5 + s, across));
    float lit = clamp(value * bars - k, 0.0, 1.0);
    vec4 barColor = mix(color1, color2, u);
    vec4 c = mix(offColor, barColor, lit);
    vec4 bar = c * mask; // The colors are premultiplied
    if (glowSize <= 0.0) {
        fragColor = bar;
        return;
    }

    // The glow: a smooth band along the lit part, fading away from the bars
    float litBand = 1.0 - smoothstep(value - 0.5 / bars, value + 0.5 / bars, u);
    float outside = max(0.0, across - thickness * 0.5);
    float halo = litBand * exp(-outside / glowSize) * (0.35 + 0.65 * distribution);
    float near = litBand * exp(-pow(outside / (glowSize * 0.6), 2.0)) * 0.3;

    // Twinkling stars: the rain texture in three layers of sizes and speeds
    float star = 0.0;
    if (stars > 0.0) {
        float t = qc_time;
        vec2 p = vec2(u * arc, signedAcross);
        for (int j = 0; j < 3; ++j) {
            float size = glowSize * (40.0 - 9.0 * float(j)); // Of the texture, across
            float drift = t * glowSize * (5.0 + 3.0 * float(j));
            star += texture(rain, vec2(p.y / size + 0.31 * float(j), (p.x - drift) / (size * 2.0))).a;
        }
        float twinkle = 0.5 + 0.5 * sin(p.x / glowSize * 0.35 - t * 2.3) * sin(p.y / glowSize * 0.9 + t * 1.7);
        star *= stars * exp(-outside / (glowSize * 2.0)) * (0.7 + 0.3 * litBand) * (0.5 + 1.0 * twinkle);
    }

    // A dark shadow around the bars, to lift them from the stars
    float soft = glowSize * 0.5;
    float shadow = (1.0 - smoothstep(halfWidth - soft, halfWidth + soft, dx))
            * (1.0 - smoothstep(thickness * 0.5 - soft, thickness * 0.5 + soft * 1.5, across));
    shadow *= 0.55;

    vec3 barRgb = barColor.rgb / max(barColor.a, 1.0e-4);
    vec3 glowRgb = barRgb * (1.0 - glowColor.a) + glowColor.rgb;
    vec4 glow = vec4(glowRgb, 1.0) * clamp((halo + near) * glowBloom * 0.3, 0.0, 1.0);
    glow += vec4(1.0) * min(star * 1.3, 1.0);
    // Faded out at the ends of the stroke
    float ends = smoothstep(0.0, glowSize * 4.0, u * arc) * smoothstep(0.0, glowSize * 4.0, (1.0 - u) * arc);
    glow = min(glow, vec4(1.0)) * ends;
    // The shadow over the glow, and the bars over them
    vec4 under = glow * (1.0 - shadow) + vec4(0.0, 0.0, 0.0, shadow * ends);
    fragColor = bar + under * (1.0 - bar.a);
}
