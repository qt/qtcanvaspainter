// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

#version 440

// The nodes of the node graph: glowing orbs with a ring of turning arcs, each
// a closed circle stroked from its center out past the orb.

QC_BRUSH

const float TAU = 6.28318530718;

uniform color rimColor = "#ffb454";
uniform color coreColor = "#20140f";
uniform float glow = 1.0;       // Less on light backgrounds
uniform float highlight = 0.0;  // The node under the mouse

void main()
{
    // A clockwise stroke 1.6 radii wide around a circle of 0.8 radii
    //! [polar]
    float x = 0.8 * (1.0 - qc_strokeAcross); // 0 center, 1 rim
    float angle = qc_strokeDistance / max(qc_strokeLength, 1.0) * TAU;
    //! [polar]
    float aa = fwidth(x) * 0.7;
    float t = qc_time;

    // The orb: dark in the middle, lit towards the rim
    float disc = 1.0 - smoothstep(1.0 - aa, 1.0 + aa, x);
    vec3 core = coreColor.rgb / max(coreColor.a, 1.0e-4); // Unpremultiplied
    vec3 inside = mix(core, rimColor.rgb, pow(x, 4.0) * 0.55);
    float rim = exp(-pow((x - 0.93) / 0.07, 2.0));
    // A spark running around the rim
    float spark = pow(0.5 + 0.5 * cos(angle - t * (1.2 + 0.4 * highlight)), 24.0) * rim;
    inside += rimColor.rgb * rim * (0.7 + 0.3 * highlight) + vec3(spark);

    // Three arcs turning around the orb, and a soft halo
    float ringRadius = 1.22 + 0.06 * highlight;
    float ring = exp(-pow((x - ringRadius) / 0.045, 2.0));
    float arcs = smoothstep(0.1, 0.4, sin(angle * 3.0 + t * (0.6 + 0.45 * highlight)));
    float halo = exp(-max(x - 1.0, 0.0) * 4.0) * (1.0 - smoothstep(1.4, 1.6, x));
    float outer = ring * arcs * (0.5 + 0.5 * highlight) + halo * glow * (0.25 + 0.5 * highlight);
    vec3 outside = rimColor.rgb * outer;

    float alpha = disc * coreColor.a + (1.0 - disc) * clamp(outer, 0.0, 1.0);
    vec3 rgb = inside * disc * coreColor.a + outside * (1.0 - disc);
    fragColor = vec4(min(rgb, vec3(max(alpha, 0.0))), alpha);
}
