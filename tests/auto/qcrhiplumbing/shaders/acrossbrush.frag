// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#version 440

QC_BRUSH

// Uses only the position across the stroke
void main()
{
    fragColor = vec4(qc_strokeAcross * 0.5 + 0.5, 0.0, 0.0, 1.0);
}
