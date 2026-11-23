// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

#version 440

// The background galaxy: spiral arms of gas and stars that the pointer
// pushes away, painted in one fill. The gas comes from tiling noise
// textures.

QC_BRUSH

const float TAU = 6.28318530718;

uniform vec2 center = vec2(750.0, 540.0);
uniform vec3 pointer = vec3(0.0); // Position, and the strength of the push
uniform color backgroundCenter = "#18223e";
uniform color backgroundEdge = "#05080f";
uniform color gas1 = "#27c6f2";
uniform color gas2 = "#8b5cf6";
uniform color gas3 = "#ff4d8d";
uniform color glow = "#5ef2ff"; // Under the pointer
uniform float dark = 1.0;       // 0 on a light background, 1 on a dark one
uniform sampler2D clouds; // Gray noise, the density of the gas
uniform sampler2D fog;    // Colored noise, the mix of the gas colors

float hash(vec2 p)
{
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

vec2 rotate(vec2 v, float a)
{
    float c = cos(a);
    float s = sin(a);
    return vec2(c * v.x - s * v.y, s * v.x + c * v.y);
}

void main()
{
    // The pointer pushes the galaxy away
    vec2 pos = qc_position;
    vec2 fromPointer = pos - pointer.xy;
    float dist = length(fromPointer);
    pos -= fromPointer / max(dist, 1.0) * pointer.z * 110.0 * exp(-dist * dist / 26000.0);

    // The galaxy is a flattened disc, r is the radius in the disc. It turns
    // as a whole, so all the parts move the same way.
    vec2 q = (pos - center) / vec2(1.76, 0.99);
    vec2 disc = rotate(q, -qc_time * 0.03);
    float r = length(disc);
    float angle = atan(disc.y, disc.x);

    // Three spiral arms of gas
    float arm = 0.5 + 0.5 * cos(3.0 * (angle - r * 0.012));
    vec2 uv = disc / 620.0;
    float gas = 0.6 * texture(clouds, uv).r + 0.4 * texture(clouds, uv * 2.3 + 0.37).r;
    float density = pow(arm, 2.0) * smoothstep(0.25, 0.75, gas) * smoothstep(20.0, 90.0, r)
            * exp(-r / 330.0);
    density = 1.4 * density + 0.9 * exp(-r / 55.0); // The bright core
    vec3 mixWeights = pow(texture(fog, disc / 900.0 + 0.5).rgb, vec3(2.0)) + 1.0e-3;
    vec3 gasColor = (gas1.rgb * mixWeights.r + gas2.rgb * mixWeights.g + gas3.rgb * mixWeights.b)
            / (mixWeights.r + mixWeights.g + mixWeights.b);

    // Stars, twinkling, more of them in the arms. The cells are round on
    // the screen, not flattened like the disc.
    vec2 starPos = disc * vec2(1.76, 0.99) / 8.0;
    vec2 cell = floor(starPos);
    float h = hash(cell);
    vec2 inCell = (fract(starPos) - (0.25 + 0.5 * vec2(h, hash(cell + 7.7)))) * 8.0;
    float twinkle = 0.55 + 0.45 * sin(qc_time * (1.5 + 2.5 * h) + h * TAU);
    float size = 0.6 + 1.4 * fract(h * 13.0);
    float stars = step(0.9 - 0.15 * arm, h) * exp(-dot(inCell, inCell) / (size * size)) * twinkle
            * (0.35 + 0.65 * exp(-r / 420.0));

    float edge = length(qc_position - center) / 1100.0;
    vec3 color = mix(backgroundCenter.rgb, backgroundEdge.rgb, smoothstep(0.0, 1.0, edge));
    // Glowing gas on the dark background, tinted gas on the light one
    vec3 lit = color + gasColor * density;
    vec3 tinted = mix(color, gasColor, clamp(density, 0.0, 0.9));
    color = mix(tinted, lit, dark);
    color = mix(color, mix(gasColor, vec3(1.0), 0.7), clamp(stars, 0.0, 1.0) * mix(0.6, 1.0, dark));
    color = mix(color, glow.rgb, 0.25 * pointer.z * exp(-dist * dist / 30000.0));
    fragColor = vec4(min(color, vec3(1.0)), 1.0);
}
