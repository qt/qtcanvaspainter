// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#version 440

QC_BRUSH

// Conflicts with texturea.frag: another name at index 0, and the same name at
// another index
QC_TEXTURE(0, displacement);
QC_TEXTURE(1, pigment);

void main()
{
    qc_position += textureLod(displacement, vec2(0.5), 0.0).xy
            + textureLod(pigment, vec2(0.5), 0.0).xy;
}
