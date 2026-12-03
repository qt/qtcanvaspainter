// Copyright (C) 2025 The Qt Company Ltd.
// Copyright (C) 2015 QUIt Coding <info@quitcoding.com>
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only
// Qt-Security score:significant reason:default


#include "qcanvaspainteritem_p.h"
#include "qcanvaspainteritemrenderer.h"
#include "qcanvaspainteritemrenderer_p.h"

QT_BEGIN_NAMESPACE

/*!
    \class QCanvasPainterItem
    \since 6.11
    \brief The QCanvasPainterItem class provides a way to use the Qt Canvas Painter API in the
    QML Scene Graph.
    \inmodule QtCanvasPainter

    To write your own painted item, you first create a subclass of
    QCanvasPainterItem, and then start by implementing its only pure virtual
    public function: createItemRenderer(), which returns an object that performs
    the actual painting.

    The below code snippet shows the typical structure of a QCanvasPainterItem
    subclass. See QCanvasPainterItemRenderer for an example of the \c MyRenderer
    class.

    \snippet item-ex-1.cpp 0

    Using the \l QtQuick::Item::antialiasing property, it is possible to disable
    antialiasing. The default value is \c true. When this is set to \c false,
    it disables antialiasing even if the painting code calls
    \l QCanvasPainter::setAntialias() with a value bigger than \c 0.
    Disabling antialiasing potentially increases the performance.

    \sa QCanvasPainterItemRenderer
*/

/*!
    \property QCanvasPainterItem::fillColor
    \brief The color to use for filling the item ie. the item background.

    The default color is black.
*/

/*!
    \property QCanvasPainterItem::debug

    Contains a key - value map of rendering statistics. The data is only
    collected when the environment variable \c{QCPAINTER_DEBUG_COLLECT} is set
    to a non-zero value.

    The data is updated periodically, not every time the item repaints. The
    interval is currently one second. Therefore, the data received will in many
    cases refer to a previous drawing of the item. This is not usually an issue
    when displaying the statistics interactively, but it is important to be
    aware of.

    To automatically show the data within the item in form of an overlay, set
    the environment variable \c{QCPAINTER_DEBUG_RENDER} instead. This provides a
    convenient shortcut when the intention is anyway to show the values
    on-screen.

    The list of keys is currently the following:
    \list
    \li fillDrawCallCount
    \li strokeDrawCallCount
    \li textDrawCallCount
    \li fillTriangleCount
    \li strokeTriangleCount
    \li textTriangleCount
    \li drawCallCount
    \li triangleCount
    \li imageMemoryUsage
    \li imageCount
    \li pathGroupCount
    \li cachedSubpathCount
    \li cachedPathVertexDataSize
    \li pathGroupUploadSize
    \li pathGroupBufferRebuildCount
    \endlist
*/

/*!
    Constructs a QCanvasPainterItem with the given \a parent item.
*/

QCanvasPainterItem::QCanvasPainterItem(QQuickItem *parent)
    : QQuickRhiItem(*new QCanvasPainterItemPrivate, parent)
{
    Q_D(QCanvasPainterItem);
    d->init();
}

/*!
 *  \internal
 */
QCanvasPainterItem::QCanvasPainterItem(QCanvasPainterItemPrivate &dd, QQuickItem *parent)
    : QQuickRhiItem(dd, parent)
{
    Q_D(QCanvasPainterItem);
    d->init();
}

void QCanvasPainterItemPrivate::init()
{
    Q_Q(QCanvasPainterItem);
    q->setFlag(QQuickItem::ItemHasContents, true);
    q->connect(q, &QQuickItem::scaleChanged,
               q, &QQuickItem::update);
    // The fixed color buffer size set directly replaces the texture size, and
    // the other dimension of it follows the item again
    const auto fixedSizeChanged = [this, q](bool width) {
        if (m_settingTextureSize || m_textureSize.isEmpty())
            return;
        m_textureSize = QSize(0, 0);
        {
            const QScopedValueRollback guard(m_settingTextureSize, true);
            if (width)
                q->setFixedColorBufferHeight(0);
            else
                q->setFixedColorBufferWidth(0);
        }
        Q_EMIT q->textureSizeChanged();
    };
    q->connect(q, &QQuickRhiItem::fixedColorBufferWidthChanged, q,
               [fixedSizeChanged] { fixedSizeChanged(true); });
    q->connect(q, &QQuickRhiItem::fixedColorBufferHeightChanged, q,
               [fixedSizeChanged] { fixedSizeChanged(false); });
    // Default to antialiased
    q->setAntialiasing(true);

    static bool collectDebug = qEnvironmentVariableIsSet("QCPAINTER_DEBUG_COLLECT");
    if (collectDebug) {
        const int DEBUG_UPDATE_FREQUENCY_MS = 1000;
        m_debugUpdateTimer.setInterval(DEBUG_UPDATE_FREQUENCY_MS);
        QObjectPrivate::connect(&m_debugUpdateTimer,
                                &QTimer::timeout,
                                this,
                                &QCanvasPainterItemPrivate::updateDebug);
        m_debugUpdateTimer.start();
    }
    // Initial debug values
    QCDebugCounters zeroCounters;
    updateDebugData(zeroCounters);
}

/*!
    Destroys the QCanvasPainterItem.
*/

QCanvasPainterItem::~QCanvasPainterItem()
{
}

/*!
    \fn QCanvasPainterItemRenderer* QCanvasPainterItem::createItemRenderer() const

    Implement this method to (re)create a painter for this item. The
    painter class should be inherited from QCanvasPainterItemRenderer.
    QCanvasPainterItem takes the ownership of the created object and
    deletes it when needed.

    Example code:

    QCanvasPainterItemRenderer* MyItem::createItemRenderer() const
    {
        return new MyItemPainter();
    }

*/

/*!
    \fn QColor QCanvasPainterItem::fillColor() const

    Returns the current fill color.

    \sa setFillColor()
*/

QColor QCanvasPainterItem::fillColor() const
{
    Q_D(const QCanvasPainterItem);
    return d->m_fillColor;
}

/*!
    \fn void QCanvasPainterItem::setFillColor (QColor color)

    Set the fill color to \a color. This color will be used to draw
    the background of the item. The default color is black.

    \note When setting the fill color to not fully opaque (alpha channel
    less than 255), remember to set also \l {QQuickRhiItem::}{alphaBlending}
    to \c true.

    \sa fillColor(), QQuickRhiItem::alphaBlending
*/

void QCanvasPainterItem::setFillColor(QColor color)
{
    Q_D(QCanvasPainterItem);
    if (d->m_fillColor == color)
        return;
    d->m_fillColor = color;

    Q_EMIT fillColorChanged();
    update();
}

/*!
    \property QCanvasPainterItem::textureSize
    \since 6.13

    The pixel size of the texture that the item renders into. The painting
    keeps the coordinates of the item, so QCanvasPainterItemRenderer::width()
    and QCanvasPainterItemRenderer::height() stay the size of the item, and
    the same painting renders sharper or coarser, scaled to the item. If the
    size doesn't have the aspect ratio of the item, the painting is stretched
    to it.

    By default, the size is (0, 0) and the texture follows the size of the item
    and the \l{QQuickWindow::effectiveDevicePixelRatio()}{device pixel ratio}
    of the window. Set it when an ancestor scales the item up, for example in
    a zoomed in view, so that the painting stays sharp. Changing the size
    reallocates the texture, so avoid changing it on every frame of an
    animation. Instead, switch between two sizes at the start or the end of
    the animation.

    This sets \l{QQuickRhiItem::}{fixedColorBufferWidth} and
    \l{QQuickRhiItem::}{fixedColorBufferHeight}. Setting either of those
    directly instead resets this property and the other one, and the painting
    then gets the larger or the smaller logical size of the texture, without
    scaling.

    \sa QQuickPaintedItem::textureSize
*/
QSize QCanvasPainterItem::textureSize() const
{
    Q_D(const QCanvasPainterItem);
    return d->m_textureSize;
}

void QCanvasPainterItem::setTextureSize(QSize size)
{
    Q_D(QCanvasPainterItem);
    if (size.isEmpty())
        size = QSize(0, 0);
    if (d->m_textureSize == size)
        return;
    d->m_textureSize = size;
    {
        const QScopedValueRollback guard(d->m_settingTextureSize, true);
        setFixedColorBufferWidth(size.isEmpty() ? 0 : size.width());
        setFixedColorBufferHeight(size.isEmpty() ? 0 : size.height());
    }
    Q_EMIT textureSizeChanged();
    update();
}

/*!
   \internal
 */

QVariantMap QCanvasPainterItem::debug()
{
    Q_D(QCanvasPainterItem);
    if (d->m_debugData.isEmpty()) {
        QCDebugCounters zeroCounters;
        d->updateDebugData(zeroCounters);
    }
    return d->m_debugData;
}

/*!
   \internal
*/

void QCanvasPainterItemPrivate::updateDebug()
{
    Q_Q(QCanvasPainterItem);
    if (m_debugDataChanged) {
        Q_EMIT q->debugChanged();
        m_debugDataChanged = false;
        q->update();
    }
}

/*!
   \internal
*/

void QCanvasPainterItemPrivate::updateDebugData(const QCDebugCounters &debugCounters)
{
    QCanvasPainterDebugCounterUtils::fillDebugCounters(&m_debugData, debugCounters);
    m_debugDataChanged = true;
}

/*!
   \reimp
*/
bool QCanvasPainterItem::event(QEvent *event)
{
    return QQuickRhiItem::event(event);
}

/*!
   \reimp
*/
QQuickRhiItemRenderer *QCanvasPainterItem::createRenderer()
{
    Q_D(QCanvasPainterItem);
    d->m_renderer = createItemRenderer();
    return d->m_renderer;
}

QT_END_NAMESPACE
