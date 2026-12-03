// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#version 440

QC_BRUSH

// Fills: the position inside the bounds in red and green, the local x / 200
// in blue. Strokes: the distance along the stroke / 200 in red, and the
// x of the tangent in green.
void main()
{
    if (qc_drawType == QC_DRAW_STROKE)
        fragColor = vec4(qc_strokeDistance / 200.0, qc_strokeTangent.x, 0.0, 1.0);
    else
        fragColor = vec4(qc_objectPosition, qc_position.x / 200.0, 1.0);
}
