// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#version 440

QC_BRUSH

// The position on the canvas relative to its size in red and green, the
// device pixel ratio / 4 in blue
void main()
{
    fragColor = vec4(qc_canvasPosition / qc_canvasSize, qc_dpr / 4.0, 1.0);
}
