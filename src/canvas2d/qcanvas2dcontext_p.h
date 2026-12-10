// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only
// Qt-Security score:significant reason:default

#ifndef QCANVAS2DCONTEXT_P_H
#define QCANVAS2DCONTEXT_P_H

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

#include "qtcanvas2dglobal_p.h"

#include <QtCanvasPainter/qcanvaspainter.h>
#include <QtCanvasPainter/qcanvasbrush.h>
#include <QtCanvasPainter/qcanvaspath.h>
#include <QtCanvasPainter/qcanvaslineargradient.h>
#include <QtCanvasPainter/qcanvasradialgradient.h>
#include <QtCanvasPainter/qcanvasconicalgradient.h>
#include <QtCanvasPainter/qcanvasboxgradient.h>
#include <QtCanvasPainter/qcanvasboxshadow.h>
#include <QtCanvasPainter/qcanvasgridpattern.h>
#include <QtCanvasPainter/qcanvasimagepattern.h>
#include <QtCanvasPainter/qcanvascustombrush.h>

#include <QtQml/qqml.h>
#include <QtQml/qjsvalue.h>
#include <QtQml/private/qqmlrefcount_p.h>

#include <QtGui/qtransform.h>

#include <QtCore/qstring.h>
#include <QtCore/qstack.h>
#include <QtCore/qcache.h>
#include <QtCore/qhash.h>
#include <QtCore/qmap.h>
#include <QtCore/qvariant.h>

#include <array>

QT_BEGIN_NAMESPACE

class QCanvas2DItem;
class QCanvas2DPixmap;
class QCanvas2DCommandBuffer;

class Q_CANVAS2D_EXPORT QCanvas2DContext : public QObject
{
    Q_OBJECT
    Q_MOC_INCLUDE("qcanvas2ditem_p.h")
    // Like in the HTML canvas, the state properties have no change signals
    Q_PROPERTY(QCanvas2DItem *canvas READ canvas CONSTANT FINAL)
    Q_PROPERTY(qreal globalAlpha READ globalAlpha WRITE setGlobalAlpha FINAL)
    Q_PROPERTY(qreal globalBrightness READ globalBrightness WRITE setGlobalBrightness FINAL)
    Q_PROPERTY(qreal globalContrast READ globalContrast WRITE setGlobalContrast FINAL)
    Q_PROPERTY(qreal globalSaturation READ globalSaturation WRITE setGlobalSaturation FINAL)
    Q_PROPERTY(QString globalCompositeOperation READ globalCompositeOperation
               WRITE setGlobalCompositeOperation FINAL)
    Q_PROPERTY(QVariant fillStyle READ fillStyle WRITE setFillStyle FINAL)
    Q_PROPERTY(QVariant strokeStyle READ strokeStyle WRITE setStrokeStyle FINAL)
    Q_PROPERTY(QString fillRule READ fillRule WRITE setFillRule FINAL)
    Q_PROPERTY(QString lineCap READ lineCap WRITE setLineCap FINAL)
    Q_PROPERTY(QString lineJoin READ lineJoin WRITE setLineJoin FINAL)
    Q_PROPERTY(qreal lineWidth READ lineWidth WRITE setLineWidth FINAL)
    Q_PROPERTY(qreal miterLimit READ miterLimit WRITE setMiterLimit FINAL)
    Q_PROPERTY(qreal lineDashOffset READ lineDashOffset WRITE setLineDashOffset FINAL)
    Q_PROPERTY(qreal antialias READ antialias WRITE setAntialias FINAL)
    Q_PROPERTY(qreal textAntialias READ textAntialias WRITE setTextAntialias FINAL)
    Q_PROPERTY(qreal textLineHeight READ textLineHeight WRITE setTextLineHeight FINAL)
    Q_PROPERTY(QString font READ font WRITE setFont FINAL)
    Q_PROPERTY(QString textAlign READ textAlign WRITE setTextAlign FINAL)
    Q_PROPERTY(QString textBaseline READ textBaseline WRITE setTextBaseline FINAL)
    Q_PROPERTY(QString textWrapMode READ textWrapMode WRITE setTextWrapMode FINAL)
    Q_PROPERTY(QString direction READ direction WRITE setDirection FINAL)
    Q_PROPERTY(bool highQualityStroking READ highQualityStroking WRITE setHighQualityStroking FINAL)
    Q_PROPERTY(bool windingEnforce READ windingEnforce WRITE setWindingEnforce FINAL)
    QML_NAMED_ELEMENT(Canvas2DContext)
    QML_UNCREATABLE("Canvas2DContext is created with Canvas2D.getContext().")
    // Mark the methods final, so QML engine can optimize them.
    // This requires support in qtdeclarative side.
    Q_CLASSINFO("QML.FinalMethods", "true")

public:
    Q_DISABLE_COPY_MOVE(QCanvas2DContext)

    enum PaintCommand : quint8 {
        BeginPath,
        BeginSolidSubPath,
        BeginHoleSubPath,
        ClosePath,
        MoveTo,
        LineTo,
        QuadraticCurveTo,
        BezierCurveTo,
        ArcTo,
        Rect,
        RoundRect,
        EllipseRect,
        Ellipse,
        Circle,
        Arc,
        FillRect,
        StrokeRect,
        ClearRect,
        StrokeColor,
        FillColor,
        StrokeStyle,
        FillStyle,
        FillRule,
        Fill,
        FillWithRule,
        FillCanvasPath,
        FillCanvasPathWithRule,
        Stroke,
        StrokeCanvasPath,
        AddCanvasPath,
        AddCanvasPathRange,
        SetPathWinding,
        SetHighQualityStroking,
        SetWindingEnforce,
        ClipRect,
        ResetClipping,
        GlobalAlpha,
        GlobalBrightness,
        GlobalContrast,
        GlobalSaturation,
        GlobalCompositeOperation,
        LineWidth,
        LineCap,
        LineJoin,
        MiterLimit,
        LineDash,
        LineDashOffset,
        TextAlign,
        TextBaseline,
        TextWrapMode,
        TextDirection,
        Font,
        FillText,
        FillTextRect,
        DrawPixmap,
        Scale,
        Rotate,
        Shear,
        Translate,
        Transform,
        SetTransform,
        Save,
        Restore,
        Reset,
        DrawBoxShadow,
        Antialias,
        TextAntialias,
        TextLineHeight,
        CleanupResources,
        RemovePathGroup,
    };

    struct State {
        State() { font.setPixelSize(10); }

        // Either the color or the brush is in use, the other one is invalid
        QCanvasBrush strokeStyle;
        QCanvasBrush fillStyle;
        QTransform transform;
        QColor strokeColor = QColorConstants::Black;
        QColor fillColor = QColorConstants::Black;
        // The brushes as assigned, for the getters
        QVariant strokeStyleValue;
        QVariant fillStyleValue;
        bool highQualityStroking = false;
        bool windingEnforce = true;
        QCanvasPainter::FillRule fillRule = QCanvasPainter::FillRule::NonZero;
        qreal globalAlpha = 1.0;
        qreal globalBrightness = 1.0;
        qreal globalContrast = 1.0;
        qreal globalSaturation = 1.0;
        qreal lineWidth = 1.0;
        qreal antialias = 1.0;
        qreal textAntialias = 1.0;
        qreal textLineHeight = 0.0;
        QCanvasPainter::LineCap lineCap = QCanvasPainter::LineCap::Butt;
        QCanvasPainter::LineJoin lineJoin = QCanvasPainter::LineJoin::Miter;
        qreal miterLimit = 10.0;
        QList<qreal> lineDash;
        qreal lineDashOffset = 0.0;
        QCanvasPainter::CompositeOperation globalCompositeOperation =
                QCanvasPainter::CompositeOperation::SourceOver;
        QFont font = QFont(QStringLiteral("sans-serif"));
        QCanvasPainter::TextAlign textAlign = QCanvasPainter::TextAlign::Start;
        QCanvasPainter::TextBaseline textBaseline = QCanvasPainter::TextBaseline::Alphabetic;
        QCanvasPainter::WrapMode textWrapMode = QCanvasPainter::WrapMode::NoWrap;
        QCanvasPainter::TextDirection textDirection = QCanvasPainter::TextDirection::Inherit;
    };

    explicit QCanvas2DContext(QCanvas2DItem *canvas);
    ~QCanvas2DContext() override;

    static bool isContextName(QStringView name);
    void flush();

    QCanvas2DItem *canvas() const { return m_canvas; }

    // ***** state properties *****
    qreal globalAlpha() const { return m_state.globalAlpha; }
    void setGlobalAlpha(qreal alpha);
    qreal globalBrightness() const { return m_state.globalBrightness; }
    void setGlobalBrightness(qreal brightness);
    qreal globalContrast() const { return m_state.globalContrast; }
    void setGlobalContrast(qreal contrast);
    qreal globalSaturation() const { return m_state.globalSaturation; }
    void setGlobalSaturation(qreal saturation);
    QString globalCompositeOperation() const;
    void setGlobalCompositeOperation(const QString &operation);
    QVariant fillStyle() const;
    void setFillStyle(const QVariant &style);
    QVariant strokeStyle() const;
    void setStrokeStyle(const QVariant &style);
    QString fillRule() const;
    void setFillRule(const QString &rule);
    QString lineCap() const;
    void setLineCap(const QString &cap);
    QString lineJoin() const;
    void setLineJoin(const QString &join);
    qreal lineWidth() const { return m_state.lineWidth; }
    void setLineWidth(qreal width);
    qreal miterLimit() const { return m_state.miterLimit; }
    void setMiterLimit(qreal limit);
    qreal lineDashOffset() const { return m_state.lineDashOffset; }
    void setLineDashOffset(qreal offset);
    qreal antialias() const { return m_state.antialias; }
    void setAntialias(qreal antialias);
    qreal textAntialias() const { return m_state.textAntialias; }
    void setTextAntialias(qreal antialias);
    qreal textLineHeight() const { return m_state.textLineHeight; }
    void setTextLineHeight(qreal height);
    QString font() const { return m_state.font.toString(); }
    void setFont(const QString &font);
    QString textAlign() const;
    void setTextAlign(const QString &align);
    QString textBaseline() const;
    void setTextBaseline(const QString &baseline);
    QString textWrapMode() const;
    void setTextWrapMode(const QString &mode);
    QString direction() const;
    void setDirection(const QString &direction);
    bool highQualityStroking() const { return m_state.highQualityStroking; }
    void setHighQualityStroking(bool enabled);
    bool windingEnforce() const { return m_state.windingEnforce; }
    void setWindingEnforce(bool enabled);

    // ***** path methods, matching to path2d *****
    Q_INVOKABLE void closePath();
    Q_INVOKABLE void moveTo(qreal x, qreal y);
    Q_INVOKABLE void lineTo(qreal x, qreal y);
    Q_INVOKABLE void bezierCurveTo(qreal cp1x, qreal cp1y, qreal cp2x, qreal cp2y,
                                   qreal x, qreal y);
    Q_INVOKABLE void quadraticCurveTo(qreal cpx, qreal cpy, qreal x, qreal y);
    Q_INVOKABLE void arcTo(qreal x1, qreal y1, qreal x2, qreal y2, qreal radius);
    Q_INVOKABLE void arc(qreal x, qreal y, qreal radius, qreal startAngle, qreal endAngle,
                         bool anticlockwise = false);
    Q_INVOKABLE void rect(qreal x, qreal y, qreal width, qreal height);
    Q_INVOKABLE void roundRect(qreal x, qreal y, qreal width, qreal height, qreal radius);
    Q_INVOKABLE void roundRect(qreal x, qreal y, qreal width, qreal height,
                               qreal radiusTopLeft, qreal radiusTopRight,
                               qreal radiusBottomRight, qreal radiusBottomLeft);
    Q_INVOKABLE void ellipse(qreal centerX, qreal centerY, qreal radiusX, qreal radiusY);
    Q_INVOKABLE void ellipseRect(qreal x, qreal y, qreal width, qreal height);
    Q_INVOKABLE void circle(qreal centerX, qreal centerY, qreal radius);
    Q_INVOKABLE void beginSolidSubPath();
    Q_INVOKABLE void beginHoleSubPath();
    Q_INVOKABLE void addPath(const QCanvasPath &path, const QTransform &transform = {});
    Q_INVOKABLE void addPath(const QCanvasPath &path, int start, int count,
                             const QTransform &transform = {});
    Q_INVOKABLE void setPathWinding(const QString &winding);

    // ***** state handling *****
    Q_INVOKABLE void save();
    Q_INVOKABLE void restore();
    Q_INVOKABLE void reset();

    // ***** transformations *****
    Q_INVOKABLE void rotate(qreal angle);
    Q_INVOKABLE void scale(qreal factor) { scale(factor, factor); }
    Q_INVOKABLE void scale(qreal sx, qreal sy);
    Q_INVOKABLE void skew(qreal angleX, qreal angleY = 0);
    // Qt Quick Canvas uses "shear"
    Q_INVOKABLE void shear(qreal angleX, qreal angleY = 0) { skew(angleX, angleY); }
    Q_INVOKABLE void translate(qreal x, qreal y);
    Q_INVOKABLE void transform(qreal a, qreal b, qreal c, qreal d, qreal e, qreal f);
    Q_INVOKABLE void transform(const QTransform &transform);
    Q_INVOKABLE void setTransform(qreal a, qreal b, qreal c, qreal d, qreal e, qreal f);
    Q_INVOKABLE void setTransform(const QTransform &transform);
    Q_INVOKABLE QTransform getTransform() const { return m_state.transform; }
    Q_INVOKABLE void resetTransform() { setTransform(QTransform()); }

    // ***** brushes, paths and transforms *****
    Q_INVOKABLE QCanvasLinearGradient createLinearGradient(qreal x0, qreal y0,
                                                           qreal x1, qreal y1) const;
    Q_INVOKABLE QCanvasRadialGradient createRadialGradient(qreal x, qreal y,
                                                           qreal r0, qreal r1) const;
    Q_INVOKABLE QCanvasRadialGradient createRadialGradient(qreal x0, qreal y0, qreal r0,
                                                           qreal x1, qreal y1, qreal r1) const;
    Q_INVOKABLE QCanvasConicalGradient createConicalGradient(qreal x, qreal y,
                                                             qreal angle) const;
    Q_INVOKABLE QCanvasBoxGradient createBoxGradient(qreal x, qreal y, qreal width, qreal height,
                                                     qreal feather, qreal radius = 0) const;
    Q_INVOKABLE QCanvasBoxShadow createBoxShadow(qreal x, qreal y, qreal width, qreal height,
                                                 qreal blur = 0,
                                                 QColor color = QColorConstants::Black,
                                                 qreal radius = 0) const;
    Q_INVOKABLE QCanvasBoxShadow createBoxShadow(qreal x, qreal y, qreal width, qreal height,
                                                 qreal blur, QColor color,
                                                 qreal radiusTopLeft, qreal radiusTopRight,
                                                 qreal radiusBottomRight,
                                                 qreal radiusBottomLeft) const;
    Q_INVOKABLE QCanvasGridPattern createGridPattern(qreal x, qreal y, qreal width, qreal height,
                                                     QColor lineColor = QColorConstants::White,
                                                     QColor backgroundColor = QColorConstants::Black,
                                                     qreal lineWidth = 1, qreal feather = 1,
                                                     qreal angle = 0) const;
    Q_INVOKABLE QCanvasImagePattern createPattern(const QVariant &image, const QString &repetition,
                                                  const QVariantMap &options = {});
    Q_INVOKABLE QCanvasCustomBrush createCustomBrush(const QString &brushFile);
    Q_INVOKABLE QCanvasPath createPath2D() const { return {}; }
    Q_INVOKABLE QCanvasPath createPath2D(const QCanvasPath &path) const { return path; }
    Q_INVOKABLE QCanvasPath createPath2D(const QString &svgPath,
                                         const QTransform &transform = {}) const;
    Q_INVOKABLE QTransform createTransform2D() const { return {}; }

    // ***** drawing *****
    Q_INVOKABLE void clearRect(qreal x, qreal y, qreal width, qreal height);
    Q_INVOKABLE void fillRect(qreal x, qreal y, qreal width, qreal height);
    Q_INVOKABLE void strokeRect(qreal x, qreal y, qreal width, qreal height);
    Q_INVOKABLE void beginPath();
    Q_INVOKABLE void setClipRect(qreal x, qreal y, qreal width, qreal height);
    Q_INVOKABLE void resetClipping();
    Q_INVOKABLE void fill();
    Q_INVOKABLE void fill(const QString &fillRule);
    Q_INVOKABLE void fill(const QCanvasPath &path, int pathGroup = -1);
    Q_INVOKABLE void fill(const QCanvasPath &path, const QString &fillRule, int pathGroup = -1);
    Q_INVOKABLE void stroke();
    Q_INVOKABLE void stroke(const QCanvasPath &path, int pathGroup = -1);
    Q_INVOKABLE void drawBoxShadow(const QCanvasBoxShadow &shadow);
    Q_INVOKABLE void fillText(const QString &text, qreal x, qreal y, qreal maxWidth = 0);
    Q_INVOKABLE void fillText(const QString &text, qreal x, qreal y, qreal width, qreal height);
    Q_INVOKABLE QVariantMap measureText(const QString &text) const;
    Q_INVOKABLE void drawImage(const QVariant &image, qreal dx, qreal dy);
    Q_INVOKABLE void drawImage(const QVariant &image, qreal dx, qreal dy, qreal dw, qreal dh);
    Q_INVOKABLE void drawImage(const QVariant &image, qreal sx, qreal sy, qreal sw, qreal sh,
                               qreal dx, qreal dy, qreal dw, qreal dh);

    // ***** line dashes *****
    Q_INVOKABLE void setLineDash(const QList<qreal> &segments);
    Q_INVOKABLE QList<qreal> getLineDash() const { return m_state.lineDash; }

    // ***** resources *****
    Q_INVOKABLE void cleanupResources();
    Q_INVOKABLE void removePathGroup(int pathGroup);

private:
    void popState();
    void throwError(QJSValue::ErrorType type, const QString &message) const;
    QQmlRefPointer<QCanvas2DPixmap> pixmap(const QVariant &image, QString *url);
    void drawPixmap(const QQmlRefPointer<QCanvas2DPixmap> &pixmap, const QString &url,
                    const QRectF &sourceRect, const QRectF &targetRect);

    State m_state;
    QStack<State> m_stateStack;
    QCanvas2DItem *m_canvas;
    QCanvas2DCommandBuffer *m_buffer;
    // Brushes by their files, so that each paint shares the loaded shaders
    QCache<QString, QCanvasCustomBrush> m_customBrushes;
    // The files of the brushes that failed to load, see fileStamp()
    QHash<QString, std::array<qint64, 3>> m_failedBrushStamps;
};

QT_END_NAMESPACE

#endif // QCANVAS2DCONTEXT_P_H
