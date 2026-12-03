// Copyright (C) 2025 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#version 440

// No common.glsl: the uniform block at binding 1 is the one of the fragment
// shader, which differs for custom brushes, and OpenGL requires the blocks
// of the stages to match.

layout(location = 0) in vec2 vertex;
layout(location = 1) in vec2 tcoord;
// The outputs are named as in customfrag.glsl, OpenGL matches them by name
layout(location = 0) out vec2 qc_texCoord;
layout(location = 1) out vec2 qc_fragCoord;
#if defined(STROKE_DISTANCE) && !defined(CUSTOM_BRUSH)
#error "STROKE_DISTANCE requires CUSTOM_BRUSH"
#endif
#ifdef CUSTOM_BRUSH
// The position for the clipping of custom brushes
layout(location = 2) out vec2 qc_clipCoord;
#endif
#ifdef STROKE_DISTANCE
// For custom brushes using the stroke distance or frame
layout(location = 2) in vec2 strokeDistance;
layout(location = 3) in vec3 strokeFrame;
layout(location = 3) out vec2 qc_strokeData;
layout(location = 4) out vec3 qc_strokeFrameData;
#endif

layout(std140, binding = 0) uniform vertUBuf {
    vec4 viewRect;
    int ndcIsYDown;
#ifdef CUSTOM_MATRIX
    mat4 customMatrix;
#endif
} qc_vertU;

layout(std140, binding = 4) uniform vertUBuf2 {
    mat3 vertMatrix;
} qc_vertU2;

void main()
{
    qc_texCoord = tcoord;
    qc_fragCoord = vertex;
#ifdef CUSTOM_BRUSH
    qc_clipCoord = vertex;
#endif
#ifdef STROKE_DISTANCE
    qc_strokeData = strokeDistance;
    qc_strokeFrameData = strokeFrame;
#endif
    vec2 v = (qc_vertU2.vertMatrix * vec3(vertex, 1.0)).xy;

#ifdef CUSTOM_MATRIX
    gl_Position = qc_vertU.customMatrix * vec4(v, 0.0, 1.0);
#else
    if (qc_vertU.ndcIsYDown != 0)
        gl_Position = vec4(2.0 * (v.x + qc_vertU.viewRect.x) / qc_vertU.viewRect.z - 1.0, -1.0 + 2.0 * (v.y + qc_vertU.viewRect.y) / qc_vertU.viewRect.w, 0.0, 1.0);
    else
        gl_Position = vec4(2.0 * (v.x + qc_vertU.viewRect.x) / qc_vertU.viewRect.z - 1.0, 1.0 - 2.0 * (v.y + qc_vertU.viewRect.y) / qc_vertU.viewRect.w, 0.0, 1.0);
#endif
}
