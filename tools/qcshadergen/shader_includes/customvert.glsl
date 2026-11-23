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

// Forwards the texture coordinate and the fragment position to the fragment
// shader
void qc_forwardInputs() {
    qc_texCoord = qc_vertexTexCoord;
    qc_fragCoord = qc_vertexPos;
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

// The main() of the brush, renamed by qcshadergen
void qc_main();

void main()
{
    qc_forwardInputs();
    const vec2 local = qc_toLocal(qc_vertexPos);
    qc_position = local;
    qc_main();
    // Unmoved vertices stay exactly where they are
    const vec2 pos = qc_position == local ? qc_vertexPos : qc_fromLocal(qc_position);
    qc_clipCoord = pos;
    gl_Position = qc_clipPosition(pos);
}
