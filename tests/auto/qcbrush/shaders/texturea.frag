// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#version 440

QC_BRUSH

QC_TEXTURE(0, pigment);

void main()
{
    fragColor = texture(pigment, qc_objectPosition);
}
