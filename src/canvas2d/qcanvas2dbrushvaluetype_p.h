// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only
// Qt-Security score:significant reason:default

#ifndef QCANVAS2DBRUSHVALUETYPE_P_H
#define QCANVAS2DBRUSHVALUETYPE_P_H

#include "qtcanvas2dglobal_p.h"
#include <QtCanvasPainter/qcanvaslineargradient.h>
#include <QtCanvasPainter/qcanvasradialgradient.h>
#include <QtCanvasPainter/qcanvasconicalgradient.h>
#include <QtCanvasPainter/qcanvasboxgradient.h>
#include <QtCanvasPainter/qcanvasgridpattern.h>
#include <QtCanvasPainter/qcanvasboxshadow.h>
#include <QtCanvasPainter/qcanvasimagepattern.h>
#include <QtCanvasPainter/qcanvascustombrush.h>
#include <QtGui/qcolor.h>
#include <QtQml/private/qqmlvaluetype_p.h>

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

QT_BEGIN_NAMESPACE

// ***** Linear Gradient *****

class Q_CANVAS2D_EXPORT QCanvas2DLinearGradientValueType : private QCanvasLinearGradient
{
    Q_GADGET
    QML_ADDED_IN_VERSION(6, 12)
    QML_FOREIGN(QCanvasLinearGradient)
    QML_VALUE_TYPE(lineargradient2d)
    QML_EXTENDED(QCanvas2DLinearGradientValueType)
    QML_STRUCTURED_VALUE
    Q_PROPERTY(QPointF startPosition READ startPosition WRITE setStartPosition FINAL)
    Q_PROPERTY(QPointF endPosition READ endPosition WRITE setEndPosition FINAL)

public:
    Q_INVOKABLE QCanvas2DLinearGradientValueType() = default;
    Q_INVOKABLE void addColorStop(float offset, QColor color);
    QPointF startPosition() const;
    Q_INVOKABLE void setStartPosition(float x, float y);
    Q_INVOKABLE inline void setStartPosition(QPointF start);
    QPointF endPosition() const;
    Q_INVOKABLE void setEndPosition(float x, float y);
    Q_INVOKABLE inline void setEndPosition(QPointF end);
};

inline void QCanvas2DLinearGradientValueType::setStartPosition(QPointF start)
{
    setStartPosition(float(start.x()), float(start.y()));
}

inline void QCanvas2DLinearGradientValueType::setEndPosition(QPointF end)
{
    setEndPosition(float(end.x()), float(end.y()));
}

// ***** Radial Gradient *****

class Q_CANVAS2D_EXPORT QCanvas2DRadialGradientValueType : private QCanvasRadialGradient
{
    Q_GADGET
    QML_ADDED_IN_VERSION(6, 12)
    QML_FOREIGN(QCanvasRadialGradient)
    QML_VALUE_TYPE(radialgradient2d)
    QML_EXTENDED(QCanvas2DRadialGradientValueType)
    QML_STRUCTURED_VALUE
    Q_PROPERTY(QPointF centerPosition READ centerPosition WRITE setCenterPosition FINAL)
    Q_PROPERTY(QPointF innerCenterPosition READ innerCenterPosition WRITE setInnerCenterPosition FINAL)
    Q_PROPERTY(QPointF outerCenterPosition READ outerCenterPosition WRITE setOuterCenterPosition FINAL)
    Q_PROPERTY(float outerRadius READ outerRadius WRITE setOuterRadius FINAL)
    Q_PROPERTY(float innerRadius READ innerRadius WRITE setInnerRadius FINAL)

public:
    Q_INVOKABLE QCanvas2DRadialGradientValueType() = default;
    Q_INVOKABLE void addColorStop(float offset, QColor color);
    QPointF centerPosition() const;
    Q_INVOKABLE void setCenterPosition(float x, float y);
    Q_INVOKABLE inline void setCenterPosition(QPointF center);
    QPointF innerCenterPosition() const;
    Q_INVOKABLE void setInnerCenterPosition(float x, float y);
    Q_INVOKABLE inline void setInnerCenterPosition(QPointF center);
    QPointF outerCenterPosition() const;
    Q_INVOKABLE void setOuterCenterPosition(float x, float y);
    Q_INVOKABLE inline void setOuterCenterPosition(QPointF center);
    float outerRadius() const;
    Q_INVOKABLE void setOuterRadius(float radius);
    float innerRadius() const;
    Q_INVOKABLE void setInnerRadius(float radius);
};

inline void QCanvas2DRadialGradientValueType::setCenterPosition(QPointF center)
{
    setCenterPosition(float(center.x()), float(center.y()));
}

inline void QCanvas2DRadialGradientValueType::setInnerCenterPosition(QPointF center)
{
    setInnerCenterPosition(float(center.x()), float(center.y()));
}

inline void QCanvas2DRadialGradientValueType::setOuterCenterPosition(QPointF center)
{
    setOuterCenterPosition(float(center.x()), float(center.y()));
}

// ***** Conical Gradient *****

class Q_CANVAS2D_EXPORT QCanvas2DConicalGradientValueType : private QCanvasConicalGradient
{
    Q_GADGET
    QML_ADDED_IN_VERSION(6, 12)
    QML_FOREIGN(QCanvasConicalGradient)
    QML_VALUE_TYPE(conicalgradient2d)
    QML_EXTENDED(QCanvas2DConicalGradientValueType)
    QML_STRUCTURED_VALUE
    Q_PROPERTY(QPointF centerPosition READ centerPosition WRITE setCenterPosition FINAL)
    Q_PROPERTY(float startAngle READ startAngle WRITE setStartAngle FINAL)

public:
    Q_INVOKABLE QCanvas2DConicalGradientValueType() = default;
    Q_INVOKABLE void addColorStop(float offset, QColor color);
    QPointF centerPosition() const;
    Q_INVOKABLE void setCenterPosition(float x, float y);
    Q_INVOKABLE inline void setCenterPosition(QPointF center);
    float startAngle() const;
    Q_INVOKABLE void setStartAngle(float angle);
};

inline void QCanvas2DConicalGradientValueType::setCenterPosition(QPointF center)
{
    setCenterPosition(float(center.x()), float(center.y()));
}

// ***** Box Gradient *****

class Q_CANVAS2D_EXPORT QCanvas2DBoxGradientValueType : private QCanvasBoxGradient
{
    Q_GADGET
    QML_ADDED_IN_VERSION(6, 12)
    QML_FOREIGN(QCanvasBoxGradient)
    QML_VALUE_TYPE(boxgradient2d)
    QML_EXTENDED(QCanvas2DBoxGradientValueType)
    QML_STRUCTURED_VALUE
    Q_PROPERTY(QRectF rect READ rect WRITE setRect FINAL)
    Q_PROPERTY(float feather READ feather WRITE setFeather FINAL)
    Q_PROPERTY(float radius READ radius WRITE setRadius FINAL)

public:
    Q_INVOKABLE QCanvas2DBoxGradientValueType() = default;
    Q_INVOKABLE void addColorStop(float offset, QColor color);
    QRectF rect() const;
    Q_INVOKABLE void setRect(float x, float y, float width, float height);
    Q_INVOKABLE inline void setRect(const QRectF &rect);
    float feather() const;
    Q_INVOKABLE void setFeather(float feather);
    float radius() const;
    Q_INVOKABLE void setRadius(float radius);
};

inline void QCanvas2DBoxGradientValueType::setRect(const QRectF &rect)
{
    setRect(float(rect.x()), float(rect.y()), float(rect.width()), float(rect.height()));
}

// ***** Grid Pattern *****

class Q_CANVAS2D_EXPORT QCanvas2DGridPatternValueType : private QCanvasGridPattern
{
    Q_GADGET
    QML_ADDED_IN_VERSION(6, 12)
    QML_FOREIGN(QCanvasGridPattern)
    QML_VALUE_TYPE(gridpattern2d)
    QML_EXTENDED(QCanvas2DGridPatternValueType)
    QML_STRUCTURED_VALUE
    Q_PROPERTY(QPointF startPosition READ startPosition WRITE setStartPosition FINAL)
    Q_PROPERTY(QSizeF cellSize READ cellSize WRITE setCellSize FINAL)
    Q_PROPERTY(float lineWidth READ lineWidth WRITE setLineWidth FINAL)
    Q_PROPERTY(float feather READ feather WRITE setFeather FINAL)
    Q_PROPERTY(float rotation READ rotation WRITE setRotation FINAL)
    Q_PROPERTY(QColor lineColor READ lineColor WRITE setLineColor FINAL)
    Q_PROPERTY(QColor backgroundColor READ backgroundColor WRITE setBackgroundColor FINAL)

public:
    Q_INVOKABLE QCanvas2DGridPatternValueType() = default;
    QPointF startPosition() const;
    Q_INVOKABLE void setStartPosition(float x, float y);
    Q_INVOKABLE inline void setStartPosition(QPointF point);
    QSizeF cellSize() const;
    Q_INVOKABLE void setCellSize(float width, float height);
    Q_INVOKABLE inline void setCellSize(QSizeF size);
    float lineWidth() const;
    Q_INVOKABLE void setLineWidth(float width);
    float feather() const;
    Q_INVOKABLE void setFeather(float feather);
    float rotation() const;
    Q_INVOKABLE void setRotation(float rotation);
    QColor lineColor() const;
    Q_INVOKABLE void setLineColor(QColor color);
    QColor backgroundColor() const;
    Q_INVOKABLE void setBackgroundColor(QColor color);
};

inline void QCanvas2DGridPatternValueType::setStartPosition(QPointF point)
{
    setStartPosition(float(point.x()), float(point.y()));
}

inline void QCanvas2DGridPatternValueType::setCellSize(QSizeF size)
{
    setCellSize(float(size.width()), float(size.height()));
}

// ***** Box Shadow *****

class Q_CANVAS2D_EXPORT QCanvas2DBoxShadowValueType : private QCanvasBoxShadow
{
    Q_GADGET
    QML_ADDED_IN_VERSION(6, 12)
    QML_FOREIGN(QCanvasBoxShadow)
    QML_VALUE_TYPE(boxshadow2d)
    QML_EXTENDED(QCanvas2DBoxShadowValueType)
    QML_STRUCTURED_VALUE
    Q_PROPERTY(QRectF rect READ rect WRITE setRect FINAL)
    Q_PROPERTY(float radius READ radius WRITE setRadius FINAL)
    Q_PROPERTY(float blur READ blur WRITE setBlur FINAL)
    Q_PROPERTY(float spread READ spread WRITE setSpread FINAL)
    Q_PROPERTY(QColor color READ color WRITE setColor FINAL)
    Q_PROPERTY(float topLeftRadius READ topLeftRadius WRITE setTopLeftRadius FINAL)
    Q_PROPERTY(float topRightRadius READ topRightRadius WRITE setTopRightRadius FINAL)
    Q_PROPERTY(float bottomLeftRadius READ bottomLeftRadius WRITE setBottomLeftRadius FINAL)
    Q_PROPERTY(float bottomRightRadius READ bottomRightRadius WRITE setBottomRightRadius FINAL)

public:
    Q_INVOKABLE QCanvas2DBoxShadowValueType() = default;
    QRectF rect() const;
    Q_INVOKABLE inline void setRect(const QRectF &rect);
    Q_INVOKABLE void setRect(float x, float y, float width, float height);
    Q_INVOKABLE QRectF boundingRect() const;
    float radius() const;
    Q_INVOKABLE void setRadius(float radius);
    float blur() const;
    Q_INVOKABLE void setBlur(float blur);
    float spread() const;
    Q_INVOKABLE void setSpread(float spread);
    QColor color() const;
    Q_INVOKABLE void setColor(QColor color);
    float topLeftRadius() const;
    Q_INVOKABLE void setTopLeftRadius(float radius);
    float topRightRadius() const;
    Q_INVOKABLE void setTopRightRadius(float radius);
    float bottomLeftRadius() const;
    Q_INVOKABLE void setBottomLeftRadius(float radius);
    float bottomRightRadius() const;
    Q_INVOKABLE void setBottomRightRadius(float radius);
};

inline void QCanvas2DBoxShadowValueType::setRect(const QRectF &rect)
{
    setRect(float(rect.x()), float(rect.y()), float(rect.width()), float(rect.height()));
}

// ***** Image Pattern *****

class Q_CANVAS2D_EXPORT QCanvas2DImagePatternValueType : private QCanvasImagePattern
{
    Q_GADGET
    QML_ADDED_IN_VERSION(6, 12)
    QML_FOREIGN(QCanvasImagePattern)
    QML_VALUE_TYPE(imagepattern2d)
    QML_EXTENDED(QCanvas2DImagePatternValueType)
    QML_STRUCTURED_VALUE
    Q_PROPERTY(QPointF startPosition READ startPosition WRITE setStartPosition FINAL)
    Q_PROPERTY(QSizeF imageSize READ imageSize WRITE setImageSize FINAL)
    Q_PROPERTY(float rotation READ rotation WRITE setRotation FINAL)
    Q_PROPERTY(QColor tintColor READ tintColor WRITE setTintColor FINAL)

public:
    Q_INVOKABLE QCanvas2DImagePatternValueType() = default;
    QPointF startPosition() const;
    Q_INVOKABLE void setStartPosition(float x, float y);
    Q_INVOKABLE inline void setStartPosition(QPointF point);
    QSizeF imageSize() const;
    Q_INVOKABLE void setImageSize(float width, float height);
    Q_INVOKABLE inline void setImageSize(QSizeF size);
    float rotation() const;
    Q_INVOKABLE void setRotation(float rotation);
    QColor tintColor() const;
    Q_INVOKABLE void setTintColor(QColor color);
};

inline void QCanvas2DImagePatternValueType::setStartPosition(QPointF point)
{
    setStartPosition(float(point.x()), float(point.y()));
}

inline void QCanvas2DImagePatternValueType::setImageSize(QSizeF size)
{
    setImageSize(float(size.width()), float(size.height()));
}

// ***** Custom Brush *****

class Q_CANVAS2D_EXPORT QCanvas2DCustomBrushValueType : private QCanvasCustomBrush
{
    Q_GADGET
    QML_ADDED_IN_VERSION(6, 13)
    QML_FOREIGN(QCanvasCustomBrush)
    QML_VALUE_TYPE(custombrush2d)
    QML_EXTENDED(QCanvas2DCustomBrushValueType)
    QML_STRUCTURED_VALUE
    Q_PROPERTY(bool animationRunning READ isAnimationRunning WRITE setAnimationRunning FINAL)
    Q_PROPERTY(qreal animationTime READ animationTime WRITE setAnimationTime FINAL)

public:
    Q_INVOKABLE QCanvas2DCustomBrushValueType() = default;
    Q_INVOKABLE bool isValid() const;
    Q_INVOKABLE QStringList uniformNames() const;
    Q_INVOKABLE bool setUniformValue(const QString &name, const QVariant &value);
    Q_INVOKABLE QVariant uniformValue(const QString &name) const;
    Q_INVOKABLE QStringList textureNames() const;
    Q_INVOKABLE bool setTexture(const QString &name, const QCanvasImagePattern &pattern);
    bool isAnimationRunning() const;
    Q_INVOKABLE void setAnimationRunning(bool running);
    qreal animationTime() const;
    Q_INVOKABLE void setAnimationTime(qreal seconds);
};

QT_END_NAMESPACE

#endif // QCANVAS2DBRUSHVALUETYPE_P_H
