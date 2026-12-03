// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#version 440

QC_BRUSH

// Moves the stroke down by its length, and widens it by 10 on both sides
void main()
{
    qc_position.y += qc_strokeLength;
    qc_position += qc_strokeNormal * qc_strokeAcross * 10.0;
}
