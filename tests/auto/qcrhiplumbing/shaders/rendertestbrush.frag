// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#version 440

QC_BRUSH

QC_UNIFORMS {
    vec4 leftColor;
    vec2 offset;
};

QC_TEXTURE(1, rightTexture);

// Left half of the shape is leftColor, right half comes from the texture.
void main()
{
    vec2 p = qc_objectPosition;
    fragColor = p.x < 0.5 ? leftColor : texture(rightTexture, p);
}
