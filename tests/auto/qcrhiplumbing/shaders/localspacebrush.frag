// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#version 440

QC_BRUSH

// The position inside the bounds in red and green, the local x / 200 in blue
void main()
{
    fragColor = vec4(qc_objectPosition, qc_position.x / 200.0, 1.0);
}
