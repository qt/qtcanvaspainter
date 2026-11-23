// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#version 440

// A brush shader built against the 6.11 custom brush include, whose uniform
// block at binding 1 is called commonUBuf. Must be rejected at run time.

layout(location = 0) in vec2 texCoord;
layout(location = 1) in vec2 fragCoord;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 1) uniform commonUBuf {
    mat3 scissorMat;
    vec2 scissorExt;
    vec2 scissorScale;
    float alphaMult;
    float strokeThr;
    float fontAlphaMin;
    float fontAlphaMax;
    vec4 colorEffects;
    int texType;
    int type;
    float globalAlpha;
    int unused1;
    float iTime;
    int alphaIsRed;
    float unused2;
    float unused3;
    vec4 data1;
    vec4 data2;
    vec4 data3;
    vec4 data4;
    vec4 unused4[2];
};

void main()
{
    fragColor = data1 * globalAlpha;
}
