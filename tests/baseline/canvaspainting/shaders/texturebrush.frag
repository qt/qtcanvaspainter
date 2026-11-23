// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#version 440

QC_BRUSH

uniform color tint = "#ffffff";
uniform float tileSize = 32.0;
uniform vec2 center = vec2(0.5);
uniform float rings = 3.0;
uniform bool showTile = true;
uniform sampler2D tile;
uniform sampler2D palette;

// Rings of the palette around the center of the bounds, with a tile repeated
// in the user space
void main()
{
    const float d = 2.0 * distance(qc_objectPosition, center);
    const vec4 ring = texture(palette, vec2(fract(d * rings), 0.5));
    const vec4 t = texture(tile, qc_position / tileSize);
    fragColor = (showTile ? mix(ring, t, 0.5) : ring) * tint;
}
