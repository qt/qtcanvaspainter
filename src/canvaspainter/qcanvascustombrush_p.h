// Copyright (C) 2025 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only
// Qt-Security score:significant reason:default


#ifndef QCANVASCUSTOMBRUSH_P_H
#define QCANVASCUSTOMBRUSH_P_H

//
//  W A R N I N G
//  -------------
//
// This file is not part of the Qt API.  It exists purely as an
// implementation detail.  This header file may change from version to
// version without notice, or even be removed.
//
// We mean it.
//

#include "qcanvasbrush_p.h"
#include "qcanvascustombrush.h"
#include "qcanvasshaderprogram_p.h"
#include <QtCore/qshareddata.h>

QT_BEGIN_NAMESPACE

class QCanvasCustomBrushPrivate : public QCanvasBrushPrivate, public QCanvasShaderParameters
{
public:
    QCanvasCustomBrushPrivate() : QCanvasBrushPrivate(QCanvasBrush::BrushType::Custom) {}
    QCanvasCustomBrushPrivate(const QCanvasCustomBrushPrivate&) = default;
    QCanvasBrushPrivate *clone() override;
    bool equals(const QCanvasBrushPrivate &other) const noexcept override;
    QCPaint createPaint(QCanvasPainter *painter) const override;

    static QCanvasCustomBrushPrivate *get(QCanvasCustomBrush *brush)
    { return brush->d.data(); }
    static const QCanvasCustomBrushPrivate *get(const QCanvasCustomBrush *brush)
    { return brush->d.data(); }
    static QCanvasCustomBrushPrivate *get(QCanvasCustomBrush &brush)
    { return brush.d.data(); }
    static const QCanvasCustomBrushPrivate *get(const QCanvasCustomBrush &brush)
    { return brush.d.data(); }
    static QCanvasCustomBrush create(QCanvasCustomBrushPrivate *p) { return QCanvasCustomBrush(p); }
    static QCanvasCustomBrush getFromCanvasBrush(const QCanvasBrush &brush)
    {
        Q_ASSERT(brush.type() == QCanvasBrush::BrushType::Custom);
        return create(static_cast<QCanvasCustomBrushPrivate *>(QCanvasBrushPrivate::get(brush)));
    }

    // Matches qcCustomBrushCommonV1 in customfrag.glsl and customvert.glsl.
    // 256 bytes, the first 112 the same as in QCRHICommonUniforms. Shaders
    // baked against it must keep working, so additions only replace reserved
    // fields, also in the first 112 bytes.
    struct CommonUniforms {
        float scissorMat[12]; // matrices are actually 3 vec4s
        float scissorExt[2];
        float scissorScale[2];
        float alphaMult;
        float strokeThr;
        float fontAlphaMin;
        float fontAlphaMax;
        float colorEffects[4];
        int texType;
        int type;
        float globalAlpha;
        int unusedInt;
        // Custom brush input size is 144 bytes.
        float time;
        int alphaIsRed;
        int drawType;
        float strokeWidth; // in the user space
        float bounds[4]; // in the user space
        float dpr;
        float reserved1;
        float canvasSize[2]; // logical
        // The affine transforms of the vertex positions to the user space and
        // to the canvas space: the x and y axes, and the origins
        float localAxes[4];
        float canvasAxes[4];
        float origins[4]; // local in 0-1, canvas in 2-3
        float reserved2[12];
    };
    static_assert(sizeof(CommonUniforms) == 256);

    // Values of qc_drawType
    enum DrawType {
        DrawFill = 0,
        DrawStroke = 1,
        DrawText = 2
    };

    using QCanvasShaderParameters::isValid;
    void setShaders(const QShader &fragmentShader, const QShader &vertexShader)
    {
        QCanvasShaderParameters::setShaders(QCanvasShaderProgram::Kind::Brush, fragmentShader,
                                            vertexShader);
    }
    // Uses the shaders and default values of a .qcb file
    void loadBrushFile(const QString &fileName)
    {
        loadShaderFile(QCanvasShaderProgram::Kind::Brush, fileName);
    }
};

QT_END_NAMESPACE

#endif // QCANVASCUSTOMBRUSH_P_H
