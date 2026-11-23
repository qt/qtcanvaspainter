// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#version 440

QC_BRUSH

uniform sampler2D tex0;
uniform sampler2D tex1;
uniform sampler2D tex2;
uniform sampler2D tex3;

vec4 bandColor(int band)
{
    const vec2 p = vec2(0.5);
    if (band == 0)
        return texture(tex0, p);
    if (band == 1)
        return texture(tex1, p);
    if (band == 2)
        return texture(tex2, p);
    return texture(tex3, p);
}

// Four vertical bands, each from its own texture
void main()
{
    fragColor = bandColor(int(qc_objectPosition.x * 4.0));
}
