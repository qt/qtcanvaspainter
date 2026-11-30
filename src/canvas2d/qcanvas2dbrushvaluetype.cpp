// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only
// Qt-Security score:significant reason:default

#include "qcanvas2dbrushvaluetype_p.h"
#include "qcanvas2dutils_p.h"
#include <QtCanvasPainter/private/qcanvasimagepattern_p.h>
#include <QtQml/qjsvalue.h>

QT_BEGIN_NAMESPACE

// ***** Linear Gradient *****

/*!
    \qmlvaluetype lineargradient2d
    \inqmlmodule QtCanvas2D
    \since 6.12
    \brief Provides lineargradient2d type matching to QCanvasLinearGradient.

    This value type is provided by the \l{QtCanvas2D} import.

    \sa QCanvasLinearGradient
*/


/*!
    \qmlmethod void lineargradient2d::addColorStop(real offset, string color)

    Adds a color stop with the given \a color to the gradient at the given \a offset.
    0.0 is the offset at one end of the gradient, 1.0 is the offset at the other end.

    For example:

    \code
    const gradient = ctx.createLinearGradient(0, 0, 100, 100);
    gradient.addColorStop(0.0, Qt.rgba(1, 0, 0, 1));
    gradient.addColorStop(0.5, "#ff8040");
    gradient.addColorStop(1.0, "red");
    \endcode
*/

void QCanvas2DLinearGradientValueType::addColorStop(float offset, QColor color)
{
    QCanvasLinearGradient::addColorStop(offset, color);
}

/*!
    \qmlproperty point lineargradient2d::startPosition
    \since 6.13

    The start point of linear gradient.

    It can also be set with \l{setStartPosition()}.
*/

QPointF QCanvas2DLinearGradientValueType::startPosition() const
{
    return QCanvasLinearGradient::startPosition();
}

/*!
    \qmlmethod void lineargradient2d::setStartPosition(point start)
    \overload

    Sets the start point of linear gradient to \a start.
*/

/*!
    \qmlmethod void lineargradient2d::setStartPosition(real x, real y)

    Sets the start point of linear gradient to ( \a x, \a y).
*/

void QCanvas2DLinearGradientValueType::setStartPosition(float x, float y)
{
    QCanvasLinearGradient::setStartPosition(x, y);
}

/*!
    \qmlproperty point lineargradient2d::endPosition
    \since 6.13

    The end point of linear gradient.

    It can also be set with \l{setEndPosition()}.
*/

QPointF QCanvas2DLinearGradientValueType::endPosition() const
{
    return QCanvasLinearGradient::endPosition();
}

/*!
    \qmlmethod void lineargradient2d::setEndPosition(point end)
    \overload

    Sets the end point of linear gradient to \a end.
*/

/*!
    \qmlmethod void lineargradient2d::setEndPosition(real x, real y)

    Sets the end point of linear gradient to ( \a x, \a y).
*/

void QCanvas2DLinearGradientValueType::setEndPosition(float x, float y)
{
    QCanvasLinearGradient::setEndPosition(x, y);
}

// ***** Radial Gradient *****

/*!
    \qmlvaluetype radialgradient2d
    \inqmlmodule QtCanvas2D
    \since 6.12
    \brief Provides radialgradient2d type matching to QCanvasRadialGradient.

    This value type is provided by the \l{QtCanvas2D} import.

    \sa QCanvasRadialGradient
*/


/*!
    \qmlmethod void radialgradient2d::addColorStop(real offset, string color)

    Adds a color stop with the given \a color to the gradient at the given \a offset.
    0.0 is the offset at one end of the gradient, 1.0 is the offset at the other end.

    For example:

    \code
    const gradient = ctx.createRadialGradient(100, 1000, 10, 100, 100, 80);
    gradient.addColorStop(0.0, Qt.rgba(1, 0, 0, 1));
    gradient.addColorStop(0.5, "#ff8040");
    gradient.addColorStop(1.0, "red");
    \endcode
*/

void QCanvas2DRadialGradientValueType::addColorStop(float offset, QColor color)
{
    QCanvasRadialGradient::addColorStop(offset, color);
}

/*!
    \qmlproperty point radialgradient2d::centerPosition
    \since 6.13

    The center point of radial gradient.
    This is the same as \l outerCenterPosition.

    It can also be set with \l{setCenterPosition()}.
*/

QPointF QCanvas2DRadialGradientValueType::centerPosition() const
{
    return QCanvasRadialGradient::centerPosition();
}

/*!
    \qmlmethod void radialgradient2d::setCenterPosition(point center)
    \overload

    Sets the both center points of radial gradient to \a center.
    So after calling this, the gradient is symmetric (inner and outer
    positions are the same).
*/

/*!
    \qmlmethod void radialgradient2d::setCenterPosition(real x, real y)

    Sets the both center points of radial gradient to ( \a x, \a y).
    So after calling this, the gradient is symmetric (inner and outer
    positions are the same).

    \sa centerPosition
*/

void QCanvas2DRadialGradientValueType::setCenterPosition(float x, float y)
{
    return QCanvasRadialGradient::setCenterPosition(x, y);
}

/*!
    \qmlproperty point radialgradient2d::innerCenterPosition
    \since 6.13

    The inner center point of radial gradient.

    It can also be set with \l{setInnerCenterPosition()}.
*/

QPointF QCanvas2DRadialGradientValueType::innerCenterPosition() const
{
    return QCanvasRadialGradient::innerCenterPosition();
}

/*!
    \qmlmethod void radialgradient2d::setInnerCenterPosition(point center)
    \overload

    Sets the inner center point of radial gradient to \a center.
*/

/*!
    \qmlmethod void radialgradient2d::setInnerCenterPosition(real x, real y)

    Sets the inner center point of radial gradient to ( \a x, \a y).

    \sa innerCenterPosition
*/

void QCanvas2DRadialGradientValueType::setInnerCenterPosition(float x, float y)
{
    return QCanvasRadialGradient::setInnerCenterPosition(x, y);
}

/*!
    \qmlproperty point radialgradient2d::outerCenterPosition
    \since 6.13

    The outer center point of radial gradient.

    It can also be set with \l{setOuterCenterPosition()}.
*/

QPointF QCanvas2DRadialGradientValueType::outerCenterPosition() const
{
    return QCanvasRadialGradient::outerCenterPosition();
}

/*!
    \qmlmethod void radialgradient2d::setOuterCenterPosition(point center)
    \overload

    Sets the outer center point of radial gradient to \a center.
*/

/*!
    \qmlmethod void radialgradient2d::setOuterCenterPosition(real x, real y)

    Sets the outer center point of radial gradient to ( \a x, \a y).

    \sa outerCenterPosition
*/

void QCanvas2DRadialGradientValueType::setOuterCenterPosition(float x, float y)
{
    return QCanvasRadialGradient::setOuterCenterPosition(x, y);
}

/*!
    \qmlproperty real radialgradient2d::outerRadius
    \since 6.13

    The outer radius of radial gradient.

    It can also be set with \l{setOuterRadius()}.
*/

float QCanvas2DRadialGradientValueType::outerRadius() const
{
    return QCanvasRadialGradient::outerRadius();
}

/*!
    \qmlmethod void radialgradient2d::setOuterRadius(real radius)

    Sets the outer radius of radial gradient to \a radius.
    End color will be drawn at this radius from outer center position.
*/

void QCanvas2DRadialGradientValueType::setOuterRadius(float radius)
{
    return QCanvasRadialGradient::setOuterRadius(radius);
}

/*!
    \qmlproperty real radialgradient2d::innerRadius
    \since 6.13

    The inner radius of radial gradient.

    It can also be set with \l{setInnerRadius()}.
*/

float QCanvas2DRadialGradientValueType::innerRadius() const
{
    return QCanvasRadialGradient::innerRadius();
}

/*!
    \qmlmethod void radialgradient2d::setInnerRadius(real radius)

    Sets the inner radius of radial gradient to \a radius.
    Start color will be drawn at this radius from inner center position.
    The default inner radius is \c 0.0 meaning that gradient starts
    directly from inner center position.
*/

void QCanvas2DRadialGradientValueType::setInnerRadius(float radius)
{
    return QCanvasRadialGradient::setInnerRadius(radius);
}

// ***** Conical Gradient *****

/*!
    \qmlvaluetype conicalgradient2d
    \inqmlmodule QtCanvas2D
    \since 6.12
    \brief Provides conicalgradient2d type matching to QCanvasConicalGradient.

    This value type is provided by the \l{QtCanvas2D} import.

    \sa QCanvasConicalGradient
*/


/*!
    \qmlmethod void conicalgradient2d::addColorStop(real offset, string color)

    Adds a color stop with the given \a color to the gradient at the given \a offset.
    0.0 is the offset at one end of the gradient, 1.0 is the offset at the other end.

    For example:

    \code
    const gradient = ctx.createConicalGradient(100, 100, Math.PI / 2);
    gradient.addColorStop(0.0, Qt.rgba(1, 0, 0, 1));
    gradient.addColorStop(0.5, "#ff8040");
    gradient.addColorStop(1.0, "red");
    \endcode
*/

void QCanvas2DConicalGradientValueType::addColorStop(float offset, QColor color)
{
    QCanvasConicalGradient::addColorStop(offset, color);
}

/*!
    \qmlproperty point conicalgradient2d::centerPosition
    \since 6.13

    The center point of conical gradient.

    It can also be set with \l{setCenterPosition()}.
*/

QPointF QCanvas2DConicalGradientValueType::centerPosition() const
{
    return QCanvasConicalGradient::centerPosition();
}

/*!
    \qmlmethod void conicalgradient2d::setCenterPosition(point center)
    \overload

    Sets the center point of conical gradient to \a center.
*/

/*!
    \qmlmethod void conicalgradient2d::setCenterPosition(real x, real y)

    Sets the center point of conical gradient to ( \a x, \a y).
*/

void QCanvas2DConicalGradientValueType::setCenterPosition(float x, float y)
{
    QCanvasConicalGradient::setCenterPosition(x, y);
}

/*!
    \qmlproperty real conicalgradient2d::startAngle
    \since 6.13

    The start angle of conical gradient in radians.

    It can also be set with \l{setStartAngle()}.
*/

float QCanvas2DConicalGradientValueType::startAngle() const
{
    return QCanvasConicalGradient::startAngle();
}

/*!
    \qmlmethod void conicalgradient2d::setStartAngle(real angle)

    Sets the start angle of conical gradient to \a angle in radians.
    The angle starts from a line going horizontally right from the
    center, and proceeds clockwise.
*/

void QCanvas2DConicalGradientValueType::setStartAngle(float angle)
{
    QCanvasConicalGradient::setStartAngle(angle);
}

// ***** Box Gradient *****

/*!
    \qmlvaluetype boxgradient2d
    \inqmlmodule QtCanvas2D
    \since 6.12
    \brief Provides boxgradient2d type matching to QCanvasBoxGradient.

    This value type is provided by the \l{QtCanvas2D} import.

    \sa QCanvasBoxGradient
*/


/*!
    \qmlmethod void boxgradient2d::addColorStop(real offset, string color)

    Adds a color stop with the given \a color to the gradient at the given \a offset.
    0.0 is the offset at one end of the gradient, 1.0 is the offset at the other end.

    For example:

    \code
    const gradient = ctx.createBoxGradient(50, 50, 100, 100, 20, 10);
    gradient.addColorStop(0.0, Qt.rgba(1, 0, 0, 1));
    gradient.addColorStop(0.5, "#ff8040");
    gradient.addColorStop(1.0, "red");
    \endcode
*/

void QCanvas2DBoxGradientValueType::addColorStop(float offset, QColor color)
{
    QCanvasBoxGradient::addColorStop(offset, color);
}

/*!
    \qmlproperty rect boxgradient2d::rect
    \since 6.13

    The rectangle area of the box gradient.

    It can also be set with \l{setRect()}.
*/

QRectF QCanvas2DBoxGradientValueType::rect() const
{
    return QCanvasBoxGradient::rect();
}

/*!
    \qmlmethod void boxgradient2d::setRect(rect)
    \overload

    Sets the rectangle of box gradient to \a rect.
*/

/*!
    \qmlmethod void boxgradient2d::setRect(x, y, width, height)

    Sets the rectangle of box gradient to position ( \a x, \a y) and size ( \a width, \a height).
*/

void QCanvas2DBoxGradientValueType::setRect(float x, float y, float width, float height)
{
    QCanvasBoxGradient::setRect(x, y, width, height);
}

/*!
    \qmlproperty real boxgradient2d::feather
    \since 6.13

    The feather of the box gradient.

    It can also be set with \l{setFeather()}.
*/

float QCanvas2DBoxGradientValueType::feather() const
{
    return QCanvasBoxGradient::feather();
}

/*!
    \qmlmethod void boxgradient2d::setFeather(real feather)

    Sets the feather of box gradient to \a feather.
*/

void QCanvas2DBoxGradientValueType::setFeather(float feather)
{
    QCanvasBoxGradient::setFeather(feather);
}

/*!
    \qmlproperty real boxgradient2d::radius
    \since 6.13

    The radius of the box gradient.

    It can also be set with \l{setRadius()}.
*/

float QCanvas2DBoxGradientValueType::radius() const
{
    return QCanvasBoxGradient::radius();
}

/*!
    \qmlmethod void boxgradient2d::setRadius(real radius)

    Sets the radius of box gradient to \a radius.
    The maximum radius is half of width or height of \l rect,
    depending on which one is smaller.
*/

void QCanvas2DBoxGradientValueType::setRadius(float radius)
{
    QCanvasBoxGradient::setRadius(radius);
}

// ***** Grid Pattern *****

/*!
    \qmlvaluetype gridpattern2d
    \inqmlmodule QtCanvas2D
    \since 6.12
    \brief Provides gridpattern2d type matching to QCanvasGridPattern.

    This value type is provided by the \l{QtCanvas2D} import.

    \sa QCanvasGridPattern
*/

/*!
    \qmlproperty point gridpattern2d::startPosition
    \since 6.13

    The start point of grid pattern.

    It can also be set with \l{setStartPosition()}.
*/

QPointF QCanvas2DGridPatternValueType::startPosition() const
{
    return QCanvasGridPattern::startPosition();
}

/*!
    \qmlmethod void gridpattern2d::setStartPosition(point start)
    \overload

    Sets the start point of grid pattern to \a start.
    Start position means top-left corner of the grid in pattern.
    Pattern will then be extended to all positions from here.
    The default value is \c{(0.0, 0.0)}.
*/

/*!
    \qmlmethod void gridpattern2d::setStartPosition(real x, real y)

    Sets the start point of grid pattern to (\a x, \a y).
    Start position means top-left corner of the grid in pattern.
    Pattern will then be extended to all positions from here.
    The default value is \c{(0.0, 0.0)}.
*/

void QCanvas2DGridPatternValueType::setStartPosition(float x, float y)
{
    QCanvasGridPattern::setStartPosition(x, y);
}

/*!
    \qmlproperty size gridpattern2d::cellSize
    \since 6.13

    The size of a single cell in grid pattern.

    It can also be set with \l{setCellSize()}.
*/

QSizeF QCanvas2DGridPatternValueType::cellSize() const
{
    return QCanvasGridPattern::cellSize();
}

/*!
    \qmlmethod void gridpattern2d::setCellSize(size cellSize)
    \overload

    Sets the size of a single cell in grid pattern to \a cellSize.
    When width is \c 0, the horizontal bars are not painted.
    When height is \c 0, the vertical bars are not painted.
    The default value is \c{(10, 10)}.
*/

/*!
    \qmlmethod void gridpattern2d::setCellSize(real width, real height)

    Sets the size of a single cell in grid pattern to \a width, \a height.
    When width is \c 0, the horizontal bars are not painted.
    When height is \c 0, the vertical bars are not painted.
    The default value is \c{(10, 10)}.
*/

void QCanvas2DGridPatternValueType::setCellSize(float width, float height)
{
    QCanvasGridPattern::setCellSize(width, height);
}

/*!
    \qmlproperty real gridpattern2d::lineWidth
    \since 6.13

    The width of a stroke line in grid pattern.

    It can also be set with \l{setLineWidth()}.
*/

float QCanvas2DGridPatternValueType::lineWidth() const
{
    return QCanvasGridPattern::lineWidth();
}

/*!
    \qmlmethod void gridpattern2d::setLineWidth(real width)

    Sets the width of a stroke line in grid pattern to \a width.
    The default value is \c 1.0.
*/

void QCanvas2DGridPatternValueType::setLineWidth(float width)
{
    QCanvasGridPattern::setLineWidth(width);
}

/*!
    \qmlproperty real gridpattern2d::feather
    \since 6.13

    The pattern feather in pixels.

    It can also be set with \l{setFeather()}.
*/

float QCanvas2DGridPatternValueType::feather() const
{
    return QCanvasGridPattern::feather();
}

/*!
    \qmlmethod void gridpattern2d::setFeather(real feather)

    Sets the pattern feather to \a feather in pixels.
    The default value is \c 1.0, meaning a single pixel antialiasing.
*/

void QCanvas2DGridPatternValueType::setFeather(float feather)
{
    QCanvasGridPattern::setFeather(feather);
}

/*!
    \qmlproperty real gridpattern2d::rotation
    \since 6.13

    The pattern rotation in radians.

    It can also be set with \l{setRotation()}.
*/

float QCanvas2DGridPatternValueType::rotation() const
{
    return QCanvasGridPattern::rotation();
}

/*!
    \qmlmethod void gridpattern2d::setRotation(real rotation)

    Sets the pattern rotation to \a rotation in radians.
    Rotation is done around the grid \l startPosition.
    The default value is \c 0.0, meaning the grid is not rotated.
*/

void QCanvas2DGridPatternValueType::setRotation(float rotation)
{
    QCanvasGridPattern::setRotation(rotation);
}

/*!
    \qmlproperty color gridpattern2d::lineColor
    \since 6.13

    The pattern grid line color.

    It can also be set with \l{setLineColor()}.
*/

QColor QCanvas2DGridPatternValueType::lineColor() const
{
    return QCanvasGridPattern::lineColor();
}

/*!
    \qmlmethod void gridpattern2d::setLineColor(color lineColor)

    Sets the pattern grid line color to \a lineColor.
    The default value is white.
*/

void QCanvas2DGridPatternValueType::setLineColor(QColor color)
{
    QCanvasGridPattern::setLineColor(color);
}

/*!
    \qmlproperty color gridpattern2d::backgroundColor
    \since 6.13

    The pattern grid background color.

    It can also be set with \l{setBackgroundColor()}.
*/

QColor QCanvas2DGridPatternValueType::backgroundColor() const
{
    return QCanvasGridPattern::backgroundColor();
}

/*!
    \qmlmethod void gridpattern2d::setBackgroundColor(color backgroundColor)

    Sets the pattern grid background color to \a backgroundColor.
    The default value is black.
*/

void QCanvas2DGridPatternValueType::setBackgroundColor(QColor color)
{
    QCanvasGridPattern::setBackgroundColor(color);
}

// ***** Box Shadow *****

/*!
    \qmlvaluetype boxshadow2d
    \inqmlmodule QtCanvas2D
    \since 6.12
    \brief Provides boxshadow2d type matching to QCanvasBoxShadow.

    This value type is provided by the \l{QtCanvas2D} import.

    \sa QCanvasBoxShadow
*/

/*!
    \qmlproperty rect boxshadow2d::rect
    \since 6.13

    The rect area of shadow box.

    It can also be set with \l{setRect()}.
*/

QRectF QCanvas2DBoxShadowValueType::rect() const
{
    return QCanvasBoxShadow::rect();
}

/*!
    \qmlmethod void boxshadow2d::setRect(rect shadowRect)
    \overload

    Sets the rect area of shadow box to \a shadowRect.
*/

/*!
    \qmlmethod void boxshadow2d::setRect(real x, real y, real width, real height)

    Sets the rect area of shadow box to (\a x, \a y, \a width, \a height).
    \sa rect
*/

void QCanvas2DBoxShadowValueType::setRect(float x, float y, float width, float height)
{
    QCanvasBoxShadow::setRect(x, y, width, height);
}

/*!
    \qmlmethod rect boxshadow2d::boundingRect()

    Returns the area covered by the shadow. This takes into
    account the shadow \l rect, \l blur and \l spread.
    If you don't want to use \l QCanvasPainter::drawBoxShadow() helper
    method, this can be used to for e.g. adding correctly sized
    \l QCanvasPainter::rect() into the path.

    \sa setRect(), setBlur(), setSpread()
*/

QRectF QCanvas2DBoxShadowValueType::boundingRect() const
{
    return QCanvasBoxShadow::boundingRect();
}

/*!
    \qmlproperty real boxshadow2d::radius
    \since 6.13

    The radius of shadow box.

    It can also be set with \l{setRadius()}.
*/

float QCanvas2DBoxShadowValueType::radius() const
{
    return QCanvasBoxShadow::radius();
}

/*!
    \qmlmethod void boxshadow2d::setRadius(real radius)

    Sets the shadow corner radius to \a radius in pixels.
    The default value is \c 0.0 meaning no radius.
*/

void QCanvas2DBoxShadowValueType::setRadius(float radius)
{
    QCanvasBoxShadow::setRadius(radius);
}

/*!
    \qmlproperty real boxshadow2d::blur
    \since 6.13

    The blur of shadow box.

    It can also be set with \l{setBlur()}.
*/

float QCanvas2DBoxShadowValueType::blur() const
{
    return QCanvasBoxShadow::blur();
}

/*!
    \qmlmethod void boxshadow2d::setBlur(real blur)

    Sets the shadow blur to \a blur in pixels.
    The default value is \c 0.0 meaning no blur.
*/

void QCanvas2DBoxShadowValueType::setBlur(float blur)
{
    QCanvasBoxShadow::setBlur(blur);
}

/*!
    \qmlproperty real boxshadow2d::spread
    \since 6.13

    The spread of shadow box.

    It can also be set with \l{setSpread()}.
*/

float QCanvas2DBoxShadowValueType::spread() const
{
    return QCanvasBoxShadow::spread();
}

/*!
    \qmlmethod void boxshadow2d::setSpread(real spread)

    Sets the shadow spread to \a spread in pixels.
    The default value is \c 0.0 meaning no spread.
*/

void QCanvas2DBoxShadowValueType::setSpread(float spread)
{
    QCanvasBoxShadow::setSpread(spread);
}

/*!
    \qmlproperty color boxshadow2d::color
    \since 6.13

    The color of shadow box.

    It can also be set with \l{setColor()}.
*/

QColor QCanvas2DBoxShadowValueType::color() const
{
    return QCanvasBoxShadow::color();
}

/*!
    \qmlmethod void boxshadow2d::setColor(color shadowColor)

    Sets the shadow color to \a shadowColor.
    The default value is black with full opacity.
*/

void QCanvas2DBoxShadowValueType::setColor(QColor color)
{
    QCanvasBoxShadow::setColor(color);
}

/*!
    \qmlproperty real boxshadow2d::topLeftRadius
    \since 6.13

    The top-left radius of shadow box.
    When this is \c -1, painting of the shadow
    will use the value of \l radius for this corner.
    The default value is \c -1.

    It can also be set with \l{setTopLeftRadius()}.
*/

float QCanvas2DBoxShadowValueType::topLeftRadius() const
{
    return QCanvasBoxShadow::topLeftRadius();
}

/*!
    \qmlmethod void boxshadow2d::setTopLeftRadius(real radius)

    Sets the top-left corner radius to \a radius.
    The default value is \c -1 which means that individual
    radius has not been set for this corner, and common \l radius
    is used instead.
*/

void QCanvas2DBoxShadowValueType::setTopLeftRadius(float radius)
{
    QCanvasBoxShadow::setTopLeftRadius(radius);
}

/*!
    \qmlproperty real boxshadow2d::topRightRadius
    \since 6.13

    The top-right radius of shadow box.
    When this is \c -1, painting of the shadow
    will use the value of \l radius for this corner.
    The default value is \c -1.

    It can also be set with \l{setTopRightRadius()}.
*/

float QCanvas2DBoxShadowValueType::topRightRadius() const
{
    return QCanvasBoxShadow::topRightRadius();
}

/*!
    \qmlmethod void boxshadow2d::setTopRightRadius(real radius)

    Sets the top-right corner radius to \a radius.
    The default value is \c -1 which means that individual
    radius has not been set for this corner, and common \l radius
    is used instead.
*/

void QCanvas2DBoxShadowValueType::setTopRightRadius(float radius)
{
    QCanvasBoxShadow::setTopRightRadius(radius);
}

/*!
    \qmlproperty real boxshadow2d::bottomLeftRadius
    \since 6.13

    The bottom-left radius of shadow box.
    When this is \c -1, painting of the shadow
    will use the value of \l radius for this corner.
    The default value is \c -1.

    It can also be set with \l{setBottomLeftRadius()}.
*/

float QCanvas2DBoxShadowValueType::bottomLeftRadius() const
{
    return QCanvasBoxShadow::bottomLeftRadius();
}

/*!
    \qmlmethod void boxshadow2d::setBottomLeftRadius(real radius)

    Sets the bottom-left corner radius to \a radius.
    The default value is \c -1 which means that individual
    radius has not been set for this corner, and common \l radius
    is used instead.
*/

void QCanvas2DBoxShadowValueType::setBottomLeftRadius(float radius)
{
    QCanvasBoxShadow::setBottomLeftRadius(radius);
}

/*!
    \qmlproperty real boxshadow2d::bottomRightRadius
    \since 6.13

    The bottom-right radius of shadow box.
    When this is \c -1, painting of the shadow
    will use the value of \l radius for this corner.
    The default value is \c -1.

    It can also be set with \l{setBottomRightRadius()}.
*/

float QCanvas2DBoxShadowValueType::bottomRightRadius() const
{
    return QCanvasBoxShadow::bottomRightRadius();
}

/*!
    \qmlmethod void boxshadow2d::setBottomRightRadius(real radius)

    Sets the bottom-right corner radius to \a radius.
    The default value is \c -1 which means that individual
    radius has not been set for this corner, and common \l radius
    is used instead.
*/

void QCanvas2DBoxShadowValueType::setBottomRightRadius(float radius)
{
    QCanvasBoxShadow::setBottomRightRadius(radius);
}

// ***** Image Pattern *****

/*!
    \qmlvaluetype imagepattern2d
    \inqmlmodule QtCanvas2D
    \since 6.12
    \brief Provides imagepattern2d type matching to QCanvasImagePattern.

    This value type is provided by the \l{QtCanvas2D} import.

    \sa QCanvasImagePattern
*/

/*!
    \qmlproperty point imagepattern2d::startPosition
    \since 6.13

    The start point of image pattern.

    It can also be set with \l{setStartPosition()}.
*/

QPointF QCanvas2DImagePatternValueType::startPosition() const
{
    return QCanvasImagePattern::startPosition();
}

/*!
    \qmlmethod void imagepattern2d::setStartPosition(point start)
    \overload

    Sets the start point of image pattern to \a start.
    Start position means top-left corner of an image in pattern.
    Pattern will then be extended to all positions from here
    (if image \c Repeat flag has been set).
*/

/*!
    \qmlmethod void imagepattern2d::setStartPosition(real x, real y)

    Sets the start point of image pattern to (\a x, \a y).
    Start position means top-left corner of an image in pattern.
    Pattern will then be extended to all positions from here
    (if image \c Repeat flag has been set).
*/

void QCanvas2DImagePatternValueType::setStartPosition(float x, float y)
{
    QCanvasImagePattern::setStartPosition(x, y);
}

/*!
    \qmlproperty size imagepattern2d::imageSize
    \since 6.13

    The size of a single image in pattern.

    It can also be set with \l{setImageSize()}.
*/

QSizeF QCanvas2DImagePatternValueType::imageSize() const
{
    return QCanvasImagePattern::imageSize();
}

/*!
    \qmlmethod void imagepattern2d::setImageSize(size imageSize)
    \overload

    Sets the size of a single image in pattern to \a imageSize.
*/

/*!
    \qmlmethod void imagepattern2d::setImageSize(real width, real height)

    Sets the size of a single image in pattern to ( \a width, \a height).
*/

void QCanvas2DImagePatternValueType::setImageSize(float width, float height)
{
    QCanvasImagePattern::setImageSize(width, height);
}

/*!
    \qmlproperty real imagepattern2d::rotation
    \since 6.13

    The pattern rotation in radians.

    It can also be set with \l{setRotation()}.
*/

float QCanvas2DImagePatternValueType::rotation() const
{
    return QCanvasImagePattern::rotation();
}

/*!
    \qmlmethod void imagepattern2d::setRotation(real rotation)

    Sets the pattern rotation to \a rotation in radians.
    Rotation is done around the image \l startPosition.
    The default value is \c 0.0, meaning the image is not rotated.
*/

void QCanvas2DImagePatternValueType::setRotation(float rotation)
{
    QCanvasImagePattern::setRotation(rotation);
}

/*!
    \qmlproperty color imagepattern2d::tintColor
    \since 6.13

    The pattern tint color.

    It can also be set with \l{setTintColor()}.
*/

QColor QCanvas2DImagePatternValueType::tintColor() const
{
    return QCanvasImagePattern::tintColor();
}

/*!
    \qmlmethod void imagepattern2d::setTintColor(color tintColor)

    Sets the pattern tint color to \a tintColor.
    The color of the pattern image will be multiplied with
    this tint color in the shader.
    The default value is white, meaning no tinting.
    \note To set alpha globally, use QCanvasPainter::setGlobalAlpha()
*/

void QCanvas2DImagePatternValueType::setTintColor(QColor color)
{
    QCanvasImagePattern::setTintColor(color);
}

// ***** Custom Brush *****

/*!
    \qmlvaluetype custombrush2d
    \inqmlmodule QtCanvas2D
    \since 6.13
    \preliminary
    \brief Provides custombrush2d type matching to QCanvasCustomBrush.

    This value type is provided by the \l{QtCanvas2D} import.

    A custom brush fills and strokes with custom shaders. It is created with
    \l{Canvas2DContext::}{createCustomBrush()} from a brush file generated by
    \l qt_add_canvas_brush. The uniforms of the shaders are set by name:

    \code
    const brush = ctx.createCustomBrush(":/brushes/GlowBrush.qcb");
    brush.setUniformValue("glowColor", "orange");
    brush.setUniformValue("glowRadius", 4.0);
    ctx.fillStyle = brush;
    ctx.fillText("Glowing", 20, 40);
    \endcode

    Like the other brushes, custom brushes are values. Changes to a brush
    take effect when the brush is set as \l{Canvas2DContext::}{fillStyle} or
    \l{Canvas2DContext::}{strokeStyle} again.

    A brush animates while its animation is running, and the canvas keeps
    rendering new frames while such brushes are drawn. The \c onPaint handler
    does not need to be called for each frame. Each brush has its own
    animation, like QCanvasCustomBrush, and a created brush starts paused at
    zero. To continue the animation in the next paints, keep the brush, for
    example in a property:

    \code
    property custombrush2d waveBrush

    onPaint: {
        const ctx = getContext("2d");
        if (!waveBrush.isValid())
            waveBrush = ctx.createCustomBrush(":/brushes/WaveBrush.qcb");
        // Starts the animation in the first paint, continues it in the next
        waveBrush.animationRunning = waving;
        ctx.fillStyle = waveBrush;
        ctx.fillRect(0, 0, width, height);
    }
    \endcode

    \sa QCanvasCustomBrush, {Custom Brushes}
*/

/*!
    \qmlmethod bool custombrush2d::isValid()

    Returns \c true if the brush has valid shaders.
*/

bool QCanvas2DCustomBrushValueType::isValid() const
{
    return QCanvasCustomBrush::isValid();
}

static QStringList toStringList(const QList<QByteArray> &names)
{
    QStringList list;
    list.reserve(names.size());
    for (const QByteArray &name : names)
        list.append(QString::fromUtf8(name));
    return list;
}

/*!
    \qmlmethod list<string> custombrush2d::uniformNames()

    Returns the names of the uniforms of the brush shaders.

    \sa setUniformValue()
*/

QStringList QCanvas2DCustomBrushValueType::uniformNames() const
{
    return toStringList(QCanvasCustomBrush::uniformNames());
}

/*!
    \qmlmethod bool custombrush2d::setUniformValue(string name, var value)

    Sets the uniform \a name of the brush shaders to \a value. Returns
    \c false if there is no such uniform or \a value cannot be converted to
    the type of the uniform.

    Numbers are used for \c float, \c int, \c uint and \c bool uniforms.
    Float vectors accept \l vector2d, \l vector3d and \l vector4d values,
    \c vec2 also \l point and \l size, and \c vec4 also \l rect, and
    \c ivec2 accepts \l point and \l size. Colors can
    be given to \c vec3 and \c vec4 as \l color values or color names, such
    as \c "orange" or \c "#ff8000". A \c mat4 accepts a \l matrix4x4 and a
    \c mat3 a \l transform2d. All vectors and matrices accept also arrays
    of numbers, matrices in column-major order. Array uniforms accept arrays
    of these.

    \code
    brush.setUniformValue("tint", "#2f6bff");
    brush.setUniformValue("center", Qt.point(0.5, 0.5));
    brush.setUniformValue("lightPos", [0.25, 0.75]);
    brush.setUniformValue("colors", ["red", "orange", "yellow", "white"]);
    \endcode

    \sa QCanvasCustomBrush::setUniformValue()
*/

bool QCanvas2DCustomBrushValueType::setUniformValue(const QString &name, const QVariant &value)
{
    // JS arrays arrive as QJSValue
    if (value.metaType() == QMetaType::fromType<QJSValue>())
        return QCanvasCustomBrush::setUniformValue(name.toUtf8(), value.value<QJSValue>().toVariant());
    return QCanvasCustomBrush::setUniformValue(name.toUtf8(), value);
}

/*!
    \qmlmethod var custombrush2d::uniformValue(string name)

    Returns the value of the uniform \a name. Colors are returned as
    \l vector3d or \l vector4d values with premultiplied alpha.
*/

QVariant QCanvas2DCustomBrushValueType::uniformValue(const QString &name) const
{
    return QCanvasCustomBrush::uniformValue(name.toUtf8());
}

/*!
    \qmlmethod list<string> custombrush2d::textureNames()

    Returns the names of the textures of the brush shaders.

    \sa setTexture()
*/

QStringList QCanvas2DCustomBrushValueType::textureNames() const
{
    return toStringList(QCanvasCustomBrush::textureNames());
}

/*!
    \qmlmethod bool custombrush2d::setTexture(string name, imagepattern2d pattern)

    Sets the image of \a pattern as the texture \a name of the brush shaders.
    The pattern is created with \l{Canvas2DContext::}{createPattern()}, and
    its repetition and options set how the texture repeats and is filtered.
    Other properties of the pattern are not used. Returns \c false if there
    is no such texture.

    Like image patterns, the pattern must be created in the same paint where
    the brush is used. Until the image is loaded, the brush is drawn with a
    transparent texture.

    \code
    brush.setTexture("grain", ctx.createPattern("grain.png", "repeat"));
    \endcode
*/

bool QCanvas2DCustomBrushValueType::setTexture(const QString &name, const QCanvasImagePattern &pattern)
{
    // The renderer sets the image, found by the placeholder image
    return QCanvasCustomBrush::setTexture(name.toUtf8(),
                                          QCanvasImagePatternPrivate::get(&pattern)->image);
}

/*!
    \qmlproperty bool custombrush2d::animationRunning

    \c true if the animation of the brush is running.

    It can also be set with \l{setAnimationRunning()}.
*/

bool QCanvas2DCustomBrushValueType::isAnimationRunning() const
{
    return QCanvasCustomBrush::isAnimationRunning();
}

/*!
    \qmlmethod void custombrush2d::setAnimationRunning(bool running)

    Pauses the animation of the brush when \a running is \c false, and
    resumes it when \a running is \c true. The animation is not running by
    default.

    This affects only this brush, also when other brushes are created from
    the same brush file. Calling this in each paint with the same \a running
    value does not restart the animation.

    \sa QCanvasCustomBrush::setAnimationRunning()
*/

void QCanvas2DCustomBrushValueType::setAnimationRunning(bool running)
{
    QCanvasCustomBrush::setAnimationRunning(running);
}

/*!
    \qmlproperty real custombrush2d::animationTime

    The animation time of the brush in seconds.

    It can also be set with \l{setAnimationTime()}.
*/

qreal QCanvas2DCustomBrushValueType::animationTime() const
{
    return QCanvasCustomBrush::animationTime();
}

/*!
    \qmlmethod void custombrush2d::setAnimationTime(real seconds)

    Sets the animation time of the brush to \a seconds. A running animation
    continues from the new time.

    To drive the animation from QML, pause the animation and set the time in
    each paint:

    \code
    brush.setAnimationRunning(false);
    brush.setAnimationTime(elapsedSeconds);
    \endcode

    \sa QCanvasCustomBrush::setAnimationTime()
*/

void QCanvas2DCustomBrushValueType::setAnimationTime(qreal seconds)
{
    QCanvasCustomBrush::setAnimationTime(seconds);
}

QT_END_NAMESPACE
