// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only
// Qt-Security score:significant reason:default

#include "qcanvas2dcontext_p.h"
#include "qcanvas2dcommandbuffer_p.h"
#include "qcanvas2ditem_p.h"
#include "qcanvas2dutils_p.h"

#include <QtQuick/private/qquickimage_p.h>

#include <QtQml/qjsengine.h>
#include <QtQml/qqmlfile.h>
#include <QtQml/qqmlinfo.h>

#include <QtGui/qfontmetrics.h>

#include <QtCore/qdatetime.h>
#include <QtCore/qdir.h>
#include <QtCore/qfileinfo.h>

#include <algorithm>
#include <optional>

QT_BEGIN_NAMESPACE

using namespace Qt::StringLiterals;

/*!
    \qmltype Canvas2DContext
    \inqmlmodule QtCanvas2D
    \since 6.12
    \brief Provides a 2D context for drawing on a Canvas2D item.

    The Canvas2DContext object can be created by \c Canvas item's \c getContext()
    method:
    \code
    Canvas2D {
      id: canvas
      onPaint: {
         var ctx = canvas.getContext('2d');
         //...
      }
    }
    \endcode
    The Context2D API implements the same \l
    {http://www.w3.org/TR/2dcontext}{W3C Canvas 2D Context API standard} with
    some enhanced features.

    The Context2D API provides the rendering \b{context} which defines the
    methods and attributes needed to draw on the \c Canvas item. The following
    assigns the canvas rendering context to a \c{context} variable:
    \code
    var context = mycanvas.getContext("2d")
    \endcode

    Here is a simple example of using Canvas2D to create a round button.
    \table
    \row
    \li \inlineimage canvas2d-buttonexample.webp
    \li
    \code
    let offsetX = 2;
    let offsetY = 4;
    let shadow = ctx.createBoxShadow(40 + offsetX, 70 + offsetY,
                                     120, 60);
    shadow.setRadius(30);
    shadow.setBlur(15);
    shadow.setColor("#60373F26");
    ctx.drawBoxShadow(shadow);
    // Paint rounded rect
    ctx.beginPath();
    ctx.roundRect(40, 70, 120, 60, 30);
    ctx.fillStyle = "#DBEB00";
    ctx.fill();
    // Paint text
    ctx.textAlign = "center";
    ctx.textBaseline = "middle";
    ctx.font = "24px 'Titillium Web'";
    ctx.fillStyle = "#373F26";
    ctx.fillText("CLICK!", 100, 100);
    \endcode
    \endtable

    Here is another example of painting a simple graph.
    \table
    \row
    \li \inlineimage canvas2d-graphexample.webp
    \li
    \code
    // Paint grid
    const grid = ctx.createGridPattern(0, 0, 10, 10,
                                       "#404040",
                                       "#202020");
    const w = 200;
    const h = 200;
    ctx.fillStyle = grid;
    ctx.fillRect(0, 0, w, h);
    // Paint axis
    ctx.fillStyle = "white";
    ctx.fillRect(0, 0.5 * h - 1, w, 2);
    ctx.fillRect(0.5 * w - 1, 0, 2, h);
    // Paint shadowed graph
    ctx.beginPath();
    ctx.moveTo(20, h * 0.8);
    ctx.bezierCurveTo(w * 0.2, h * 0.4,
                      w * 0.5, h * 0.8,
                      w - 20, h * 0.2);
    ctx.antialias = 10;
    ctx.lineWidth = 12;
    ctx.strokeStyle = "#D0000000";
    ctx.stroke();
    ctx.antialias = 1;
    ctx.lineWidth = 6;
    const lg = ctx.createLinearGradient(0, 0, 0, h);
    lg.addColorStop(0, "red");
    lg.addColorStop(1, "green");
    ctx.strokeStyle = lg;
    ctx.stroke();
    \endcode
    \endtable
*/

namespace {

// The names of the enum values in the Canvas2D API. The first name of each
// value is the one that the getters return.
template <typename E>
struct EnumName
{
    QLatin1StringView name;
    E value;
};

using P = QCanvasPainter;

constexpr EnumName<P::CompositeOperation> compositeOperations[] = {
    { "source-over"_L1, P::CompositeOperation::SourceOver },
    { "source-atop"_L1, P::CompositeOperation::SourceAtop },
    { "destination-out"_L1, P::CompositeOperation::DestinationOut },
};

constexpr EnumName<P::FillRule> fillRules[] = {
    { "nonzero"_L1, P::FillRule::NonZero },
    { "evenodd"_L1, P::FillRule::EvenOdd },
    { "WindingFill"_L1, P::FillRule::NonZero },
    { "OddEvenFill"_L1, P::FillRule::EvenOdd },
};

constexpr EnumName<P::PathWinding> pathWindings[] = {
    { "counterclockwise"_L1, P::PathWinding::CounterClockWise },
    { "clockwise"_L1, P::PathWinding::ClockWise },
    { "CounterClockWise"_L1, P::PathWinding::CounterClockWise },
    { "ClockWise"_L1, P::PathWinding::ClockWise },
};

constexpr EnumName<P::LineCap> lineCaps[] = {
    { "butt"_L1, P::LineCap::Butt },
    { "round"_L1, P::LineCap::Round },
    { "square"_L1, P::LineCap::Square },
};

constexpr EnumName<P::LineJoin> lineJoins[] = {
    { "miter"_L1, P::LineJoin::Miter },
    { "round"_L1, P::LineJoin::Round },
    { "bevel"_L1, P::LineJoin::Bevel },
};

constexpr EnumName<P::TextAlign> textAligns[] = {
    { "start"_L1, P::TextAlign::Start },
    { "end"_L1, P::TextAlign::End },
    { "left"_L1, P::TextAlign::Left },
    { "right"_L1, P::TextAlign::Right },
    { "center"_L1, P::TextAlign::Center },
};

constexpr EnumName<P::TextBaseline> textBaselines[] = {
    { "alphabetic"_L1, P::TextBaseline::Alphabetic },
    { "top"_L1, P::TextBaseline::Top },
    { "hanging"_L1, P::TextBaseline::Hanging },
    { "middle"_L1, P::TextBaseline::Middle },
    { "bottom"_L1, P::TextBaseline::Bottom },
};

constexpr EnumName<P::WrapMode> wrapModes[] = {
    { "nowrap"_L1, P::WrapMode::NoWrap },
    { "wrap"_L1, P::WrapMode::Wrap },
    { "wordwrap"_L1, P::WrapMode::WordWrap },
    { "wrapanywhere"_L1, P::WrapMode::WrapAnywhere },
};

constexpr EnumName<P::TextDirection> textDirections[] = {
    { "inherit"_L1, P::TextDirection::Inherit },
    { "ltr"_L1, P::TextDirection::LeftToRight },
    { "rtl"_L1, P::TextDirection::RightToLeft },
    { "auto"_L1, P::TextDirection::Auto },
};

template <typename E, size_t N>
std::optional<E> enumValue(const EnumName<E> (&names)[N], QStringView name)
{
    for (const auto &n : names) {
        if (name == n.name)
            return n.value;
    }
    return std::nullopt;
}

template <typename E, size_t N>
QString enumName(const EnumName<E> (&names)[N], E value)
{
    for (const auto &n : names) {
        if (n.value == value)
            return n.name;
    }
    return names[0].name;
}

// Sets the value, and returns whether it changed
template <typename T>
bool update(T &field, const T &value)
{
    if (field == value)
        return false;
    field = value;
    return true;
}

template <typename... T>
bool isFinite(T... values)
{
    return (qIsFinite(values) && ...);
}

template <typename... Brushes>
QCanvasBrush brushFrom(const QVariant &value)
{
    QCanvasBrush brush;
    (void)((value.metaType() == QMetaType::fromType<Brushes>()
            && (brush = *static_cast<const Brushes *>(value.constData()), true)) || ...);
    return brush;
}

// A fill or stroke style is a color, as a string or a QML color, or a brush
bool toStyle(const QVariant &value, QColor *color, QCanvasBrush *brush)
{
    if (value.metaType() == QMetaType::fromType<QColor>()) {
        *color = value.value<QColor>();
        return color->isValid();
    }
    if (value.metaType() == QMetaType::fromType<QString>()) {
        *color = QColor::fromString(value.toString());
        return color->isValid();
    }
    *brush = brushFrom<QCanvasLinearGradient, QCanvasRadialGradient, QCanvasConicalGradient,
                       QCanvasBoxGradient, QCanvasBoxShadow, QCanvasGridPattern,
                       QCanvasImagePattern, QCanvasCustomBrush, QCanvasBrush>(value);
    return brush->type() != QCanvasBrush::BrushType::Invalid;
}

// Colors as #RRGGBB with full alpha, #AARRGGBB otherwise, and brushes as assigned
QVariant styleValue(QColor color, const QVariant &brush)
{
    if (!color.isValid())
        return brush;
    color = color.toRgb();
    return color.name(color.alpha() == 255 ? QColor::HexRgb : QColor::HexArgb);
}

// The affine part of a transform, as Canvas2D does not support perspective
std::optional<QTransform> toAffine(const QTransform &t)
{
    if (!isFinite(t.m11(), t.m12(), t.m21(), t.m22(), t.m31(), t.m32()))
        return std::nullopt;
    return QTransform(t.m11(), t.m12(), t.m21(), t.m22(), t.m31(), t.m32());
}

// Returns the file path of a brush file given in QML
QString brushFilePath(const QCanvas2DItem *canvas, const QString &path)
{
    if (path.startsWith(u':') || QDir::isAbsolutePath(path))
        return path;
    const QUrl url = canvas->resolvedUrl(QUrl(path));
    const QString file = QQmlFile::urlToLocalFileOrQrc(url);
    if (file.isEmpty())
        qmlWarning(canvas) << "createCustomBrush(): Only local files and resources are supported:" << url;
    return file;
}

// The modification times of a file and of its directory, and the size of the
// file. They change when the file, or its shaders next to it, are written.
std::array<qint64, 3> fileStamp(const QString &file)
{
    const QFileInfo info(file);
    const QFileInfo dir(info.absolutePath());
    return { info.lastModified().toMSecsSinceEpoch(), info.size(),
             dir.lastModified().toMSecsSinceEpoch() };
}

} // namespace

QCanvas2DContext::QCanvas2DContext(QCanvas2DItem *canvas)
    : QObject(canvas)
    , m_canvas(canvas)
    , m_buffer(new QCanvas2DCommandBuffer)
{
    QJSEngine::setObjectOwnership(this, QJSEngine::CppOwnership);
    m_customBrushes.setMaxCost(32);
    reset();
}

QCanvas2DContext::~QCanvas2DContext()
{
    delete m_buffer;
}

bool QCanvas2DContext::isContextName(QStringView name)
{
    return name.compare("2d"_L1, Qt::CaseInsensitive) == 0;
}

void QCanvas2DContext::flush()
{
    // Each paint starts with the default state
    reset();
    m_canvas->setCcb(m_buffer);
}

void QCanvas2DContext::throwError(QJSValue::ErrorType type, const QString &message) const
{
    if (QJSEngine *engine = qjsEngine(m_canvas))
        engine->throwError(type, message);
}

// ******************** Path methods ********************

/*!
  \qmlmethod void Canvas2DContext::closePath()
   Closes the current subpath by drawing a line to the beginning of the subpath.

   Unlike in the HTML canvas, this doesn't start a new subpath, and the current
   point stays at the last point of the subpath. Drawing after this without
   moveTo(), for example with lineTo(), adds the points to the closed subpath.
   Call moveTo() to start a new subpath. The same applies after rect(),
   roundRect(), ellipse() and circle(), which close their subpath.

   \sa {http://www.w3.org/TR/2dcontext/#dom-context-2d-closepath}{W3C 2d context standard for closePath}
  */
void QCanvas2DContext::closePath()
{
    m_buffer->closePath();
}

/*!
  \qmlmethod void Canvas2DContext::moveTo(real x, real y)

   Creates a new subpath with a point at (\a x, \a y).
 */
void QCanvas2DContext::moveTo(qreal x, qreal y)
{
    if (isFinite(x, y))
        m_buffer->moveTo(x, y);
}

/*!
    \qmlmethod void Canvas2DContext::lineTo(real x, real y)

    Draws a line from the current position to the point at (\a x, \a y).
    \table
    \row
    \li \inlineimage canvas2d-line.webp
    \li
    \code
    ctx.beginPath();
    ctx.moveTo(20, 20);
    ctx.lineTo(140, 180);
    ctx.lineTo(180, 120);
    ctx.stroke();
    \endcode
    \endtable
*/
void QCanvas2DContext::lineTo(qreal x, qreal y)
{
    if (isFinite(x, y))
        m_buffer->lineTo(x, y);
}

/*!
  \qmlmethod void Canvas2DContext::bezierCurveTo(real cp1x, real cp1y, real cp2x, real cp2y, real x, real y)

    Adds a cubic bezier segment from last point in the path via two
    control points (\a cp1x, \a cp1y and \a cp2x, \a cp2y) to the specified point (\a x, \a y).
    \table
    \row
    \li \inlineimage canvas2d-beziercurve.webp
    \li
    \code
    ctx.beginPath();
    ctx.moveTo(20, 20);
    ctx.bezierCurveTo(150, 50, 50, 250, 180, 120);
    ctx.stroke();
    \endcode
    \endtable

  \sa {http://www.w3.org/TR/2dcontext/#dom-context-2d-beziercurveto}{W3C 2d context standard for bezierCurveTo}
  */
void QCanvas2DContext::bezierCurveTo(qreal cp1x, qreal cp1y, qreal cp2x, qreal cp2y,
                                     qreal x, qreal y)
{
    if (isFinite(cp1x, cp1y, cp2x, cp2y, x, y))
        m_buffer->bezierCurveTo(cp1x, cp1y, cp2x, cp2y, x, y);
}

/*!
    \qmlmethod void Canvas2DContext::quadraticCurveTo(real cpx, real cpy, real x, real y)

    Adds a quadratic bezier segment from last point in the path via
    a control point (\a cpx, \a cpy) to the specified point (\a x, \a y).
    \table
    \row
    \li \inlineimage canvas2d-quadraticcurve.webp
    \li
    \code
    ctx.beginPath();
    ctx.moveTo(20, 20);
    ctx.quadraticCurveTo(150, 50, 180, 180);
    ctx.quadraticCurveTo(20, 220, 20, 20);
    ctx.fill();
    ctx.stroke();
    \endcode
    \endtable

    \sa {http://www.w3.org/TR/2dcontext/#dom-context-2d-quadraticcurveto}{W3C 2d context standard for quadraticCurveTo}
 */
void QCanvas2DContext::quadraticCurveTo(qreal cpx, qreal cpy, qreal x, qreal y)
{
    if (isFinite(cpx, cpy, x, y))
        m_buffer->quadraticCurveTo(cpx, cpy, x, y);
}

/*!
    \qmlmethod void Canvas2DContext::arcTo(real x1, real y1, real x2,
        real y2, real radius)

    Adds an arc segment at the corner defined by the last path point,
    and two specified points (\a x1, \a y1 and \a x2, \a y2) with \a radius.
    The arc is automatically connected to the path's latest point with
    a straight line if necessary.
    \table
    \row
    \li \inlineimage canvas2d-arcto.webp
    \li
    \code
    ctx.beginPath();
    ctx.moveTo(20, 20);
    ctx.arcTo(240, 20, 20, 220, 50);
    ctx.arcTo(20, 220, 20, 20, 30);
    ctx.stroke();
    \endcode
    \endtable

    \sa arc, {http://www.w3.org/TR/2dcontext/#dom-context-2d-arcto}{W3C's 2D
    Context Standard for arcTo()}
*/
void QCanvas2DContext::arcTo(qreal x1, qreal y1, qreal x2, qreal y2, qreal radius)
{
    if (radius < 0)
        throwError(QJSValue::RangeError, u"arcTo(): Negative radius"_s);
    else if (isFinite(x1, y1, x2, y2, radius))
        m_buffer->arcTo(x1, y1, x2, y2, radius);
}

/*!
    \qmlmethod void Canvas2DContext::arc(real x, real y, real radius,
        real startAngle, real endAngle, bool anticlockwise)

    Creates a new circle arc shaped sub-path. The arc center is at \a x, \a y,
    with \a radius, and the arc is drawn from angle \a startAngle to \a endAngle.
    The default curve direction is clockwise. To change direction to the opposite,
    set \a anticlockwise to true.
    Angles are specified in radians.
    \table
    \row
    \li \inlineimage canvas2d-arc.webp
    \li
    \code
    ctx.beginPath();
    ctx.moveTo(100, 100);
    ctx.arc(100, 100, 80, 0, 1.5 * Math.PI);
    ctx.closePath();
    ctx.fill();
    ctx.stroke();
    \endcode
    \endtable

    \note While HTML canvas 2D context uses arc() for painting circles, with
    Canvas2D it is recommended to use \l circle() or \l ellipse() for those.

    \sa arcTo, {http://www.w3.org/TR/2dcontext/#dom-context-2d-arc}{W3C's 2D
    Context Standard for arc()}
*/
void QCanvas2DContext::arc(qreal x, qreal y, qreal radius, qreal startAngle, qreal endAngle,
                           bool anticlockwise)
{
    if (radius < 0)
        throwError(QJSValue::RangeError, u"arc(): Negative radius"_s);
    else if (isFinite(x, y, radius, startAngle, endAngle))
        m_buffer->arc(x, y, radius, startAngle, endAngle, anticlockwise);
}

/*!
    \qmlmethod void Canvas2DContext::rect(real x, real y, real width, real height)

    Creates a new rectangle shaped sub-path in position \a x, \a y with
    size \a width, \a height.
    \table
    \row
    \li \inlineimage canvas2d-rect.webp
    \li
    \code
    ctx.beginPath();
    ctx.rect(20, 20, 160, 160);
    ctx.fill();
    ctx.stroke();
    \endcode
    \endtable
 */
void QCanvas2DContext::rect(qreal x, qreal y, qreal width, qreal height)
{
    if (isFinite(x, y, width, height))
        m_buffer->rect(x, y, width, height);
}

/*!
    \qmlmethod void Canvas2DContext::roundRect(real x, real y, real width, real height, real radius)

    Creates a new rounded rectangle shaped sub-path in position \a x, \a y with
    size \a width, \a height. Corners rounding will be \a radius.
    \table
    \row
    \li \inlineimage canvas2d-roundrect.webp
    \li
    \code
    ctx.beginPath();
    ctx.roundRect(20, 20, 160, 160, 30);
    ctx.fill();
    ctx.stroke();
    \endcode
    \endtable
 */

/*!
    \qmlmethod void Canvas2DContext::roundRect(real x, real y, real width, real height,
                   real radiusTopLeft, real radiusTopRight,
                   real radiusBottomRight, real radiusBottomLeft)

    Creates a new rounded rectangle shaped sub-path in position \a x, \a y with
    size \a width, \a height. Corners rounding can be varying per-corner, with
    \a radiusTopLeft, \a radiusTopRight, \a radiusBottomRight, \a radiusBottomLeft.
    \table
    \row
    \li \inlineimage canvas2d-roundrect2.webp
    \li
    \code
    ctx.beginPath();
    ctx.roundRect(20, 20, 160, 160,
                  0, 40, 20, 80);
    ctx.fill();
    ctx.stroke();
    \endcode
    \endtable
*/
void QCanvas2DContext::roundRect(qreal x, qreal y, qreal width, qreal height, qreal radius)
{
    roundRect(x, y, width, height, radius, radius, radius, radius);
}

void QCanvas2DContext::roundRect(qreal x, qreal y, qreal width, qreal height,
                                 qreal radiusTopLeft, qreal radiusTopRight,
                                 qreal radiusBottomRight, qreal radiusBottomLeft)
{
    if (isFinite(x, y, width, height,
                 radiusTopLeft, radiusTopRight, radiusBottomRight, radiusBottomLeft)) {
        m_buffer->roundRect(x, y, width, height,
                            radiusTopLeft, radiusTopRight, radiusBottomRight, radiusBottomLeft);
    }
}

/*!
    \qmlmethod void Canvas2DContext::ellipse(real centerX, real centerY, real radiusX, real radiusY)

    Creates a new ellipse shaped sub-path centered at ( \a centerX, \a centerY) with \a radiusX and \a radiusY.
    \table
    \row
    \li \inlineimage canvas2d-ellipse.webp
    \li
    \code
    ctx.beginPath();
    ctx.ellipse(100, 100, 80, 60);
    ctx.fill();
    ctx.stroke();
    \endcode
    \endtable
*/
void QCanvas2DContext::ellipse(qreal centerX, qreal centerY, qreal radiusX, qreal radiusY)
{
    if (isFinite(centerX, centerY, radiusX, radiusY))
        m_buffer->ellipse(centerX, centerY, radiusX, radiusY);
}

/*!
    \qmlmethod void Canvas2DContext::ellipseRect(real x, real y, real width, real height)

    Creates a new ellipse shaped sub-path into rect \a x, \a y, \a width, \a height.
    This ellipse will cover the rect area.
    \table
    \row
    \li \inlineimage canvas2d-ellipse2.webp
    \li
    \code
    ctx.fillRect(40, 20, 120, 160);
    ctx.beginPath();
    ctx.ellipseRect(40, 20, 120, 160);
    ctx.stroke();
    \endcode
    \endtable

    \note This method matches to \l QtQuick::Context2D::ellipse()
*/
void QCanvas2DContext::ellipseRect(qreal x, qreal y, qreal width, qreal height)
{
    if (isFinite(x, y, width, height))
        m_buffer->ellipseRect(x, y, width, height);
}

/*!
    \qmlmethod void Canvas2DContext::circle(real centerX, real centerY, real radius)

    Creates a new circle shaped sub-path centered at ( \a centerX, \a centerY) with \a radius.
    \table
    \row
    \li \inlineimage canvas2d-circle.webp
    \li
    \code
    ctx.beginPath();
    ctx.circle(100, 100, 80);
    ctx.fill();
    ctx.stroke();
    \endcode
    \endtable

    \note Compared to \l arc(), this method does not add a straight line from
    the last point in the subpath to the start point of the circle.
*/
void QCanvas2DContext::circle(qreal centerX, qreal centerY, qreal radius)
{
    if (isFinite(centerX, centerY, radius))
        m_buffer->circle(centerX, centerY, radius);
}

/*!
    \qmlmethod void Canvas2DContext::beginSolidSubPath()

    Start a solid subpath. This is equivalent to
    \c setPathWinding("counterclockwise")
    \sa beginHoleSubPath()
*/
void QCanvas2DContext::beginSolidSubPath()
{
    m_buffer->beginSolidSubPath();
}

/*!
    \qmlmethod void Canvas2DContext::beginHoleSubPath()

    Start a hole subpath. This is equivalent to
    \c setPathWinding("clockwise")
    \table
    \row
    \li \inlineimage canvas2d-beginhole.webp
    \li
    \code
    ctx.beginPath();
    ctx.circle(100, 100, 80);
    ctx.beginHoleSubPath();
    ctx.rect(60, 60, 80, 80);
    ctx.beginSolidSubPath();
    ctx.circle(100, 100, 20);
    ctx.fill();
    ctx.stroke();
    \endcode
    \endtable

    \sa beginSolidSubPath()
*/
void QCanvas2DContext::beginHoleSubPath()
{
    m_buffer->beginHoleSubPath();
}

/*!
    \qmlmethod void Canvas2DContext::addPath(path2d path, transform2d transform)

    Adds \a path into the current path, optionally using \a transform to
    alter the path points. When \a transform is not provided (or it is
    identity matrix), this operation is very fast as it reuses the path data.
    \table
    \row
    \li \inlineimage canvas2d-addpath.webp
    \li
    \code
    // myPath is path2d property
    if (myPath.isEmpty())
        myPath.circle(60, 60, 40);
    ctx.beginPath();
    ctx.addPath(myPath);
    let t = ctx.createTransform2D();
    t.translate(80, 80);
    ctx.addPath(myPath, t);
    ctx.fill();
    ctx.stroke();
    \endcode
    \endtable

    \note Perspective transforms are not supported for \a transform.
*/

/*!
    \qmlmethod void Canvas2DContext::addPath(path2d path, int start, int count, transform2d transform)

    Adds \a path into the current path, starting from the command at \a start
    and including \a count amount of commands. Optionally using \a transform to
    alter the path points.
    The range of \a start and \a count is checked, so that commands are not
    accessed more than the path has commands.
    In case the path shouldn't continue from the current path position, call
    first \l moveTo().
    \table
    \row
    \li \inlineimage canvas2d-addpath2.webp
    \li
    \code
    // myPath is QCanvasPath
    if (myPath.isEmpty()) {
        myPath.moveTo(20, 60);
        for (let i = 1; i < 160; i++) {
            myPath.lineTo(20 + i,
                60 + 20 * Math.sin(0.1 * i));
        }
    }
    ctx.stroke(myPath);
    ctx.beginPath();
    let t = ctx.createTransform2D();
    t.translate(0, 80);
    ctx.addPath(myPath, 20, 100, t);
    ctx.stroke();
    \endcode
    \endtable

    \note Perspective transforms are not supported for \a transform.
*/
void QCanvas2DContext::addPath(const QCanvasPath &path, const QTransform &transform)
{
    m_buffer->addPath(path, transform);
}

void QCanvas2DContext::addPath(const QCanvasPath &path, int start, int count,
                               const QTransform &transform)
{
    m_buffer->addPath(path, start, count, transform);
}

/*!
    \qmlmethod void Canvas2DContext::setPathWinding(string winding)

    Sets the \a winding of the sub-paths that follow in the current path to
    either "counterclockwise" (default) or "clockwise". "counterclockwise" draws
    solid subpaths while "clockwise" draws holes.

    The winding is a part of the path, not of the state that save() and
    restore() handle. Each path starts with "counterclockwise", so the winding
    does not carry over to the path that beginPath() starts.
    \table
    \row
    \li \inlineimage canvas2d-pathwinding.webp
    \li
    \code
    ctx.beginPath();
    ctx.roundRect(20, 20, 160, 160, 40);
    ctx.setPathWinding("clockwise");
    ctx.circle(140, 60, 20);
    ctx.rect(60, 120, 80, 30);
    ctx.fill();
    ctx.stroke();
    \endcode
    \endtable

    \sa beginHoleSubPath(), beginSolidSubPath()
*/
void QCanvas2DContext::setPathWinding(const QString &winding)
{
    if (const auto value = enumValue(pathWindings, winding))
        m_buffer->setPathWinding(*value);
    else
        throwError(QJSValue::TypeError, u"setPathWinding(): Unknown winding "_s + winding);
}

/*!
    \qmlproperty Canvas2D Canvas2DContext::canvas
     Holds the canvas item that the context paints on.

     This property is read only.
*/

// ******************** State handling ********************

/*!
    \qmlmethod void Canvas2DContext::restore()

    Pops and restores the current render state.
    So previously saved state will be restored.
    If save() has not been called and the state stack
    is empty, calling this does nothing.

    \sa save()
*/
void QCanvas2DContext::restore()
{
    popState();
}

/*!
    \qmlmethod void Canvas2DContext::reset()

    Resets the current painter state to default values.

    \note This method differs from the HTML canvas 2D context reset() method
    so that it doesn't visually clear the canvas buffers.
    \table
    \row
    \li \inlineimage canvas2d-reset.webp
    \li
    \code
    // Adjust the paint state
    ctx.strokeStyle = "#00414A";
    ctx.fillStyle = "#2CDE85";
    ctx.lineWidth = 10;
    ctx.translate(100, 65);
    ctx.rotate(-0.4);
    ctx.translate(-100, -65);
    ctx.beginPath();
    ctx.roundRect(20, 40, 160, 50, 20);
    ctx.fill();
    ctx.stroke();
    // Reset to default paint state
    ctx.reset();
    ctx.fillRect(20, 140, 60, 40);
    ctx.strokeRect(120, 140, 60, 40);
    \endcode
    \endtable

    \sa save(), restore()
*/
void QCanvas2DContext::reset()
{
    m_stateStack.clear();
    m_stateStack.push(State());
    popState();
    m_buffer->reset();
}

/*!
    \qmlmethod void Canvas2DContext::save()

    Pushes and saves the current render state into a state stack.
    A matching \l restore() must be used to restore the state.

    \note The current path is NOT part of the drawing state. The path can be reset by
    invoking the beginPath() method.
    \table
    \row
    \li \inlineimage canvas2d-save.webp
    \li
    \code
    ctx.strokeRect(20, 20, 160, 40);
    // Save and adjust the paint state
    ctx.save();
    ctx.strokeStyle = "black";
    ctx.lineWidth = 3;
    ctx.rotate(0.1);
    ctx.strokeRect(20, 80, 180, 20);
    // Restore the saved paint state
    ctx.restore();
    ctx.strokeRect(20, 140, 160, 40);
    \endcode
    \endtable

    \sa restore()
*/
void QCanvas2DContext::save()
{
    m_stateStack.push(m_state);
    m_buffer->save();
}

void QCanvas2DContext::popState()
{
    if (m_stateStack.isEmpty())
        return;

    const State s = m_stateStack.pop();
    QCanvas2DCommandBuffer *b = m_buffer;

    if (s.globalAlpha != m_state.globalAlpha)
        b->setGlobalAlpha(s.globalAlpha);
    if (s.globalBrightness != m_state.globalBrightness)
        b->setGlobalBrightness(s.globalBrightness);
    if (s.globalContrast != m_state.globalContrast)
        b->setGlobalContrast(s.globalContrast);
    if (s.globalSaturation != m_state.globalSaturation)
        b->setGlobalSaturation(s.globalSaturation);
    if (s.globalCompositeOperation != m_state.globalCompositeOperation)
        b->setGlobalCompositeOperation(s.globalCompositeOperation);

    // The images of patterns and custom brush textures are resolved in the
    // renderer, so such brushes compare equal here also with other images
    auto styleChanged = [](const QCanvasBrush &newStyle, const QCanvasBrush &oldStyle) {
        const auto type = newStyle.type();
        if (type == QCanvasBrush::BrushType::Invalid)
            return false;
        return newStyle != oldStyle || type == QCanvasBrush::BrushType::Custom
                || type == QCanvasBrush::BrushType::ImagePattern;
    };
    if (styleChanged(s.fillStyle, m_state.fillStyle))
        b->setFillStyle(s.fillStyle);
    if (styleChanged(s.strokeStyle, m_state.strokeStyle))
        b->setStrokeStyle(s.strokeStyle);
    // The color is invalid when a brush is in use
    if (s.fillColor.isValid() && s.fillColor != m_state.fillColor)
        b->setFillColor(s.fillColor);
    if (s.strokeColor.isValid() && s.strokeColor != m_state.strokeColor)
        b->setStrokeColor(s.strokeColor);

    if (s.lineWidth != m_state.lineWidth)
        b->setLineWidth(s.lineWidth);
    if (s.antialias != m_state.antialias)
        b->setAntialias(s.antialias);
    if (s.textAntialias != m_state.textAntialias)
        b->setTextAntialias(s.textAntialias);
    if (s.textLineHeight != m_state.textLineHeight)
        b->setTextLineHeight(s.textLineHeight);
    if (s.textBaseline != m_state.textBaseline)
        b->setTextBaseline(s.textBaseline);
    if (s.textWrapMode != m_state.textWrapMode)
        b->setTextWrapMode(s.textWrapMode);
    if (s.textDirection != m_state.textDirection)
        b->setTextDirection(s.textDirection);
    if (s.lineCap != m_state.lineCap)
        b->setLineCap(s.lineCap);
    if (s.lineJoin != m_state.lineJoin)
        b->setLineJoin(s.lineJoin);
    if (s.highQualityStroking != m_state.highQualityStroking)
        b->setHighQualityStroking(s.highQualityStroking);
    if (s.windingEnforce != m_state.windingEnforce)
        b->setWindingEnforce(s.windingEnforce);
    if (s.miterLimit != m_state.miterLimit)
        b->setMiterLimit(s.miterLimit);
    if (s.lineDash != m_state.lineDash)
        b->setLineDash(s.lineDash);
    if (s.lineDashOffset != m_state.lineDashOffset)
        b->setLineDashOffset(s.lineDashOffset);

    m_state = s;
    b->restore();
}

// ******************** Transformations ********************

/*!
    \qmlmethod void Canvas2DContext::rotate(real angle)

    Rotates the current coordinate system clockwise by \a angle.

    The angle is specified in radians.
    \table
    \row
    \li \inlineimage canvas2d-rotate.webp
    \li
    \code
    ctx.translate(100, 100);
    ctx.rotate(Math.PI / 4);
    ctx.translate(-100, -100);
    ctx.beginPath();
    ctx.roundRect(20, 70, 160, 60, 10);
    ctx.fill();
    ctx.stroke();
    ctx.fillStyle = "black";
    ctx.fillText("Cute!", 100, 100);
    \endcode
    \endtable
*/
void QCanvas2DContext::rotate(qreal angle)
{
    if (!isFinite(angle))
        return;
    m_state.transform.rotateRadians(angle);
    m_buffer->rotate(angle);
}

/*!
    \qmlmethod void Canvas2DContext::scale(real scale)

    Scales the current coordinate system by \a scale. Both x and y coordinates
    are scaled evenly.
    \table
    \row
    \li \inlineimage canvas2d-scale.webp
    \li
    \code
    for (let i = 0; i < 20; i++) {
        ctx.beginPath();
        ctx.roundRect(20, 20, 160, 160, 10);
        ctx.stroke();
        ctx.translate(100, 100);
        ctx.scale(0.8);
        ctx.translate(-100, -100);
    }
    \endcode
    \endtable
*/

/*!
    \qmlmethod void Canvas2DContext::scale(real sx, real sy)

    Increases or decreases the size of each unit in the canvas grid by multiplying the
    scale factors to the current tranform matrix. \a sx is the scale factor in the
    horizontal direction and \a sy is the scale factor in the vertical direction.

    The following code doubles the horizontal size of an object drawn on the canvas and halves its
    vertical size:

    \code
    ctx.scale(2.0, 0.5);
    \endcode
*/
void QCanvas2DContext::scale(qreal sx, qreal sy)
{
    if (!isFinite(sx, sy))
        return;
    m_state.transform.scale(sx, sy);
    m_buffer->scale(sx, sy);
}

/*!
    \qmlmethod void Canvas2DContext::skew(real angleX, real angleY)

    Skews (shears) the current coordinate system along X axis by \a angleX
    and along Y axis by \a angleY. The default value of \a angleY is \c 0 when
    only a single parameter is provided. Angles are specified in radians.
    \table
    \row
    \li \inlineimage canvas2d-skew.webp
    \li
    \code
    ctx.translate(100, 100);
    ctx.skew(-0.6);
    ctx.translate(-100, -100);
    ctx.beginPath();
    ctx.roundRect(40, 70, 120, 60, 10);
    ctx.fill();
    ctx.stroke();
    ctx.fillStyle = "black";
    ctx.fillText("Cute!", 100, 100);
    \endcode
    \endtable
*/
void QCanvas2DContext::skew(qreal angleX, qreal angleY)
{
    if (!isFinite(angleX, angleY))
        return;
    m_state.transform.shear(angleX, angleY);
    m_buffer->shear(angleX, angleY);
}

/*!
    \qmlmethod void Canvas2DContext::translate(real x, real y)

    Translates the current coordinate system by \a x and \a y.
    \table
    \row
    \li \inlineimage canvas2d-translate.webp
    \li
    \code
    function paintRect() {
        ctx.beginPath();
        ctx.roundRect(20, 20, 160, 60, 10);
        ctx.fill();
        ctx.stroke();
    };
    paintRect();
    ctx.translate(0, 100);
    paintRect();
    \endcode
    \endtable
*/
void QCanvas2DContext::translate(qreal x, qreal y)
{
    if (!isFinite(x, y))
        return;
    m_state.transform.translate(x, y);
    m_buffer->translate(x, y);
}

/*!
    \qmlmethod void Canvas2DContext::transform(transform2d transform)

    Multiplies the current coordinate system by specified \a transform.
    \table
    \row
    \li \inlineimage canvas2d-transform2.webp
    \li
    \code
    let t = ctx.createTransform2D();
    t.translate(100, 100);
    t.rotate(36);
    t.translate(-100, -100);
    for (let i = 0; i < 10; i++) {
        ctx.transform(t);
        ctx.beginPath();
        ctx.roundRect(80, 15, 40, 20, 10);
        ctx.fill();
        ctx.stroke();
    }
    \endcode
    \endtable

    \note Perspective transforms are not supported. Only the affine part of
    \a transform is used.
*/

/*!
    \qmlmethod void Canvas2DContext::transform(real a, real b, real c, real d, real e, real f)

    Multiplies the current coordinate system by the specified transform
    (\a a, \a b, \a c, \a d, \a e, \a f).

    This method is similar to setTransform(), but instead of replacing
    the old transform matrix, this method applies the given transform matrix
    to the current matrix by multiplying to it.

    \sa setTransform()
*/
void QCanvas2DContext::transform(const QTransform &transform)
{
    if (const auto t = toAffine(transform)) {
        m_state.transform = *t * m_state.transform;
        m_buffer->transform(*t);
    }
}

void QCanvas2DContext::transform(qreal a, qreal b, qreal c, qreal d, qreal e, qreal f)
{
    transform(QTransform(a, b, c, d, e, f));
}

/*!
    \qmlmethod void Canvas2DContext::setTransform(transform2d transform)

    Resets the current transform and uses \a transform instead.
    \table
    \row
    \li \inlineimage canvas2d-transform.webp
    \li
    \code
    ctx.beginPath();
    ctx.roundRect(80, 20, 40, 40, 10);
    ctx.fill();
    ctx.stroke();
    let t = ctx.createTransform2D();
    t.translate(100, 20);
    t.rotate(45);
    t.scale(2.0, 2.0);
    ctx.setTransform(t);
    ctx.beginPath();
    ctx.roundRect(20, 20, 40, 40, 10);
    ctx.fill();
    ctx.stroke();
    \endcode
    \endtable

    \note Perspective transforms are not supported. Only the affine part of
    \a transform is used. To show the painting in a perspective, transform
    the Canvas2D item instead.

    \sa getTransform()
*/

/*!
    \qmlmethod void Canvas2DContext::setTransform(real a, real b, real c, real d, real e, real f)

    Changes the transformation matrix to the matrix given by the arguments as described below.

    Modifying the transformation matrix directly enables you to perform scaling,
    rotating, and translating transformations in a single step.

    Each point on the canvas is multiplied by the matrix before anything is
    drawn. The \l{http://www.w3.org/TR/2dcontext/#transformations}{HTML Canvas 2D Context specification}
    defines the transformation matrix where:
    \list
    \li \a{a} is the scale factor in the horizontal (x) direction
    \li \a{c} is the skew factor in the x direction
    \li \a{e} is the translation in the x direction
    \li \a{b} is the skew factor in the y (vertical) direction
    \li \a{d} is the scale factor in the y direction
    \li \a{f} is the translation in the y direction
    \li the last row remains constant
    \endlist

    The scale factors and skew factors are multiples; \a{e} and \a{f} are
    coordinate space units, just like the units in the translate(x,y)
    method.

    \sa transform()
*/
void QCanvas2DContext::setTransform(const QTransform &transform)
{
    if (const auto t = toAffine(transform)) {
        m_state.transform = *t;
        m_buffer->setTransform(*t);
    }
}

void QCanvas2DContext::setTransform(qreal a, qreal b, qreal c, qreal d, qreal e, qreal f)
{
    setTransform(QTransform(a, b, c, d, e, f));
}

/*!
    \qmlmethod transform2d Canvas2DContext::getTransform()

    Returns the current transformation matrix.

    \sa setTransform()
*/

/*!
    \qmlmethod void Canvas2DContext::resetTransform()

    Reset the transformation matrix to the default value (equivalent to calling
    setTransform(\c 1, \c 0, \c 0, \c 1, \c 0, \c 0)).

    \sa transform(), setTransform(), reset()
*/

// ******************** Compositing and color effects ********************

/*!
    \qmlproperty real Canvas2DContext::globalAlpha

    Holds the current alpha (transparency) value applied to rendering
    operations. This alpha value is
    applied to all rendered shapes. Already transparent paths will get
    proportionally more transparent as well.
    Alpha should be between 0.0 (fully transparent) and 1.0 (fully opaque).
    By default alpha is \c 1.0.
    \table
    \row
    \li \inlineimage canvas2d-globalalpha.webp
    \li
    \code
    ctx.fillStyle = "#d9f720";
    for (let i = 0; i < 4; i++) {
        let x = 100 * (i % 2);
        let y = 100 * Math.floor(i / 2);
        ctx.globalAlpha = 1.0 - i * 0.3;
        ctx.fillRect(x, y, 100, 100);
        ctx.drawImage("qt_logo2.png", x, y, 100, 100);
    }
    \endcode
    \endtable
*/
void QCanvas2DContext::setGlobalAlpha(qreal alpha)
{
    if (alpha >= 0 && alpha <= 1 && update(m_state.globalAlpha, alpha))
        m_buffer->setGlobalAlpha(alpha);
}

/*!
    \qmlproperty real Canvas2DContext::globalBrightness

    Holds the current brightness value applied to rendering
    operations. This brightess is
    applied to all rendered shapes. A value of 0 will cause painting
    to be completely black. Value can also be bigger than 1.0, to
    increase the brightness.
    By default, brightness is \c 1.0.
    \table
    \row
    \li \inlineimage canvas2d-globalbrightness.webp
    \li
    \code
    ctx.fillStyle = "#d9f720";
    for (let i = 0; i < 4; i++) {
        let x = 100 * (i % 2);
        let y = 100 * Math.floor(i / 2);
        ctx.globalBrightness = 1.5 - i * 0.45;
        ctx.fillRect(x, y, 100, 100);
        ctx.drawImage("qt_logo2.png", x, y, 100, 100);
    }
    \endcode
    \endtable
*/
void QCanvas2DContext::setGlobalBrightness(qreal brightness)
{
    if (brightness >= 0 && isFinite(brightness) && update(m_state.globalBrightness, brightness))
        m_buffer->setGlobalBrightness(brightness);
}

/*!
    \qmlproperty real Canvas2DContext::globalContrast

    Holds the current contrast value applied to rendering
    operations. This contrast is
    applied to all rendered shapes. A value of 0 will cause painting
    to be completely gray (0.5, 0.5, 0.5). Value can also be bigger
    than 1.0, to increase the contrast.
    By default, contrast is \c 1.0.
    \table
    \row
    \li \inlineimage canvas2d-globalcontrast.webp
    \li
    \code
    ctx.fillStyle = "#d9f720";
    for (let i = 0; i < 4; i++) {
        let x = 100 * (i % 2);
        let y = 100 * Math.floor(i / 2);
        ctx.globalContrast = 1.5 - i * 0.45;
        ctx.fillRect(x, y, 100, 100);
        ctx.drawImage("qt_logo2.png", x, y, 100, 100);
    }
    \endcode
    \endtable
*/
void QCanvas2DContext::setGlobalContrast(qreal contrast)
{
    if (contrast >= 0 && isFinite(contrast) && update(m_state.globalContrast, contrast))
        m_buffer->setGlobalContrast(contrast);
}

/*!
    \qmlproperty real Canvas2DContext::globalSaturation

    Holds the current saturation value applied to rendering
    operations. This saturations is
    applied to all rendered shapes. A value of 0 will disable saturation
    and cause painting to be completely grayscale. Value can also be bigger
    than 1.0, to increase the saturation.
    By default, saturation is \c 1.0.
    \table
    \row
    \li \inlineimage canvas2d-globalsaturation.webp
    \li
    \code
    ctx.fillStyle = "#d9f720";
    for (let i = 0; i < 4; i++) {
        let x = 100 * (i % 2);
        let y = 100 * Math.floor(i / 2);
        ctx.globalSaturation = 1.5 - i * 0.5;
        ctx.fillRect(x, y, 100, 100);
        ctx.drawImage("qt_logo2.png", x, y, 100, 100);
    }
    \endcode
    \endtable
*/
void QCanvas2DContext::setGlobalSaturation(qreal saturation)
{
    if (saturation >= 0 && isFinite(saturation) && update(m_state.globalSaturation, saturation))
        m_buffer->setGlobalSaturation(saturation);
}

/*!
    \qmlproperty string Canvas2DContext::globalCompositeOperation

    Holds the current composition operation. This mode is
    applied to all painting operations. Allowed operations are:

    \value "source-atop"
        A atop B. Display the source image wherever both images are opaque.
        Display the destination image wherever the destination image is opaque
        but the source image is transparent. Display transparency elsewhere.
    \value "source-over"
        (default) A over B. Display the source image wherever the source image is opaque.
        Display the destination image elsewhere.
    \value "destination-out"
        B out A. Display the destination image wherever the destination image
        is opaque and the source image is transparent. Display transparency
        elsewhere.

    \note To work properly, composite modes require enabling \c alphaBlending
    and using a transparent background for the canvas.

    \table
    \row
    \li \inlineimage canvas2d-globalcomposite.webp
    \li
    \code
    const modes = ["source-over", "source-atop", "destination-out"];
    for (let i = 0; i < modes.length; i++) {
        // First item - source-over mode
        ctx.globalCompositeOperation = "source-over";
        let y = 5 + i * 65;
        ctx.fillStyle = "#D9F720";
        ctx.fillRect(20, y, 140, 40);
        // Second item - Different modes
        ctx.globalCompositeOperation = modes[i];
        ctx.beginPath();
        ctx.ellipse(130, y + 30, 60, 25);
        ctx.strokeStyle = "#00414A";
        ctx.fillStyle = "#2CDE85";
        ctx.fill();
        ctx.stroke();
    }
    \endcode
    \endtable
*/
QString QCanvas2DContext::globalCompositeOperation() const
{
    return enumName(compositeOperations, m_state.globalCompositeOperation);
}

void QCanvas2DContext::setGlobalCompositeOperation(const QString &operation)
{
    const auto value = enumValue(compositeOperations, operation);
    if (value && update(m_state.globalCompositeOperation, *value))
        m_buffer->setGlobalCompositeOperation(*value);
}

// ******************** Colors and styles ********************

/*!
    \qmlproperty variant Canvas2DContext::fillStyle

    Holds the current style used for filling shapes.
    The default fill style is solid black ('#000000').
    The style can be either a string containing a CSS color, \l{colorvaluetypedocs}{QML color}, or a canvas brush object.
    Invalid values are ignored.
    This property accepts several color syntaxes:
    \list
    \li '#RRGGBB' - for example: '#00FFCC'
    \li '#AARRGGBB' - for example: '#8000FFCC'
    \li SVG color name - for example: 'black', 'green' or 'lightsteelblue'
    \li Qt.hsla(hue, saturation, lightness, alpha) - for example: Qt.hsla(0.3, 0.7, 1, 1.0)
    \li Qt.rgba(red, green, blue, alpha) - for example: Qt.rgba(0.3, 0.7, 1, 1.0)
    \endlist
    If \c fillStyle or \l strokeStyle is assigned many times in a loop, the Qt.rgba() syntax should be chosen, as it has the
    best performance, because it's already a valid QColor value and does not need to be parsed every time.

    \table
    \row
    \li \inlineimage canvas2d-fillstyle.webp
    \li
    \code
    ctx.fillStyle = "black";
    ctx.fillRect(20, 20, 160, 160);
    ctx.fillStyle = Qt.rgba(0, 0.25, 0.3, 1);
    ctx.fillRect(40, 40, 120, 120);
    ctx.fillStyle = "#2CDE85";
    ctx.fillRect(60, 60, 80, 80);
    \endcode
    \endtable

    \table
    \row
    \li \inlineimage canvas2d-fillstyle2.webp
    \li
    \code
    const g2 = ctx.createRadialGradient(140, 40, 0, 300);
    g2.addColorStop(0, Qt.rgba(0.2, 0.8, 0.6));
    g2.addColorStop(1, Qt.rgba(0, 0.25, 0.3, 1));
    ctx.fillStyle = g2;
    ctx.fillRect(20, 20, 160, 160);
    g2.setCenterPosition(100, 100);
    ctx.fillStyle = g2;
    ctx.fillRect(40, 40, 120, 120);
    \endcode
    \endtable

    \sa createLinearGradient()
    \sa createRadialGradient()
    \sa createConicalGradient()
    \sa createBoxGradient()
    \sa createBoxShadow()
    \sa createPattern()
    \sa createGridPattern()
    \sa createCustomBrush()
    \sa strokeStyle
 */
QVariant QCanvas2DContext::fillStyle() const
{
    return styleValue(m_state.fillColor, m_state.fillStyleValue);
}

void QCanvas2DContext::setFillStyle(const QVariant &style)
{
    QColor color;
    QCanvasBrush brush;
    if (!toStyle(style, &color, &brush))
        return;
    if (color.isValid()) {
        if (update(m_state.fillColor, color))
            m_buffer->setFillColor(color);
        m_state.fillStyleValue.clear();
    } else {
        // Brushes are always set, as their images can change
        m_state.fillColor = QColor();
        m_buffer->setFillStyle(brush);
        m_state.fillStyleValue = style;
    }
    m_state.fillStyle = brush;
}

/*!
    \qmlproperty string Canvas2DContext::fillRule

    Holds the current fill rule used for filling shapes.
    This value is applied to all fill() calls
    after the rule has been set. The default fill rule is \c "nonzero"

    The following fill rules are supported:

    \value "nonzero" (or "WindingFill")
        The path is filled using the non zero winding rule. With this rule,
        we determine whether a point is inside the shape by using the following method.
        Draw a horizontal line from the point to a location outside the shape. Determine
        whether the direction of the line at each intersection point is up or down.
        The winding number is determined by summing the direction of each intersection.
        If the number is non zero, the point is inside the shape. This fill mode can also
        in most cases be considered as the intersection of closed shapes. This mode is the default.

    \value "evenodd" (or "OddEvenFill")
        The path is filled using the odd even fill rule. With this rule, we determine
        whether a point is inside the shape by using the following method. Draw a horizontal
        line from the point to a location outside the shape, and count the number of
        intersections. If the number of intersections is an odd number, the point is
        inside the shape.

    \table
    \row
    \li \inlineimage canvas2d-fillrule.webp
    \li
    \code
    function paintStar() {
        ctx.beginPath();
        ctx.moveTo(120, 60);
        for (let i = 1; i < 6; ++i) {
            ctx.lineTo(60 + 60 * Math.cos(0.8 * i * Math.PI),
                60 + 60 * Math.sin(0.8 * i * Math.PI));
        }
        ctx.fill();
        ctx.stroke();
    };
    ctx.fillRule = "nonzero";
    paintStar();
    ctx.translate(75, 75);
    ctx.fillRule = "evenodd";
    paintStar();
    \endcode
    \endtable

    \sa fill()
*/
QString QCanvas2DContext::fillRule() const
{
    return enumName(fillRules, m_state.fillRule);
}

void QCanvas2DContext::setFillRule(const QString &rule)
{
    const auto value = enumValue(fillRules, rule);
    if (value && update(m_state.fillRule, *value))
        m_buffer->setFillRule(*value);
}

/*!
    \qmlproperty variant Canvas2DContext::strokeStyle
    Holds the current color or style to use for the lines around shapes,
    The style can be either a string containing a CSS color, \l{colorvaluetypedocs}{QML color}, or a canvas brush object.
    Invalid values are ignored.

    The default value is black ('#000000').

    \table
    \row
    \li \inlineimage canvas2d-strokestyle.webp
    \li
    \code
    ctx.strokeStyle = "black";
    ctx.strokeRect(20, 20, 160, 160);
    ctx.strokeStyle = Qt.rgba(0, 0.25, 0.3, 1);
    ctx.strokeRect(40, 40, 120, 120);
    ctx.strokeStyle = "#2CDE85";
    ctx.strokeRect(60, 60, 80, 80);
    \endcode
    \endtable

    \table
    \row
    \li \inlineimage canvas2d-strokestyle2.webp
    \li
    \code
    const g1 = ctx.createLinearGradient(180, 20, 20, 180);
    g1.addColorStop(0, Qt.rgba(0.2, 0.8, 0.6));
    g1.addColorStop(1, "black");
    ctx.strokeStyle = g1;
    ctx.strokeRect(20, 20, 160, 160);
    g1.addColorStop(1, "yellow");
    ctx.strokeStyle = g1;
    ctx.strokeRect(40, 40, 120, 120);
    \endcode
    \endtable

     \sa createLinearGradient()
     \sa createRadialGradient()
     \sa createConicalGradient()
     \sa createBoxGradient()
     \sa createBoxShadow()
     \sa createPattern()
     \sa createGridPattern()
     \sa createCustomBrush()
     \sa fillStyle
 */
QVariant QCanvas2DContext::strokeStyle() const
{
    return styleValue(m_state.strokeColor, m_state.strokeStyleValue);
}

void QCanvas2DContext::setStrokeStyle(const QVariant &style)
{
    QColor color;
    QCanvasBrush brush;
    if (!toStyle(style, &color, &brush))
        return;
    if (color.isValid()) {
        if (update(m_state.strokeColor, color))
            m_buffer->setStrokeColor(color);
        m_state.strokeStyleValue.clear();
    } else {
        m_state.strokeColor = QColor();
        m_buffer->setStrokeStyle(brush);
        m_state.strokeStyleValue = style;
    }
    m_state.strokeStyle = brush;
}

/*!
    \qmlmethod lineargradient2d Canvas2DContext::createLinearGradient(real x0, real y0, real x1, real y1)
    Returns a \l{lineargradient2d} object that represents a linear gradient that transitions the color along a line between
    the start point (\a x0, \a y0) and the end point (\a x1, \a y1).

    Gradients must have two or more color stops, representing color shifts positioned from 0 to 1 between
    the gradient's starting and end points.

    \table
    \row
    \li \inlineimage lineargradient-example.webp
    \li
    \code
    const lg = ctx.createLinearGradient(0, 0, 200, 200);
    lg.addColorStop(0.0, "#1a2a6c");
    lg.addColorStop(0.5, "#b21f1f");
    lg.addColorStop(1.0, "#fdbb2d");
    ctx.fillStyle = lg;
    ctx.fillRect(0, 0, 200, 200);
    \endcode
    \endtable

    \sa lineargradient2d::addColorStop()
    \sa createRadialGradient()
    \sa createConicalGradient()
    \sa createPattern()
    \sa fillStyle
    \sa strokeStyle
  */
QCanvasLinearGradient QCanvas2DContext::createLinearGradient(qreal x0, qreal y0,
                                                             qreal x1, qreal y1) const
{
    return QCanvasLinearGradient(x0, y0, x1, y1);
}

/*!
    \qmlmethod radialgradient2d Canvas2DContext::createRadialGradient(real x0, real y0, real r0, real x1, real y1, real r1)

    Returns a \l{radialgradient2d} object that represents a radial gradient that
    paints along the cone given by the start circle with origin (\a x0, \a y0)
    and radius \a r0, and the end circle with origin (\a x1, \a y1) and radius
    \a r1.

    With only 4 parameters, the parameters are used as (x, y, r0, r1), where
    the center position is the same for both inner and outer radius.

    \table
    \row
    \li \inlineimage radialgradient-example.webp
    \li
    \code
    const rg = ctx.createRadialGradient(100, 100, 0, 100);
    rg.addColorStop(0.0, "#fdbb2d");
    rg.addColorStop(0.6, "#b21f1f");
    rg.addColorStop(1.0, "#1a2a6c");
    ctx.fillStyle = rg;
    ctx.fillRect(0, 0, 200, 200);
    \endcode
    \endtable

    \table
    \row
    \li \inlineimage radialgradient-example2.webp
    \li
    \code
    const rg = ctx.createRadialGradient(50, 50, 0,
                                        100, 100, 90);
    rg.addColorStop(0.0, "black");
    rg.addColorStop(1.0, "white");
    ctx.fillStyle = rg;
    ctx.fillRect(0, 0, 200, 200);
    \endcode
    \endtable

    \sa radialgradient2d::addColorStop()
    \sa createLinearGradient()
    \sa createConicalGradient()
    \sa createPattern()
    \sa fillStyle
    \sa strokeStyle
  */
QCanvasRadialGradient QCanvas2DContext::createRadialGradient(qreal x, qreal y,
                                                             qreal r0, qreal r1) const
{
    return QCanvasRadialGradient(x, y, r0, r1);
}

QCanvasRadialGradient QCanvas2DContext::createRadialGradient(qreal x0, qreal y0, qreal r0,
                                                             qreal x1, qreal y1, qreal r1) const
{
    return QCanvasRadialGradient(x0, y0, r0, x1, y1, r1);
}

/*!
    \qmlmethod conicalgradient2d Canvas2DContext::createConicalGradient(real x, real y, real angle)

    Returns a \l{conicalgradient2d} object that represents a conical gradient that
    interpolates colors clockwise around a center point (\a x, \a y)
    with a start angle \a angle in units of radians.

    \table
    \row
    \li \inlineimage conicalgradient-example.webp
    \li
    \code
    const cg = ctx.createConicalGradient(100, 100, 1.75 * Math.PI);
    cg.addColorStop(0.0, "#fdbb2d");
    cg.addColorStop(0.5, "#1a2a6c");
    cg.addColorStop(1.0, "#fdbb2d");
    ctx.fillStyle = cg;
    ctx.beginPath();
    ctx.ellipseRect(20, 20, 160, 160);
    ctx.fill();
    \endcode
    \endtable

    \sa conicalgradient2d::addColorStop()
    \sa createLinearGradient()
    \sa createRadialGradient()
    \sa createPattern()
    \sa fillStyle
    \sa strokeStyle
*/
QCanvasConicalGradient QCanvas2DContext::createConicalGradient(qreal x, qreal y,
                                                               qreal angle) const
{
    return QCanvasConicalGradient(x, y, angle);
}

/*!
    \qmlmethod boxgradient2d Canvas2DContext::createBoxGradient(real x, real y, real width, real height, real feather, real radius)

    Returns a \l{boxgradient2d} object that represents a box gradient that
    covers the rectangle area (\a x, \a y, \a width, \a height) with feather
    (smoothing) \a feather and corner radius \a radius.

    \table
    \row
    \li \inlineimage boxgradient-example.webp
    \li
    \code
    const bg = ctx.createBoxGradient(20, 20, 160, 160, 20, 50);
    bg.addColorStop(0.0, "#1a2a6c");
    bg.addColorStop(0.2, "#fdbb2d");
    bg.addColorStop(1.0, "transparent");
    ctx.fillStyle = bg;
    ctx.fillRect(20, 20, 160, 160);
    \endcode
    \endtable

    \sa boxgradient2d::addColorStop()
    \sa fillStyle
    \sa strokeStyle
  */
QCanvasBoxGradient QCanvas2DContext::createBoxGradient(qreal x, qreal y, qreal width, qreal height,
                                                       qreal feather, qreal radius) const
{
    QCanvasBoxGradient gradient(x, y, width, height);
    gradient.setFeather(feather);
    gradient.setRadius(radius);
    return gradient;
}

/*!
    \qmlmethod boxshadow2d Canvas2DContext::createBoxShadow(real x, real y, real width, real height)

    Returns a \l{boxshadow2d} object that represents a box shadow
    that covers the rectangle area (\a x, \a y, \a width, \a height).

    \table
    \row
    \li \inlineimage canvas2d-shadowbox.webp
    \li
    \code
    let offsetX = -2;
    let offsetY = 4;
    let shadow = ctx.createBoxShadow(40 + offsetX,
                                     40 + offsetY,
                                     120, 120);
    shadow.setBlur(30);
    shadow.setColor("black");
    ctx.drawBoxShadow(shadow);
    ctx.beginPath();
    ctx.roundRect(40, 40, 120, 120, 30);
    ctx.fillStyle = "#2CDE85";
    ctx.fill();
    \endcode
    \endtable

    \sa drawBoxShadow()
*/

/*!
    \qmlmethod boxshadow2d Canvas2DContext::createBoxShadow(real x, real y, real width, real height,
                                                            real blur, string color, real radius)

    Returns a \l{boxshadow2d} object with color \a color that represents
    a box shadow that covers the rectangle area (\a x, \a y, \a width, \a height)
    with blur \a blur and corner radius \a radius.

    \sa drawBoxShadow()
*/

/*!
    \qmlmethod boxshadow2d Canvas2DContext::createBoxShadow(real x, real y, real width, real height,
                                                       real blur, string color,
                                                       real radiusTopLeft, real radiusTopRight,
                                                       real radiusBottomRight, real radiusBottomLeft)

    Returns a \l{boxshadow2d} object with color \a color that represents
    a box shadow that covers the rectangle area (\a x, \a y, \a width, \a height)
    with blur \a blur and corner radius (\a radiusTopLeft, \a radiusTopRight,
    \a radiusBottomRight, \a radiusBottomLeft).

    \sa drawBoxShadow()
*/
QCanvasBoxShadow QCanvas2DContext::createBoxShadow(qreal x, qreal y, qreal width, qreal height,
                                                   qreal blur, QColor color, qreal radius) const
{
    QCanvasBoxShadow shadow(x, y, width, height);
    shadow.setBlur(blur);
    shadow.setColor(color);
    shadow.setRadius(radius);
    return shadow;
}

QCanvasBoxShadow QCanvas2DContext::createBoxShadow(qreal x, qreal y, qreal width, qreal height,
                                                   qreal blur, QColor color,
                                                   qreal radiusTopLeft, qreal radiusTopRight,
                                                   qreal radiusBottomRight,
                                                   qreal radiusBottomLeft) const
{
    QCanvasBoxShadow shadow = createBoxShadow(x, y, width, height, blur, color);
    shadow.setTopLeftRadius(radiusTopLeft);
    shadow.setTopRightRadius(radiusTopRight);
    shadow.setBottomRightRadius(radiusBottomRight);
    shadow.setBottomLeftRadius(radiusBottomLeft);
    return shadow;
}

/*!
    \qmlmethod gridpattern2d Canvas2DContext::createGridPattern(real x, real y, real width, real height,
                                                       string lineColor, string backgroundColor,
                                                       real lineWidth, real feather, real angle)

    Returns a \l{gridpattern2d} object that covers the rectangle area (\a x, \a y, \a width, \a height).
    The grid uses \a lineColor for lines and \a backgroundColor for the background.
    The line width is \a lineWidth, line feather is \a feather and the rotation angle is \a angle in radians.

    \table
    \row
    \li \inlineimage gridpattern-example.webp
    \li
    \code
    const grid = ctx.createGridPattern(0, 0, 10, 10,
                        "#404040", "#202020");
    ctx.fillStyle = grid;
    ctx.fillRect(0, 0, 200, 200);
    \endcode
    \endtable
*/
QCanvasGridPattern QCanvas2DContext::createGridPattern(qreal x, qreal y, qreal width, qreal height,
                                                       QColor lineColor, QColor backgroundColor,
                                                       qreal lineWidth, qreal feather,
                                                       qreal angle) const
{
    QCanvasGridPattern grid(x, y, width, height);
    grid.setLineColor(lineColor);
    grid.setBackgroundColor(backgroundColor);
    grid.setLineWidth(lineWidth);
    grid.setFeather(feather);
    grid.setRotation(angle);
    return grid;
}

/*!
    \qmlmethod path2d Canvas2DContext::createPath2D()

    Returns a new path2d object. Calling this is equal to HTML canvas "new Path2D()" command.
    \sa fill(), stroke()
  */

/*!
    \qmlmethod path2d Canvas2DContext::createPath2D(path2d path)

    Returns a new path2d object, with the copy of \a path.
    Calling this is equal to HTML canvas "new Path2D(path)" command.
    \sa fill(), stroke()
  */

/*!
    \qmlmethod path2d Canvas2DContext::createPath2D(string svgPath)

    Returns a new path2d object, with the content of \a svgPath.
    Calling this is equal to HTML canvas "new Path2D(d)" command.
    \sa fill(), stroke()
  */
QCanvasPath QCanvas2DContext::createPath2D(const QString &svgPath,
                                           const QTransform &transform) const
{
    QCanvasPath path;
    path.addPath(svgPath, transform);
    return path;
}

/*!
    \qmlmethod transform2d Canvas2DContext::createTransform2D()

    Returns a new transform2d object, initialized to identity matrix.

    \sa getTransform()
  */

/*!
    \qmlmethod void Canvas2DContext::drawBoxShadow(boxshadow2d shadow)

    Draws a given box \a shadow. The shadow will be painted with
    position, size, color, blur etc. defined by \a shadow.
    Calling \l beginPath() before this method is not required.

    \table
    \row
    \li \inlineimage canvas2d-shadowbox.webp
    \li
    \code
    let offsetX = -2;
    let offsetY = 4;
    let shadow = ctx.createBoxShadow(40 + offsetX,
                                     40 + offsetY,
                                     120, 120,
                                     30, "black", 0);
    ctx.drawBoxShadow(shadow);
    ctx.beginPath();
    ctx.roundRect(40, 40, 120, 120, 30);
    ctx.fillStyle = "#2CDE85";
    ctx.fill();
    \endcode
    \endtable

    \sa createBoxShadow()
*/
void QCanvas2DContext::drawBoxShadow(const QCanvasBoxShadow &shadow)
{
    m_buffer->drawBoxShadow(shadow);
}

/*!
    \qmlmethod imagepattern2d Canvas2DContext::createPattern(Image image, string repetition, object options = {})
    Returns an \l{imagepattern2d} object that uses the given image and repeats in the
    direction(s) given by the repetition argument.

    The \a image parameter must be an Image item or an image url. If the
    image is not loaded yet, the returned pattern has no image.

    The allowed values for \a repetition are:

    \value "repeat"    both directions
    \value "repeat-x   horizontal only
    \value "repeat-y"  vertical only
    \value "no-repeat" neither

    If the repetition argument is empty or null, the value "repeat" is used.
    Other values throw a SyntaxError.

    Since Qt 6.13, the optional \a options object sets how the image is
    filtered:

    \value mipmaps    When \c true, mipmaps are generated for the image and
                      used when it is drawn smaller than its size. The
                      default is \c false.
    \value smoothing  When \c false, the nearest pixel of the image is used
                      instead of interpolating between the pixels. The
                      default is \c true.

    \code
    // A logo drawn at a fraction of its size, without jagged edges
    let logo = ctx.createPattern("logo.png", "no-repeat", { mipmaps: true });
    // Pixel art scaled up with sharp pixels
    let tiles = ctx.createPattern("tiles.png", "repeat", { smoothing: false });
    \endcode

    The options correspond to QCanvasPainter::ImageFlag::GenerateMipmaps and
    QCanvasPainter::ImageFlag::Nearest.

    \table
    \row
    \li \inlineimage imagepattern-example.webp
    \li
    \code
    let ip1 = ctx.createPattern("pattern2.png", "repeat");
    let ip2 = ctx.createPattern("pattern3.png", "repeat");
    ip1.setImageSize(64, 64);
    ip2.setImageSize(32, 32);
    ctx.beginPath();
    ctx.roundRect(20, 20, 160, 160, 40);
    ctx.fillStyle = ip1;
    ctx.strokeStyle = ip2;
    ctx.fill();
    ctx.lineWidth = 20;
    ctx.stroke();
    \endcode
    \endtable

    \sa strokeStyle
    \sa fillStyle
*/
QCanvasImagePattern QCanvas2DContext::createPattern(const QVariant &image,
                                                    const QString &repetition,
                                                    const QVariantMap &options)
{
    // "repeat" is the default, also for an empty string
    QCanvasPainter::ImageFlags flags;
    if (repetition.isEmpty() || repetition == "repeat"_L1) {
        flags |= QCanvasPainter::ImageFlag::Repeat;
    } else if (repetition == "repeat-x"_L1) {
        flags |= QCanvasPainter::ImageFlag::RepeatX;
    } else if (repetition == "repeat-y"_L1) {
        flags |= QCanvasPainter::ImageFlag::RepeatY;
    } else if (repetition != "no-repeat"_L1) {
        throwError(QJSValue::SyntaxError, u"createPattern(): Unknown repetition "_s + repetition);
        return {};
    }

    QCanvasImagePattern pattern;
    QString url;
    const auto loaded = pixmap(image, &url);
    const QImage texture = loaded ? loaded->image() : QImage();
    if (texture.isNull())
        return pattern;

    flags.setFlag(QCanvasPainter::ImageFlag::GenerateMipmaps,
                  options.value(u"mipmaps"_s).toBool());
    // Only an explicit false, not undefined
    const QVariant smoothing = options.value(u"smoothing"_s);
    flags.setFlag(QCanvasPainter::ImageFlag::Nearest,
                  smoothing.isValid() && !smoothing.isNull() && !smoothing.toBool());

    pattern.setImageSize(texture.size());
    m_canvas->addImagePattern(pattern, url, texture, flags);
    return pattern;
}

// ******************** Custom brushes ********************

/*!
    \qmlmethod custombrush2d Canvas2DContext::createCustomBrush(string brushFile)
    \since 6.13
    \preliminary

    Returns a \l{custombrush2d} object that fills and strokes with custom
    shaders.

    The \a brushFile is a brush file (\c{.qcb}) generated by
    \l qt_add_canvas_brush. It is a string or the url of a resource, such as
    \c{":/brushes/GlowBrush.qcb"}, or of a local file. Relative URLs are
    resolved relative to the QML file.

    The uniforms of a brush file get their default values.

    When stroking, the brush shaders can use the position along and across
    the stroke and its direction, such as \c qc_strokeDistance,
    \c qc_strokeAcross, and \c qc_strokeTangent. They follow the direction in
    which the path was drawn. See \l{Custom Brushes} for the shader inputs.

    Each brush has its own animation, which starts paused at zero. To
    continue an animation in the next paints, keep the brush, for example in
    a property, see \l{custombrush2d}.

    \table
    \row
    \li
    \code
    qt_add_canvas_brush(app WaveBrush
        FRAGMENT wave.frag
        PREFIX /brushes
    )
    \endcode
    \code
    const brush = ctx.createCustomBrush(":/brushes/WaveBrush.qcb");
    brush.setUniformValue("baseColor", "#2f6bff");
    ctx.fillStyle = brush;
    ctx.fillRect(20, 20, 160, 160);
    \endcode
    \endtable

    \sa fillStyle, strokeStyle, {Custom Brushes}
*/
// The cached brushes are not changed, so each one created starts with the
// default values, and its animation paused at zero
QCanvasCustomBrush QCanvas2DContext::createCustomBrush(const QString &brushFile)
{
    if (brushFile.isEmpty()) {
        throwError(QJSValue::TypeError, u"createCustomBrush(): No brush file"_s);
        return {};
    }

    QString file;
    if (const QCanvasCustomBrush *cached = m_customBrushes.object(brushFile)) {
        const auto failed = m_failedBrushStamps.constFind(brushFile);
        if (failed == m_failedBrushStamps.cend())
            return *cached;
        // Loading files that failed is tried again when they change
        file = brushFilePath(m_canvas, brushFile);
        if (file.isEmpty() || *failed == fileStamp(file))
            return *cached;
    } else {
        file = brushFilePath(m_canvas, brushFile);
    }

    QCanvasCustomBrush brush;
    m_failedBrushStamps.remove(brushFile);
    if (!file.isEmpty()) {
        brush = QCanvasCustomBrush(file);
        if (!brush.isValid()) {
            qmlWarning(m_canvas) << "createCustomBrush(): Failed to create a brush from" << brushFile;
            if (!file.startsWith(u':'))
                m_failedBrushStamps.insert(brushFile, fileStamp(file));
        }
    }
    // Also invalid ones, so that the warnings are not repeated in each paint
    m_customBrushes.insert(brushFile, new QCanvasCustomBrush(brush));
    return brush;
}

// ******************** Line styles ********************

/*!
    \qmlproperty string Canvas2DContext::lineCap
    Holds the current line cap style.
    The possible line cap styles are:

    \value "butt"
        (default) The end of each line has a flat edge perpendicular to the direction of the line.
    \value "round"
        A semi-circle with the diameter equal to the width of the
        line is added on to the end of the line.
    \value "square"
        A rectangle with the length of the line width and the
        width of half the line width, placed flat against the edge
        perpendicular to the direction of the line.

    \table
    \row
    \li \inlineimage canvas2d-linecap.webp
    \li
    \code
    let path = ctx.createPath2D();
    path.moveTo(40, 60);
    path.lineTo(160, 60);
    ctx.lineCap = "butt";
    ctx.stroke(path);
    ctx.lineCap = "square";
    ctx.translate(0, 40);
    ctx.stroke(path);
    ctx.lineCap = "round";
    ctx.translate(0, 40);
    ctx.stroke(path);
    \endcode
    \endtable
*/
QString QCanvas2DContext::lineCap() const
{
    return enumName(lineCaps, m_state.lineCap);
}

void QCanvas2DContext::setLineCap(const QString &cap)
{
    const auto value = enumValue(lineCaps, cap);
    if (value && update(m_state.lineCap, *value))
        m_buffer->setLineCap(*value);
}

/*!
    \qmlproperty string Canvas2DContext::lineJoin
    Holds the current line join style. A join exists at any point in a subpath
    shared by two consecutive lines. When a subpath is closed, then a join also
    exists at its first point (equivalent to its last point) connecting the
    first and last lines in the subpath.

    The possible line join styles are:

    \value "bevel"  The triangular notch between the two lines is filled.
    \value "round"  A circular arc between the two lines is filled.
    \value "miter"  (default) The outer edges of the lines are extended to meet at an angle,
                    and this area is filled.

    \table
    \row
    \li \inlineimage canvas2d-linejoin.webp
    \li
    \code
    let path = ctx.createPath2D();
    path.moveTo(40, 20);
    path.lineTo(100, 80);
    path.lineTo(160, 40);
    path.lineTo(160, 70);
    ctx.lineJoin = "miter";
    ctx.stroke(path);
    ctx.lineJoin = "bevel";
    ctx.translate(0, 50);
    ctx.stroke(path);
    ctx.lineJoin = "round";
    ctx.translate(0, 50);
    ctx.stroke(path);
    \endcode
    \endtable

    \sa miterLimit
*/
QString QCanvas2DContext::lineJoin() const
{
    return enumName(lineJoins, m_state.lineJoin);
}

void QCanvas2DContext::setLineJoin(const QString &join)
{
    const auto value = enumValue(lineJoins, join);
    if (value && update(m_state.lineJoin, *value))
        m_buffer->setLineJoin(*value);
}

/*!
    \qmlproperty real Canvas2DContext::lineWidth

    Holds the current line width. The default line width is
    \c 1.0. When antialiasing is enabled, the line widths
    under a single pixel automatically fade the opacity,
    creating a smooth output.
    \table
    \row
    \li \inlineimage canvas2d-linewidth.webp
    \li
    \code
    for (let i = 1; i < 10 ; i++) {
        let y = i * 20;
        ctx.lineWidth = 0.5 * i;
        ctx.beginPath();
        ctx.moveTo(20, y);
        ctx.bezierCurveTo(80, y + 20, 120,
                          y - 20, 180, y);
        ctx.stroke();
    }
    \endcode
    \endtable

    \sa stroke()
*/
void QCanvas2DContext::setLineWidth(qreal width)
{
    if (width > 0 && isFinite(width) && update(m_state.lineWidth, width))
        m_buffer->setLineWidth(width);
}

/*!
    \qmlproperty real Canvas2DContext::miterLimit

    Holds the current miter limit length. Miter limit controls when a sharp corner
    is beveled. When the corner length would become longer than this limit,
    a "bevel" \l lineJoin will be applied between the lines instead.
    This only has effect with the "miter" line join.
    The default limit is \c 10.0.
    \table
    \row
    \li \inlineimage canvas2d-miterlimit.webp
    \li
    \code
    let path = ctx.createPath2D();
    path.moveTo(20, 40);
    path.lineTo(30, 130);
    path.lineTo(40, 40);
    path.lineTo(55, 80);

    ctx.lineJoin = "miter";
    ctx.miterLimit = 20;
    ctx.stroke(path);

    ctx.miterLimit = 8;
    ctx.translate(65, 0);
    ctx.stroke(path);

    ctx.miterLimit = 2;
    ctx.translate(65, 0);
    ctx.stroke(path);
    \endcode
    \endtable

    \sa lineJoin
 */
void QCanvas2DContext::setMiterLimit(qreal limit)
{
    if (limit > 0 && isFinite(limit) && update(m_state.miterLimit, limit))
        m_buffer->setMiterLimit(limit);
}

/*!
    \qmlproperty real Canvas2DContext::antialias

    Holds the current antialias amount. More antialias means smoother
    painting. This only affects fill and stroke painting, not images
    or texts.
    The default value is \c 1.0 and the maximum value is \c 10.0.

    Antialiasing can be modified per-path so it can be set before each stroke/fill.
    \table
    \row
    \li \inlineimage canvas2d-antialias.webp
    \li
    \code
    ctx.lineWidth = 6;
    for (let i = 1; i < 10 ; i++) {
        let y = i * 20;
        ctx.antialias = i;
        ctx.beginPath();
        ctx.moveTo(20, y);
        ctx.bezierCurveTo(80, y + 20, 120,
                          y - 20, 180, y);
        ctx.stroke();
    }
    \endcode
    \endtable

    \sa textAntialias
*/
void QCanvas2DContext::setAntialias(qreal antialias)
{
    if (antialias >= 0 && isFinite(antialias) && update(m_state.antialias, antialias))
        m_buffer->setAntialias(antialias);
}

/*!
    \qmlproperty real Canvas2DContext::textAntialias

    Holds the current text antialias amount. The value is a
    multiplier to normal antialiasing, meaning that \c 0.0 disables
    antialiasing and \c 2.0 doubles it. The default value \c is 1.0.

    \note Due to the text antialiasing technique used (SDF),
    the maximum antialiasing amount is quite limited and this
    affects less when the font size is small.
    \table
    \row
    \li \inlineimage canvas2d-textantialias.webp
    \li
    \code
    ctx.font = "22px 'Titillium Web'";
    ctx.textAntialias = 1.0;
    ctx.fillText("Antialiasing: 1.0", 100, 25);
    ctx.textAntialias = 2.0;
    ctx.fillText("Antialiasing: 2.0", 100, 75);
    ctx.textAntialias = 3.0;
    ctx.fillText("Antialiasing: 3.0", 100, 125);
    ctx.textAntialias = 4.0;
    ctx.fillText("Antialiasing: 4.0", 100, 175);
    \endcode
    \endtable
*/
void QCanvas2DContext::setTextAntialias(qreal antialias)
{
    if (antialias >= 0 && isFinite(antialias) && update(m_state.textAntialias, antialias))
        m_buffer->setTextAntialias(antialias);
}

/*!
    \qmlproperty real Canvas2DContext::textLineHeight

    Holds the current text line height adjustment amount
    in pixels. The default line height is \c 0.
    \table
    \row
    \li \inlineimage canvas2d-textlineheight.webp
    \li
    \code
    ctx.strokeRect(40, 5, 120, 60);
    ctx.strokeRect(40, 70, 120, 60);
    ctx.strokeRect(40, 135, 120, 60);
    ctx.textLineHeight = -10;
    ctx.fillText("Text with line height: -10",
                  40, 5, 120, 60);
    ctx.textLineHeight = 0;
    ctx.fillText("Text with line height: 0",
                  40, 70, 120, 60);
    ctx.textLineHeight = 10;
    ctx.fillText("Text with line height: 10",
                  40, 135, 120, 60);
    \endcode
    \endtable

*/
void QCanvas2DContext::setTextLineHeight(qreal height)
{
    if (isFinite(height) && update(m_state.textLineHeight, height))
        m_buffer->setTextLineHeight(height);
}

/*!
    \qmlproperty bool Canvas2DContext::highQualityStroking

    Holds the current high quality stroking enabling status.
    Setting this to \c true gives a more correct rendering in some less common
    cases where stroking overlaps and doesn't have full opacity. Enabling it
    results into higher rendering cost. The default value is \c false.
    \table
    \row
    \li \inlineimage canvas2d-highqualitystroking.webp
    \li
    \code
    // Increase the line width and reduce opacity to get
    // the stroking flaws visible.
    ctx.lineWidth = 20;
    ctx.globalAlpha = 0.5;
    if (myPath.isEmpty()) {
        myPath.moveTo(30, 30);
        myPath.lineTo(40, 30);
        myPath.lineTo(80, 170);
        myPath.lineTo(80, 30);
        myPath.lineTo(70, 30);
    }
    ctx.highQualityStroking = true;
    ctx.stroke(myPath);
    ctx.highQualityStroking = false;
    ctx.translate(90, 0);
    ctx.stroke(myPath);
    \endcode
    \endtable
*/
void QCanvas2DContext::setHighQualityStroking(bool enabled)
{
    if (update(m_state.highQualityStroking, enabled))
        m_buffer->setHighQualityStroking(enabled);
}

/*!
    \qmlproperty bool Canvas2DContext::windingEnforce

    Holds the current winding enforcing enabling status.
    Setting this to \c false disables enforcing
    of path winding to match what has been set into setPathWinding().
    Disabling allows e.g. creating holes into paths by adding the points
    in clock wise order. Disabling can also increase the performance.
    The default value is \c true.
    \table
    \row
    \li \inlineimage canvas2d-pathwinding2.webp
    \li
    \code
    ctx.windingEnforce = false;
    ctx.beginPath();
    // Outer shape, counterclockwise
    ctx.moveTo(20, 20);
    ctx.lineTo(100, 180);
    ctx.lineTo(180, 20);
    ctx.closePath();
    // Inner shape, clockwise
    ctx.moveTo(100, 40);
    ctx.lineTo(125, 90);
    ctx.lineTo(75, 90);
    ctx.closePath();
    ctx.fill();
    ctx.stroke();
    \endcode
    \endtable
*/
void QCanvas2DContext::setWindingEnforce(bool enabled)
{
    if (update(m_state.windingEnforce, enabled))
        m_buffer->setWindingEnforce(enabled);
}

/*!
    \qmlmethod list<real> Canvas2DContext::getLineDash()
    \since 6.13

    Returns the current line dash pattern as an array of dash and gap
    lengths. The array is empty when strokes are solid. When an odd number of
    lengths was given to setLineDash(), the returned array contains them
    twice.

    \code
    ctx.setLineDash([5, 10, 15]);
    console.log(ctx.getLineDash()); // [5, 10, 15, 5, 10, 15]
    \endcode

    \sa setLineDash()
*/

/*!
    \qmlmethod void Canvas2DContext::setLineDash(list<real> segments)
    \since 6.13

    Sets the line dash pattern used when stroking to \a segments, an array
    of lengths that alternate between dashes and gaps, starting with a dash.
    The lengths are in the same units as the \l lineWidth.

    When \a segments contains an odd number of lengths, they are repeated
    to make the number even, so that \c{[5, 10, 15]} works like
    \c{[5, 10, 15, 5, 10, 15]}. An empty array, the default, draws solid
    lines. If any of the lengths is negative, infinite or NaN, the call is
    ignored.

    The pattern starts at the start of each subpath, shifted by the
    \l lineDashOffset. Each dash is drawn with the \l lineCap, so with
    \c "round" and \c "square" caps, zero-length dashes are drawn as dots.
    The line dash pattern is part of the state saved by save().
    \table
    \row
    \li \inlineimage canvas2d-linedash.webp
    \li
    \code
    ctx.lineWidth = 8;
    ctx.setLineDash([24, 12]);
    ctx.beginPath();
    ctx.roundRect(20, 20, 160, 100, 20);
    ctx.stroke();
    // Dots
    ctx.lineCap = "round";
    ctx.setLineDash([0, 16]);
    ctx.beginPath();
    ctx.moveTo(20, 160);
    ctx.bezierCurveTo(80, 120, 120,
                      200, 180, 160);
    ctx.stroke();
    \endcode
    \endtable

    \sa getLineDash(), lineDashOffset, lineCap
*/
void QCanvas2DContext::setLineDash(const QList<qreal> &segments)
{
    if (!std::all_of(segments.cbegin(), segments.cend(),
                     [](qreal s) { return s >= 0 && isFinite(s); })) {
        return;
    }
    QList<qreal> pattern = segments;
    if (pattern.size() % 2)
        pattern += segments;
    if (update(m_state.lineDash, pattern))
        m_buffer->setLineDash(pattern);
}

/*!
    \qmlproperty real Canvas2DContext::lineDashOffset
    \since 6.13

    Holds the offset of the line dash pattern. The pattern set with
    setLineDash() starts this far into it at the start of each subpath, so
    increasing the offset moves the dashes backwards along the strokes.
    Animating the offset makes the dashes move, for example as "marching
    ants" around a selection. The default offset is \c 0.0. Setting an
    infinite or NaN offset is ignored.
    \table
    \row
    \li \inlineimage canvas2d-linedashoffset.webp
    \li
    \code
    ctx.lineWidth = 8;
    ctx.setLineDash([20, 20]);
    for (let i = 0; i < 4; i++) {
        ctx.lineDashOffset = i * 10;
        ctx.beginPath();
        ctx.moveTo(20, 40 + i * 40);
        ctx.lineTo(180, 40 + i * 40);
        ctx.stroke();
    }
    \endcode
    \endtable

    \sa setLineDash()
*/
void QCanvas2DContext::setLineDashOffset(qreal offset)
{
    if (isFinite(offset) && update(m_state.lineDashOffset, offset))
        m_buffer->setLineDashOffset(offset);
}

// ******************** Direct rect methods ********************

/*!
    \qmlmethod void Canvas2DContext::clearRect(real x, real y, real width, real height)

    Erases the pixels in a rectangular area by filling the rectangle
    specified by \a x, \a y, \a width, \a height with transparent black.
    As clearing does not need blending, it can be faster than fillRect().
    \table
    \row
    \li \inlineimage canvas2d-clearrect.webp
    \li
    \code
    ctx.beginPath();
    ctx.circle(100, 100, 80);
    ctx.fill();
    ctx.stroke();
    ctx.clearRect(60, 0, 80, 120);
    \endcode
    \endtable
*/
void QCanvas2DContext::clearRect(qreal x, qreal y, qreal width, qreal height)
{
    if (isFinite(x, y, width, height))
        m_buffer->clearRect(QRectF(x, y, width, height));
}

/*!
    \qmlmethod void Canvas2DContext::fillRect(real x, real y, real width, real height)

    Draws a filled rectangle into the specified position ( \a x, \a y) with size \a width, \a height.
    \note This is provided for convenience. When filling more than just a single rect,
    prefer using \l rect().
    \table
    \row
    \li \inlineimage canvas2d-fillrect.webp
    \li
    \code
    ctx.fillRect(20, 20, 160, 160);
    // The above code does same as:
    // ctx.beginPath();
    // ctx.rect(20, 20, 160, 160);
    // ctx.fill();
    \endcode
    \endtable

    \sa fillStyle
*/
void QCanvas2DContext::fillRect(qreal x, qreal y, qreal width, qreal height)
{
    if (isFinite(x, y, width, height))
        m_buffer->fillRect(QRectF(x, y, width, height));
}

/*!
    \qmlmethod void Canvas2DContext::strokeRect(real x, real y, real width, real height)

    Draws a stroked rectangle into the specified position ( \a x, \a y) with size \a width, \a height.
    \note This is provided for convenience. When stroking more than just a single rect,
    prefer using rect().
    \table
    \row
    \li \inlineimage canvas2d-strokerect.webp
    \li
    \code
    ctx.strokeRect(20, 20, 160, 160);
    // The above code does same as:
    // ctx.beginPath();
    // ctx.rect(20, 20, 160, 160);
    // ctx.stroke();
    \endcode
    \endtable

    \sa strokeStyle, lineWidth, lineJoin, miterLimit
*/
void QCanvas2DContext::strokeRect(qreal x, qreal y, qreal width, qreal height)
{
    if (isFinite(x, y, width, height))
        m_buffer->strokeRect(QRectF(x, y, width, height));
}

// ******************** Path handling ********************

/*!
    \qmlmethod void Canvas2DContext::beginPath()

    Begins drawing a new path while clearing the current path.
*/
void QCanvas2DContext::beginPath()
{
    m_buffer->beginPath();
}

/*!
    \qmlmethod void Canvas2DContext::setClipRect(real x, real y, real width, real height)

    Sets the current scissor rectangle to (\a x, \a y, \a width, \a height).
    The scissor rectangle is transformed by the current transform.
    \note Clipping has some performance cost and it should only be used
    when needed.
    \table
    \row
    \li \inlineimage canvas2d-cliprect.webp
    \li
    \code
    ctx.setClipRect(20, 20, 160, 160);
    ctx.beginPath();
    ctx.circle(40, 40, 110);
    ctx.fill();
    ctx.fillStyle = "black";
    ctx.fillText("Clip me...", 45, 100);
    ctx.strokeRect(20, 20, 160, 160);
    \endcode
    \endtable

    \sa resetClipping()
*/
void QCanvas2DContext::setClipRect(qreal x, qreal y, qreal width, qreal height)
{
    if (isFinite(x, y, width, height))
        m_buffer->clipRect(QRectF(x, y, width, height));
}

/*!
    \qmlmethod void Canvas2DContext::resetClipping()

    Resets and disables clipping.
    \sa setClipRect()
 */
void QCanvas2DContext::resetClipping()
{
    m_buffer->resetClipping();
}

/*!
    \qmlmethod void Canvas2DContext::fill()

    Fills the current path with the current fill style, and the current fill rule.
    \table
    \row
    \li \inlineimage canvas2d-fill.webp
    \li
    \code
    ctx.beginPath();
    ctx.rect(20, 20, 40, 160);
    ctx.rect(140, 20, 40, 160);
    ctx.circle(100, 100, 60);
    ctx.fill();
    \endcode
    \endtable

    \sa fillStyle, fillRule, {http://www.w3.org/TR/2dcontext/#dom-context-2d-fill}{W3C 2d context standard for fill}
*/

/*!
    \qmlmethod void Canvas2DContext::fill(string fillRule)

    Fills the current path with the current fill style, and fill rule \a fillRule.
    An unknown \a fillRule throws a TypeError.

    \sa fillStyle, fillRule
*/

/*!
    \qmlmethod void Canvas2DContext::fill(path2d path, int pathGroup)

    Fills the \a path with the current fill style and fill rule, and belonging
    into optional \a pathGroup. Painting through QCanvasPath is optimal
    when the path contains more commands and is mostly static.

    When \a pathGroup is \c -1, the path will not be cached on the GPU side.
    This is the default. To request caching of path data, pass a
    value equal or greater than \c 0. More information about using path
    cache groups can be found in the \l{QCanvasPath} documentation.

    Calling beginPath() before this method is not required.

    \table
    \row
    \li \inlineimage canvas2d-fill2.webp
    \li
    \code
    // myPath is path2d
    if (myPath.isEmpty()) {
        for (let i = 0; i < 16; i++) {
            let w = 100 + 60 * Math.sin(i);
            myPath.rect(100 - w * 0.5,
                        22 + i * 10,
                        w, 6);
        }
    }
    ctx.fill(myPath);
    \endcode
    \endtable

    \sa fillStyle, path2d
*/

/*!
    \qmlmethod void Canvas2DContext::fill(path2d path, string fillRule, int pathGroup)

    Fills the \a path with the current fill style and using \a fillRule.
    The cache group parameter \a pathGroup is optional.

    \sa fillStyle, fillRule, path2d
*/
void QCanvas2DContext::fill()
{
    m_buffer->fill();
}

void QCanvas2DContext::fill(const QString &fillRule)
{
    if (const auto value = enumValue(fillRules, fillRule))
        m_buffer->fill(*value);
    else
        throwError(QJSValue::TypeError, u"fill(): Unknown fill rule "_s + fillRule);
}

void QCanvas2DContext::fill(const QCanvasPath &path, int pathGroup)
{
    m_buffer->fillPath(path, pathGroup);
}

void QCanvas2DContext::fill(const QCanvasPath &path, const QString &fillRule, int pathGroup)
{
    if (const auto value = enumValue(fillRules, fillRule))
        m_buffer->fillPath(path, *value, pathGroup);
    else
        throwError(QJSValue::TypeError, u"fill(): Unknown fill rule "_s + fillRule);
}

/*!
    \qmlmethod void Canvas2DContext::stroke()

    Strokes the current path with the current stroke style.
    \table
    \row
    \li \inlineimage canvas2d-stroke.webp
    \li
    \code
    ctx.beginPath();
    ctx.rect(20, 20, 40, 160);
    ctx.rect(140, 20, 40, 160);
    ctx.circle(100, 100, 60);
    ctx.stroke();
    \endcode
    \endtable

    \sa strokeStyle, {http://www.w3.org/TR/2dcontext/#dom-context-2d-stroke}{W3C 2d context standard for stroke}
*/

/*!
    \qmlmethod void Canvas2DContext::stroke(path2d path, int pathGroup)

    Strokes the \a path with the current stroke style and belonging into
    \a pathGroup. Painting through QCanvasPath is optimal when the path
    contains more commands and is mostly static.

    When \a pathGroup is \c -1, the path's rendering-related data will not be
    cached. This is the default. To request caching of path data, pass a
    value equal or greater to \c 0. More information about using path cache
    groups can be found in the \l{QCanvasPath} documentation.

    Calling beginPath() before this method is not required.

    \table
    \row
    \li \inlineimage canvas2d-stroke2.webp
    \li
    \code
    // myPath is path2d
    if (myPath.isEmpty()) {
        for (let i = 0; i < 16; i++) {
            let h = 100 + 60 * Math.sin(i);
            myPath.rect(22 + i * 10,
                        180 - h,
                        6, h);
        }
    }
    ctx.stroke(myPath);
    \endcode
    \endtable

    \sa strokeStyle, path2d, {http://www.w3.org/TR/2dcontext/#dom-context-2d-stroke}{W3C 2d context standard for stroke}
*/
void QCanvas2DContext::stroke()
{
    m_buffer->stroke();
}

void QCanvas2DContext::stroke(const QCanvasPath &path, int pathGroup)
{
    m_buffer->strokePath(path, pathGroup);
}

// ******************** Text ********************

/*!
    \qmlproperty string Canvas2DContext::font
    Holds the current font settings.

    A subset of the
    \l {http://www.w3.org/TR/2dcontext/#dom-context-2d-font}{w3C 2d context standard for font}
    is supported:

    \list
        \li font-style (optional):
        normal | italic | oblique
        \li font-variant (optional): normal | small-caps
        \li font-weight (optional): normal | bold | 1 ... 1000
        \li font-size: Npx | Npt (where N is a positive number)
        \li font-family: See \l {http://www.w3.org/TR/CSS2/fonts.html#propdef-font-family}
    \endlist

    \note The font-size and font-family properties are mandatory and must be in
    the order they are shown above. In addition, a font family with spaces in
    its name must be quoted.

    The default font value is "10px sans-serif".
*/
void QCanvas2DContext::setFont(const QString &font)
{
    const QFont value = QCanvas2DUtils::qFontFromString(font, m_state.font);
    if (update(m_state.font, value))
        m_buffer->setFont(value);
}

/*!
    \qmlproperty string Canvas2DContext::textAlign

    Holds the current text alignment settings. The possible values are:

    \value "start"  (default) Align to the start edge of the text (left side in
                    left-to-right text, right side in right-to-left text).
    \value "end"    Align to the end edge of the text (right side in left-to-right
                    text, left side in right-to-left text).
    \value "left"   Align to the left.
    \value "right"  Align to the right.
    \value "center" Center the text.

    \table
    \row
    \li \inlineimage canvas2d-textalign.webp
    \li
    \code
    ctx.font = "22px 'Titillium Web'";
    ctx.fillRect(100, 0, 1, 200);
    ctx.textAlign = "left";
    ctx.fillText("Left", 100, 40);
    ctx.textAlign = "center";
    ctx.fillText("Center", 100, 70);
    ctx.textAlign = "right";
    ctx.fillText("Right", 100, 100);
    ctx.textAlign = "start";
    ctx.fillText("Start", 100, 130);
    ctx.textAlign = "end";
    ctx.fillText("End", 100, 160);
    \endcode
    \endtable

    \sa textBaseline
*/
QString QCanvas2DContext::textAlign() const
{
    return enumName(textAligns, m_state.textAlign);
}

void QCanvas2DContext::setTextAlign(const QString &align)
{
    const auto value = enumValue(textAligns, align);
    if (value && update(m_state.textAlign, *value))
        m_buffer->setTextAlign(*value);
}

/*!
    \qmlproperty string Canvas2DContext::textBaseline

    Holds the current baseline alignment settings. The possible values are:

    \value "top"            The top of the em square
    \value "hanging"        The hanging baseline
    \value "middle"         The middle of the em square
    \value "alphabetic"     (default) The alphabetic baseline
    \value "bottom"         The bottom of the em square

    \table
    \row
    \li \inlineimage canvas2d-textbaseline.webp
    \li
    \code
    ctx.font = "22px 'Titillium Web'";
    ctx.fillRect(0, 60, 200, 1);
    ctx.fillRect(0, 140, 200, 1);
    ctx.textBaseline = "bottom";
    ctx.fillText("Bottom", 40, 60);
    ctx.textBaseline = "middle";
    ctx.fillText("Middle", 100, 60);
    ctx.textBaseline = "top";
    ctx.fillText("Top", 160, 60);
    ctx.textBaseline = "alphabetic";
    ctx.fillText("Alphabetic", 50, 140);
    ctx.textBaseline = "hanging";
    ctx.fillText("Hanging", 150, 140);
    \endcode
    \endtable

    \sa textAlign
*/
QString QCanvas2DContext::textBaseline() const
{
    return enumName(textBaselines, m_state.textBaseline);
}

void QCanvas2DContext::setTextBaseline(const QString &baseline)
{
    const auto value = enumValue(textBaselines, baseline);
    if (value && update(m_state.textBaseline, *value))
        m_buffer->setTextBaseline(*value);
}

/*!
    \qmlproperty string Canvas2DContext::textWrapMode

    Holds the current text wrap mode, so how the text is wrapped
    to multiple lines. The possible values are:

    \value "nowrap"        (default) No wrapping will be performed. Lines are only broken at line breaks, so the text may be wider than a set width.
    \value "wrap"          If possible, wrapping occurs at a word boundary; otherwise it will occur at the appropriate point on the line, even in the middle of a word.
    \value "wordwrap"      Wrapping is done on word boundaries only. If a word is too long, content width will exceed a set width.
    \value "wrapanywhere"  Wrapping is done at any point on a line, even if it occurs in the middle of a word.

    The default wrap mode is \c "nowrap".

    Line breaks (\c{"\\n"} or \c{"\\r\\n"}) in the text start a new line
    in all wrap modes, including \c "nowrap". The line separator U+2028
    also starts a new line, while other characters, such as a lone
    \c{"\\r"} or the paragraph separator U+2029, don't.

    \note Unlike in HTML canvas, line breaks are not converted to spaces.

    \table
    \row
    \li \inlineimage canvas2d-textwrapmode.webp
    \li
    \code
    ctx.strokeRect(50, 5, 100, 60);
    ctx.strokeRect(50, 70, 100, 60);
    ctx.strokeRect(50, 135, 100, 60);
    let s = "This is a long string.";
    ctx.textWrapMode = "nowrap";
    ctx.fillText(s, 50, 5, 100, 60);
    ctx.textWrapMode = "wrap";
    ctx.fillText(s, 50, 70, 100, 60);
    ctx.textWrapMode = "wrapanywhere";
    ctx.fillText(s, 50, 135, 100, 60);
    \endcode
    \endtable
*/
QString QCanvas2DContext::textWrapMode() const
{
    return enumName(wrapModes, m_state.textWrapMode);
}

void QCanvas2DContext::setTextWrapMode(const QString &mode)
{
    const auto value = enumValue(wrapModes, mode);
    if (value && update(m_state.textWrapMode, *value))
        m_buffer->setTextWrapMode(*value);
}

/*!
    \qmlproperty string Canvas2DContext::direction

    Holds the current direction used to draw text.
    The possible values are:

    \value "inherit"  (default) The text direction is inherited from QGuiApplication layoutDirection. See https://doc.qt.io/qt-6/qguiapplication.html#layoutDirection-prop.
    \value "ltr"      The text direction is left-to-right.
    \value "rtl"      The text direction is right-to-left.
    \value "auto"     The text direction is detected automatically based from the text string. See \l QString::isRightToLeft().

    The default direction is \c "inherit".

    \table
    \row
    \li \inlineimage canvas2d-textdirection.webp
    \li
    \code
    ctx.textAlign = "center";
    ctx.textBaseline = "middle";
    ctx.font = "42px 'Titillium Web'";
    ctx.fillStyle = "black";
    ctx.fillText("Hi!", 100, 50);
    ctx.direction = "rtl";
    ctx.fillText("Hi!", 100, 150);
    \endcode
    \endtable
*/
QString QCanvas2DContext::direction() const
{
    return enumName(textDirections, m_state.textDirection);
}

void QCanvas2DContext::setDirection(const QString &direction)
{
    const auto value = enumValue(textDirections, direction);
    if (value && update(m_state.textDirection, *value))
        m_buffer->setTextDirection(*value);
}

/*!
    \qmlmethod void Canvas2DContext::fillText(text, x, y, maxWidth)

    Draws \a text string at the specified location ( \a x, \a y), with
    current textAlign and textBaseline. To make the text wrap into multiple
    lines, set the text wrap mode using \l textWrapMode to something
    else than the default \c "nowrap". Optional \a maxWidth parameter
    defaults to \c 0. Meaning that when e.g. \c "wordwrap" has been set,
    text is wrapped on every word. Set the \a maxWidth parameter to
    preferred row width in pixels. Line breaks (\c{"\\n"} or \c{"\\r\\n"})
    in \a text start a new line in all wrap modes. All lines are aligned
    according to the current textAlign, and the textBaseline positions the
    whole block of lines.

    \table
    \row
    \li \inlineimage canvas2d-filltext.webp
    \li
    \code
    ctx.textAlign = "center";
    ctx.textBaseline = "middle";
    const text = "Qt Canvas Painter";
    ctx.fillText(text, 100, 30);
    ctx.textWrapMode = "wordwrap";
    ctx.fillText(text, 100, 90);
    ctx.fillText(text, 100, 160, 120);
    \endcode
    \endtable

    \sa font, textAlign, textBaseline, textWrapMode
*/

/*!
    \qmlmethod void Canvas2DContext::fillText(text, x, y, width, height)

    Draws \a text string inside rect (\a x, \a y, \a width, \a height), with
    current textAlign and textBaseline. Width of the rect parameter is used
    as maxWidth. Line breaks (\c{"\\n"} or \c{"\\r\\n"}) in \a text start
    a new line in all wrap modes.

    It is often useful to set the text baseline to \l{QCanvasPainter::TextBaseline::Top}{TextBaseline::Top} or
    \l{QCanvasPainter::TextBaseline::Middle}{TextBaseline::Middle} when painting text with this method.

    \table
    \row
    \li \inlineimage canvas2d-filltext2.webp
    \li
    \code
    ctx.textAlign = "center";
    ctx.textBaseline = "middle";
    const text = "Qt Canvas Painter";
    ctx.strokeRect(10, 20, 180, 50);
    ctx.fillText(text, 10, 20, 180, 50);
    ctx.textWrapMode = "wordwrap";
    ctx.strokeRect(60, 90, 80, 90);
    ctx.fillText(text, 60, 90, 80, 90);
    \endcode
    \endtable

    \sa font, textAlign, textBaseline, textWrapMode
*/
void QCanvas2DContext::fillText(const QString &text, qreal x, qreal y, qreal maxWidth)
{
    if (isFinite(x, y, maxWidth))
        m_buffer->drawText(text, x, y, maxWidth);
}

void QCanvas2DContext::fillText(const QString &text, qreal x, qreal y, qreal width, qreal height)
{
    if (isFinite(x, y, width, height))
        m_buffer->drawTextRect(text, x, y, width, height);
}

/*!
    \qmlmethod object Canvas2DContext::measureText(text)

    Returns an object with a \c width property, whose value is equivalent to
    calling QFontMetricsF::horizontalAdvance() with the given \a text in the
    current font. When \a text contains line breaks (\c{"\\n"}, \c{"\\r\\n"}
    or U+2028), the width is that of the widest line.
*/
QVariantMap QCanvas2DContext::measureText(const QString &text) const
{
    // Like fillText(), break the lines at "\n", "\r\n" and U+2028
    QString lines = text;
    lines.replace("\r\n"_L1, QString(QChar::LineSeparator));
    lines.replace(u'\n', QChar::LineSeparator);
    const QFontMetricsF metrics(m_state.font);
    qreal width = 0;
    for (const QString &line : lines.split(QChar::LineSeparator))
        width = qMax(width, metrics.horizontalAdvance(line));
    return { { u"width"_s, width } };
}

// ******************** Images ********************

// Returns the pixmap of an Image item or an url, and the url
QQmlRefPointer<QCanvas2DPixmap> QCanvas2DContext::pixmap(const QVariant &image, QString *url)
{
    if (QObject *object = image.value<QObject *>()) {
        if (auto *imageItem = qobject_cast<QQuickImage *>(object)) {
            *url = imageItem->source().toString();
            return m_canvas->loadedPixmap(imageItem->source());
        }
    } else if (image.metaType() == QMetaType::fromType<QString>()
               || image.metaType() == QMetaType::fromType<QUrl>()) {
        if (const QUrl imageUrl = image.toUrl(); imageUrl.isValid()) {
            *url = image.toString();
            return m_canvas->loadedPixmap(imageUrl);
        }
    }
    throwError(QJSValue::TypeError, u"Not an Image item or an image url"_s);
    return {};
}

void QCanvas2DContext::drawPixmap(const QQmlRefPointer<QCanvas2DPixmap> &pixmap,
                                  const QString &url, const QRectF &sourceRect,
                                  const QRectF &targetRect)
{
    if (!isFinite(sourceRect.x(), sourceRect.y(), sourceRect.width(), sourceRect.height(),
                  targetRect.x(), targetRect.y(), targetRect.width(), targetRect.height())) {
        return;
    }
    if (sourceRect.isEmpty() || sourceRect.x() < 0 || sourceRect.y() < 0
        || sourceRect.right() > pixmap->width() || sourceRect.bottom() > pixmap->height()) {
        throwError(QJSValue::RangeError, u"drawImage(): The source rect is outside the image"_s);
        return;
    }
    m_buffer->drawPixmap(pixmap, url, sourceRect, targetRect);
}

/*!
    \qmlmethod void Canvas2DContext::drawImage(variant image, real dx, real dy)
    Draws the given \a image on the canvas at position (\a dx, \a dy).
    Note:
    The \a image type can be an Image item or an image url.
    When given as Image item, if the image isn't fully loaded, this method draws nothing.
    When given as url string, the image should be loaded by calling Canvas item's Canvas2D::loadImage() method first.
    This drawing is subject to the current context clip path.

    \table
    \row
    \li \inlineimage canvas2d-drawimage.webp
    \li
    \code
    ctx.drawImage("qt_logo.png", 36, 36);
    \endcode
    \endtable

    \sa Image, Canvas2D::loadImage, Canvas2D::isImageLoaded, Canvas2D::imageLoaded
    \sa {http://www.w3.org/TR/2dcontext/#dom-context-2d-drawimage}{W3C 2d context standard for drawImage}
*/

/*!
    \qmlmethod void Canvas2DContext::drawImage(variant image, real dx, real dy, real dw, real dh)
    This is an overloaded function.
    Draws the given item as \a image onto the canvas at point (\a dx, \a dy) and with width \a dw,
    height \a dh.

    \table
    \row
    \li \inlineimage canvas2d-drawimage2.webp
    \li
    \code
    ctx.drawImage("qt_logo.png", 50, 0, 100, 200);
    \endcode
    \endtable

    \sa Image, Canvas2D::loadImage(), Canvas2D::isImageLoaded, Canvas2D::imageLoaded
    \sa {http://www.w3.org/TR/2dcontext/#dom-context-2d-drawimage}{W3C 2d context standard for drawImage}
*/

/*!
    \qmlmethod void Canvas2DContext::drawImage(variant image, real sx, real sy, real sw, real sh, real dx, real dy, real dw, real dh)
    This is an overloaded function.
    Draws the given item as \a image from source point (\a sx, \a sy) and source width \a sw, source height \a sh
    onto the canvas at point (\a dx, \a dy) and with width \a dw, height \a dh.

    \table
    \row
    \li \inlineimage canvas2d-drawimage3.webp
    \li
    \code
    ctx.drawImage("qt_logo.png",
                   20, 30, 54, 76,
                   0, 0, 200, 200);
    \endcode
    \endtable

    \sa Image, Canvas2D::loadImage(), Canvas2D::isImageLoaded, Canvas2D::imageLoaded
    \sa {http://www.w3.org/TR/2dcontext/#dom-context-2d-drawimage}{W3C 2d context standard for drawImage}
*/
void QCanvas2DContext::drawImage(const QVariant &image, qreal dx, qreal dy)
{
    QString url;
    if (const auto p = pixmap(image, &url); p && p->isValid()) {
        const QRectF rect(0, 0, p->width(), p->height());
        drawPixmap(p, url, rect, rect.translated(dx, dy));
    }
}

void QCanvas2DContext::drawImage(const QVariant &image, qreal dx, qreal dy, qreal dw, qreal dh)
{
    QString url;
    if (const auto p = pixmap(image, &url); p && p->isValid())
        drawPixmap(p, url, QRectF(0, 0, p->width(), p->height()), QRectF(dx, dy, dw, dh));
}

void QCanvas2DContext::drawImage(const QVariant &image, qreal sx, qreal sy, qreal sw, qreal sh,
                                 qreal dx, qreal dy, qreal dw, qreal dh)
{
    QString url;
    if (const auto p = pixmap(image, &url); p && p->isValid())
        drawPixmap(p, url, QRectF(sx, sy, sw, sh), QRectF(dx, dy, dw, dh));
}

// ******************** Resources ********************

/*!
    \qmlmethod void Canvas2DContext::cleanupResources()

    Schedules dropping unused textures from the cache.

    Additionally, other caches and pools may get shrunk upon
    calling this function, in order to minimize memory usage.
    This may potentially lead to more expensive drawing calls
    afterwards.
*/
void QCanvas2DContext::cleanupResources()
{
    m_buffer->cleanupResources();
}

/*!
    \qmlmethod void Canvas2DContext::removePathGroup(int pathGroup)

    Removes \a pathGroup from the painter cache when the next painting
    begins. Until then, \a pathGroup is kept, so that the fill() and
    stroke() calls already made with it in the current painting are still
    drawn. From the next painting on, calling fill() or stroke() for
    \a pathGroup regenerates the path into the group cache.

    \note This does not need to be normally called as paths are removed
    in the painter destructor. Only use this to reduce memory
    usage when \a pathGroup is not needed anymore or e.g. when the path
    has a lot less commands that it has had in the past and buffer size
    should be reduced.

    \sa fill(), stroke()
*/
void QCanvas2DContext::removePathGroup(int pathGroup)
{
    m_buffer->removePathGroup(pathGroup);
}

QT_END_NAMESPACE

#include "moc_qcanvas2dcontext_p.cpp"
