// Copyright (C) 2025 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only WITH Qt-GPL-exception-1.0

// Values of qc_drawType
#define QC_DRAW_FILL 0
#define QC_DRAW_STROKE 1
#define QC_DRAW_TEXT 2

QC_INTERNAL_INCLUDE "canvascommon.glsl"

layout(location = 0) in vec2 qc_vertexPos;
layout(location = 1) in vec2 qc_vertexTexCoord;
layout(location = 0) out vec2 qc_texCoord;
layout(location = 1) out vec2 qc_fragCoord;
// The position after main() moved it, for the clipping
layout(location = 2) out vec2 qc_clipCoord;
// The stroke frame includes the distance
#if defined(QC_STROKE_FRAME) && !defined(QC_STROKE_DISTANCE)
#define QC_STROKE_DISTANCE
#endif
#ifdef QC_STROKE_DISTANCE
// Distance and length
layout(location = 2) in vec2 qc_strokeDistanceInput;
layout(location = 3) out vec2 qc_strokeData;
#endif
#ifdef QC_STROKE_FRAME
// Tangent, and the position across the stroke
layout(location = 3) in vec3 qc_strokeFrameInput;
layout(location = 4) out vec3 qc_strokeFrameData;
#endif

// The vertex uniform blocks are versioned like the common block, see
// QCanvasShaderProgram::VertexUniformBlockName.
layout(std140, binding = 0) uniform qcCustomVertexV1 {
    vec4 viewRect;
    int ndcIsYDown;
    int qc_useCustomMatrix;
    mat4 customMatrix;
} qc_vertU;

layout(std140, binding = 4) uniform qcCustomVertexMatrixV1 {
    mat3 vertMatrix;
} qc_vertU2;

// Custom brushes use binding 1. The block name is versioned, it must match
// with QCanvasShaderProgram::BrushCommonUniformBlockName. Shaders baked
// against it must keep working, so additions only replace reserved fields.
layout(std140, binding = 1) uniform qcCustomBrushCommonV1 {
    mat3 qc_scissorMat;
    vec2 qc_scissorExt;
    vec2 qc_scissorScale;
    float qc_alphaMult;
    float qc_strokeThr;
    float qc_fontAlphaMin;
    float qc_fontAlphaMax;
    vec4 qc_colorEffects;
    int qc_texType;
    int qc_type;
    float qc_globalAlpha;
    int qc_unused0;
    // Custom brush input
    float qc_time;
    int qc_alphaIsRed;
    int qc_drawType;
    float qc_strokeWidth;
    vec4 qc_bounds;
    float qc_dpr;
    float qc_reserved0;
    vec2 qc_canvasSize;   // logical size of the canvas
    // The affine transforms from qc_fragCoord to the user space and to the
    // logical canvas space: the x and y axes, and the origins
    vec4 qc_localAxes;
    vec4 qc_canvasAxes;
    vec4 qc_origins;      // local in xy, canvas in zw
    vec4 qc_reserved1[3];
};

// Forwards the texture coordinate, the fragment position, and the stroke
// distance and frame to the fragment shader
void qc_forwardInputs() {
    qc_texCoord = qc_vertexTexCoord;
    qc_fragCoord = qc_vertexPos;
#ifdef QC_STROKE_DISTANCE
    qc_strokeData = qc_strokeDistanceInput;
#endif
#ifdef QC_STROKE_FRAME
    qc_strokeFrameData = qc_strokeFrameInput;
#endif
}

// Converts a position between the coordinates of the vertices and the user
// space, the coordinates the shape was drawn with.
vec2 qc_toLocal(vec2 pos) {
    return qc_localAxes.xy * pos.x + qc_localAxes.zw * pos.y + qc_origins.xy;
}
vec2 qc_fromLocal(vec2 local) {
    // The inverse of the affine transform of qc_toLocal()
    const mat2 m = mat2(qc_localAxes.xy, qc_localAxes.zw);
    const float det = m[0][0] * m[1][1] - m[1][0] * m[0][1];
    const mat2 inv = mat2(m[1][1], -m[0][1], -m[1][0], m[0][0]) / det;
    return inv * (local - qc_origins.xy);
}

// Returns the clip space position of a vertex, applying the painter
// transformations the same way as the built-in vertex shader. pos is in the
// coordinates of the vertices, see qc_fromLocal().
vec4 qc_clipPosition(vec2 pos) {
    const vec2 v = (qc_vertU2.vertMatrix * vec3(pos, 1.0)).xy;
    vec4 position;
    if (qc_vertU.qc_useCustomMatrix != 0)
        position = qc_vertU.customMatrix * vec4(v, 0.0, 1.0);
    else if (qc_vertU.ndcIsYDown != 0)
        position = vec4(2.0 * (v.x + qc_vertU.viewRect.x) / qc_vertU.viewRect.z - 1.0, -1.0 + 2.0 * (v.y + qc_vertU.viewRect.y) / qc_vertU.viewRect.w, 0.0, 1.0);
    else
        position = vec4(2.0 * (v.x + qc_vertU.viewRect.x) / qc_vertU.viewRect.z - 1.0, 1.0 - 2.0 * (v.y + qc_vertU.viewRect.y) / qc_vertU.viewRect.w, 0.0, 1.0);
    return position;
}

// The position of the vertex in the user space, set before main() is
// called. main() can move it.
vec2 qc_position;

// The stroke inputs of the vertex, set before main() is called, like the
// inputs of the fragment shader, see customfrag.glsl
float qc_strokeDistance;
float qc_strokeLength;
vec2 qc_strokeTangent;
vec2 qc_strokeNormal;
float qc_strokeAcross;

// The main() of the brush, renamed by qcshadergen
void qc_main();

void main()
{
    qc_forwardInputs();
    const vec2 local = qc_toLocal(qc_vertexPos);
    qc_position = local;
#ifdef QC_STROKE_DISTANCE
    qc_strokeDistance = qc_strokeDistanceInput.x;
    qc_strokeLength = qc_strokeDistanceInput.y;
#else
    qc_strokeDistance = 0.0;
    qc_strokeLength = 0.0;
#endif
#ifdef QC_STROKE_FRAME
    // The tangent is a unit vector before the transform. After it, its length
    // depends on the scale, so it is scaled to a known magnitude first.
    const vec2 tangent = mat2(qc_localAxes.xy, qc_localAxes.zw) * qc_strokeFrameInput.xy;
    const float magnitude = max(abs(tangent.x), abs(tangent.y));
    qc_strokeTangent = length(qc_strokeFrameInput.xy) > 1.0e-3 && magnitude > 0.0
            ? normalize(tangent / magnitude) : vec2(1.0, 0.0);
    qc_strokeAcross = qc_strokeFrameInput.z;
#else
    qc_strokeTangent = vec2(1.0, 0.0);
    qc_strokeAcross = 0.0;
#endif
    qc_strokeNormal = vec2(-qc_strokeTangent.y, qc_strokeTangent.x);
    qc_main();
    // Unmoved vertices stay exactly where they are
    const vec2 pos = qc_position == local ? qc_vertexPos : qc_fromLocal(qc_position);
    qc_clipCoord = pos;
    gl_Position = qc_clipPosition(pos);
}
