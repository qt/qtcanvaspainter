// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only WITH Qt-GPL-exception-1.0

// The interface shared by the custom shaders of Qt Canvas Painter, included
// by customfrag.glsl and customvert.glsl.

// User uniforms, identical in both stages: QC_UNIFORMS { vec4 color; };
// qt_add_canvas_brush() also accepts "uniform float radius = 2.0;".
#define QC_UNIFORMS layout(std140, binding = 5) uniform qcUserUniforms
// User texture, index 0-3: QC_TEXTURE(0, grain);
#define QC_TEXTURE(index, name) layout(binding = 6 + (index)) uniform sampler2D name
