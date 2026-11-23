// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#version 440

QC_BRUSH

uniform sampler2D source;

// Samples the texel centers when the shape is an integer factor smaller
// than the texture.
void main()
{
    fragColor = texture(source, qc_objectPosition + 0.5 / vec2(textureSize(source, 0)));
}
