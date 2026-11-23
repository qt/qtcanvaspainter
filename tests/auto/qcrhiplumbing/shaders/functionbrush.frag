// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#version 440

QC_BRUSH

uniform color leftColor = "#ff0000";
uniform sampler2D rightTexture;

// Left half of the shape is leftColor, right half comes from the texture.
void main()
{
    fragColor = qc_objectPosition.x < 0.5 ? leftColor : texture(rightTexture, qc_objectPosition);
}
