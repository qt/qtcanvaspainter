// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

#version 440

// The dial of the clock: layers of a network of light flowing out from the
// middle, lit up by the second hand.

QC_BRUSH

const float TAU = 6.28318530718;

uniform color dialColor = "#202830";    // The alpha is the opacity of the dial
uniform color lightColor = "#ffb454";   // Of the network
uniform vec2 center = vec2(0.0);
uniform float radius = 100.0;
uniform float lightAngle = 0.0;         // Of the second hand, in radians, clockwise from the right

const int Layers = 3;

float hash(vec2 p)
{
    p = fract(p * vec2(234.34, 435.345));
    p += dot(p, p + 34.23);
    return fract(p.x * p.y);
}

// The node of a cell, wandering around the middle of the cell
vec2 node(vec2 cell, float t)
{
    float h = hash(cell);
    float k = hash(cell + 17.0);
    return cell + 0.5 + 0.38 * vec2(sin(t * (0.4 + h) + h * TAU), cos(t * (0.3 + k) + k * TAU));
}

// A thread from a to b: bright near the line, fainter when the nodes are far
// apart, so that the links appear and vanish as the nodes move
float thread(vec2 p, vec2 a, vec2 b, float width)
{
    vec2 pa = p - a, ba = b - a;
    float h = clamp(dot(pa, ba) / dot(ba, ba), 0.0, 1.0);
    float d = length(pa - ba * h);
    float len = length(ba);
    float strength = 1.0 - smoothstep(0.7, 1.4, len);
    return (1.0 - smoothstep(width * 0.5, width * 1.5, d)) * strength;
}

// One layer of the network at the position p, in cells
float network(vec2 p, float t, float pixel, float seed)
{
    vec2 cell = floor(p);
    vec2 nodes[9];
    for (int i = 0; i < 9; ++i)
        nodes[i] = node(cell + vec2(i % 3 - 1, i / 3 - 1) + seed, t) - seed;
    // Threads from the node of this cell to its neighbors, and between the
    // side neighbors, which covers the threads crossing this cell
    float width = max(pixel * 1.2, 0.02);
    float light = 0.0;
    for (int i = 0; i < 9; ++i) {
        if (i != 4)
            light += thread(p, nodes[4], nodes[i], width);
    }
    light += thread(p, nodes[1], nodes[3], width) + thread(p, nodes[1], nodes[5], width)
            + thread(p, nodes[7], nodes[3], width) + thread(p, nodes[7], nodes[5], width);
    // The nodes glow, and flare up one at a time
    for (int i = 0; i < 9; ++i) {
        vec2 d = p - nodes[i];
        float h = hash(cell + vec2(i % 3 - 1, i / 3 - 1) + seed + 3.1);
        float flare = pow(0.5 + 0.5 * sin(t * 0.9 + h * 40.0), 24.0);
        light += (0.0015 + 0.02 * flare) / max(dot(d, d), 0.0004) * (1.0 - smoothstep(0.2, 0.5, length(d)));
    }
    return light;
}

void main()
{
    vec2 d = (qc_position - center) / radius;
    float r = length(d);
    float t = qc_time;
    float pixel = 1.0 / radius;

    // The whole network turns slowly
    float spin = t * 0.02;
    mat2 turn = mat2(cos(spin), sin(spin), -sin(spin), cos(spin));
    vec2 q = turn * d;

    // Layers flowing out from the middle: each grows and fades in and out,
    // and starts again small when it has passed
    float light = 0.0;
    for (int i = 0; i < Layers; ++i) {
        float depth = fract(t * 0.025 + float(i) / float(Layers));
        float scale = mix(9.0, 1.5, depth);
        float fade = smoothstep(0.0, 0.4, depth) * (1.0 - smoothstep(0.75, 1.0, depth));
        light += fade * network(q * scale, t * 0.6, pixel * scale, float(i) * 7.3);
    }

    // The second hand lights up the network next to it
    float a = atan(d.y, d.x);
    float sweep = exp(-(1.0 - cos(a - lightAngle)) * 6.0) * smoothstep(0.05, 0.3, r);
    light *= 0.45 + 0.9 * sweep;

    // Brighter in the middle, and a soft edge
    float glow = clamp(0.06 + light * 0.5, 0.0, 1.0) * (1.0 - r * r * 0.7);
    // Mixed unpremultiplied, the colors are premultiplied
    vec3 dialRgb = dialColor.rgb / max(dialColor.a, 1.0e-4);
    vec3 lightRgb = lightColor.rgb / max(lightColor.a, 1.0e-4);
    vec3 color = mix(dialRgb, lightRgb, glow);
    float alpha = dialColor.a * (1.0 - smoothstep(0.97, 1.0, r));
    fragColor = vec4(color * alpha, alpha);
}
