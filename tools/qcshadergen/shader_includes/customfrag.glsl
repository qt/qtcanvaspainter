// Copyright (C) 2025 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only WITH Qt-GPL-exception-1.0

QC_INTERNAL_INCLUDE "canvascommon.glsl"

// Values of qc_drawType
#define QC_DRAW_FILL 0
#define QC_DRAW_STROKE 1
#define QC_DRAW_TEXT 2

layout(binding = 3) uniform sampler2D qc_fontTexture;
layout(location = 0) in vec2 qc_texCoord;
layout(location = 1) in vec2 qc_fragCoord;
// The position that the vertex shader moved qc_fragCoord to, for the clipping
layout(location = 2) in vec2 qc_clipCoord;
layout(location = 0) out vec4 fragColor;

// The position along the stroked subpath, defined by qcshadergen when the
// shaders use qc_strokeDistance or qc_strokeLength, or the stroke frame.
#if defined(QC_STROKE_FRAME) && !defined(QC_STROKE_DISTANCE)
#define QC_STROKE_DISTANCE
#endif
#ifdef QC_STROKE_DISTANCE
// Distance and length
layout(location = 3) in vec2 qc_strokeData;
#endif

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

// The direction of the stroke and the position across it, defined by
// qcshadergen when the shaders use qc_strokeTangent, qc_strokeNormal or
// qc_strokeAcross
#ifdef QC_STROKE_FRAME
// Tangent, and the position across the stroke
layout(location = 4) in vec3 qc_strokeFrameData;
#endif

// The inputs of the brush, set before main() is called. The positions and
// distances are in the user space, unless noted otherwise.
vec2 qc_position;          // of the fragment
vec2 qc_canvasPosition;    // in the logical coordinates of the canvas
vec2 qc_objectPosition;    // inside qc_bounds, (0, 0) top-left, (1, 1) bottom-right
vec2 qc_size;              // of qc_bounds
// Distance from the start of the subpath, negative in the start cap and
// larger than qc_strokeLength in the end cap. Zero for fills and text.
float qc_strokeDistance;
float qc_strokeLength;     // of the stroked subpath, zero for fills and text
// Unit direction of the stroke, (1, 0) for fills and text
vec2 qc_strokeTangent;
// Unit normal pointing to the right-hand side of the direction, (0, 1) for
// fills and text
vec2 qc_strokeNormal;
// Position across the stroke, from -1 on the left edge to 1 on the right
// edge, along qc_strokeNormal. Slightly beyond in the antialiasing fringe.
// Zero for fills and text.
float qc_strokeAcross;
// The coverage of the fragment: the antialiasing of fills and strokes, or
// the glyph alpha of text. main() can change it, the color is multiplied by
// it afterwards.
float qc_coverage;

float qc_clipMask() {
    vec2 sc = abs(qc_scissorMat * vec3(qc_clipCoord, 1.0)).xy - qc_scissorExt;
    sc = vec2(0.5) - sc * qc_scissorScale;
    return clamp(sc.x, 0.0, 1.0) * clamp(sc.y, 0.0, 1.0);
}

float qc_antialiasingAlpha() {
    float a = min(1.0, (1.0 - abs(qc_texCoord.x * 2.0 - 1.0)) * qc_alphaMult) * min(1.0, qc_texCoord.y);
    return smoothstep(0.0, 1.0, a);
}

// Returns text texture alpha as-is in the SDF texture.
// Use smoothstep() to antialiase it as needed.
float qc_sdfFontAlphaRaw() {
    vec2 texSize = vec2(textureSize(qc_fontTexture, 0));
    if (qc_alphaIsRed == 0)
        return texture(qc_fontTexture, qc_texCoord / texSize).a;
    else
        return texture(qc_fontTexture, qc_texCoord / texSize).r;
}

// Returns text texture alpha with default antialiasing.
float qc_sdfFontAlpha() {
    // Smooth interpolation to get anti-aliased edges
    return smoothstep(qc_fontAlphaMin, qc_fontAlphaMax, qc_sdfFontAlphaRaw());
}

void qc_applyColorEffects(inout vec4 color) {
    if (qc_colorEffects[0] > 0.0) {
        // Contrast + Brightness
        color.rgb = (color.rgb - 0.5 * color.a) * qc_colorEffects[2] +
                0.5 * color.a + qc_colorEffects[1] * color.a;
        // Saturation
        const float gray = dot(color.rgb, vec3(0.299, 0.587, 0.114));
        color.rgb = mix(vec3(gray), color.rgb, qc_colorEffects[3]);
    }
}

// The main() of the brush, renamed by qcshadergen
void qc_main();

void main()
{
    qc_position = qc_localAxes.xy * qc_fragCoord.x + qc_localAxes.zw * qc_fragCoord.y + qc_origins.xy;
    qc_canvasPosition = qc_canvasAxes.xy * qc_fragCoord.x + qc_canvasAxes.zw * qc_fragCoord.y
            + qc_origins.zw;
    qc_size = qc_bounds.zw;
    qc_objectPosition = (qc_position - qc_bounds.xy) / max(qc_bounds.zw, vec2(1.0e-5));
#ifdef QC_STROKE_DISTANCE
    qc_strokeDistance = qc_strokeData.x;
    qc_strokeLength = qc_strokeData.y;
#else
    qc_strokeDistance = 0.0;
    qc_strokeLength = 0.0;
#endif
#ifdef QC_STROKE_FRAME
    // The tangent is a unit vector before the transform. After it, its length
    // depends on the scale, so it is scaled to a known magnitude first.
    const vec2 tangent = mat2(qc_localAxes.xy, qc_localAxes.zw) * qc_strokeFrameData.xy;
    const float magnitude = max(abs(tangent.x), abs(tangent.y));
    qc_strokeTangent = length(qc_strokeFrameData.xy) > 1.0e-3 && magnitude > 0.0
            ? normalize(tangent / magnitude) : vec2(1.0, 0.0);
    qc_strokeAcross = qc_strokeFrameData.z;
#else
    qc_strokeTangent = vec2(1.0, 0.0);
    qc_strokeAcross = 0.0;
#endif
    qc_strokeNormal = vec2(-qc_strokeTangent.y, qc_strokeTangent.x);
    qc_coverage = qc_drawType == QC_DRAW_TEXT ? qc_sdfFontAlpha() : qc_antialiasingAlpha();
    fragColor = vec4(0.0);

    qc_main();

    // High quality stroking draws the stroke in two passes, see qc_strokeThr.
    if (qc_drawType == QC_DRAW_STROKE && qc_coverage < qc_strokeThr)
        discard;
    fragColor *= qc_coverage * qc_clipMask() * qc_globalAlpha;
    qc_applyColorEffects(fragColor);
}
