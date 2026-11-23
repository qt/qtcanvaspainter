// Copyright (C) 2025 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only
// Qt-Security score:significant reason:default


#ifndef QCANVASCUSTOMBRUSH_H
#define QCANVASCUSTOMBRUSH_H

#include <QtCanvasPainter/qtcanvaspainterglobal.h>
#include <QtCanvasPainter/qcanvasbrush.h>
#include <QtCanvasPainter/qcanvasimage.h>
#include <QtCore/qbytearrayview.h>
#include <QtCore/qlist.h>
#include <QtCore/qshareddata.h>
#include <QtCore/qvariant.h>
#include <type_traits>

QT_BEGIN_NAMESPACE

class QCanvasCustomBrushPrivate;
class QCanvasCustomBrush;
class QShader;

QT_DECLARE_QESDP_SPECIALIZATION_DTOR(QCanvasCustomBrushPrivate)

class QT_TECH_PREVIEW_API QCanvasCustomBrush
{
public:
    Q_CANVASPAINTER_EXPORT QCanvasCustomBrush();
    Q_CANVASPAINTER_EXPORT explicit QCanvasCustomBrush(const QString &brushFile);
    // Two overloads instead of a default argument, which would need the
    // semi-public rhi/qshader.h in this public header
    Q_CANVASPAINTER_EXPORT explicit QCanvasCustomBrush(const QShader &fragmentShader);
    Q_CANVASPAINTER_EXPORT QCanvasCustomBrush(const QShader &fragmentShader,
                                              const QShader &vertexShader);
    Q_CANVASPAINTER_EXPORT QCanvasCustomBrush(const QCanvasCustomBrush &);
    Q_CANVASPAINTER_EXPORT QCanvasCustomBrush &operator=(const QCanvasCustomBrush &);
    QCanvasCustomBrush(QCanvasCustomBrush &&) = default;
    QT_MOVE_ASSIGNMENT_OPERATOR_IMPL_VIA_PURE_SWAP(QCanvasCustomBrush)
    Q_CANVASPAINTER_EXPORT ~QCanvasCustomBrush();

    Q_CANVASPAINTER_EXPORT Q_IMPLICIT operator QCanvasBrush() const;
    Q_CANVASPAINTER_EXPORT Q_IMPLICIT operator QVariant() const;

    Q_CANVASPAINTER_EXPORT bool isValid() const;

    Q_CANVASPAINTER_EXPORT QShader fragmentShader() const;
    Q_CANVASPAINTER_EXPORT QShader vertexShader() const;

    Q_CANVASPAINTER_EXPORT bool isAnimationRunning() const;
    Q_CANVASPAINTER_EXPORT void setAnimationRunning(bool running);
    Q_CANVASPAINTER_EXPORT qreal animationTime() const;
    Q_CANVASPAINTER_EXPORT void setAnimationTime(qreal seconds);

    Q_CANVASPAINTER_EXPORT QList<QByteArray> uniformNames() const;
    Q_CANVASPAINTER_EXPORT bool setUniformValue(QByteArrayView name, const QVariant &value);
    Q_CANVASPAINTER_EXPORT bool setUniformValue(QByteArrayView name, Qt::GlobalColor value);
    Q_CANVASPAINTER_EXPORT QVariant uniformValue(QByteArrayView name) const;

    Q_CANVASPAINTER_EXPORT QList<QByteArray> textureNames() const;
    Q_CANVASPAINTER_EXPORT bool setTexture(QByteArrayView name, const QCanvasImage &image);
    Q_CANVASPAINTER_EXPORT QCanvasImage texture(QByteArrayView name) const;

    void swap(QCanvasCustomBrush &other) noexcept { d.swap(other.d); }

private:
    friend Q_CANVASPAINTER_EXPORT bool comparesEqual(const QCanvasCustomBrush &lhs, const QCanvasCustomBrush &rhs) noexcept;
    Q_DECLARE_EQUALITY_COMPARABLE(QCanvasCustomBrush)

    void detach();
    Q_CANVASPAINTER_EXPORT explicit QCanvasCustomBrush(QCanvasCustomBrushPrivate *p);
    friend class QCanvasCustomBrushPrivate;
    QExplicitlySharedDataPointer<QCanvasCustomBrushPrivate> d;
#ifndef QT_NO_DEBUG_STREAM
    friend Q_CANVASPAINTER_EXPORT QDebug operator<<(QDebug, const QCanvasCustomBrush &);
#endif
    friend size_t qHash(const QCanvasCustomBrush &, size_t seed) = delete;
    // Not streamable. Deleted, so that streaming does not compile through
    // the conversion to QVariant.
    friend QDataStream &operator<<(QDataStream &, const QCanvasCustomBrush &) = delete;
    friend QDataStream &operator>>(QDataStream &, QCanvasCustomBrush &) = delete;
};

Q_DECLARE_SHARED(QCanvasCustomBrush)

// A hidden friend, so that the macro does not change the access of the
// members after it
#define Q_CANVAS_CUSTOM_BRUSH(Class) \
    friend void qt_check_canvas_custom_brush(Class *) \
    { \
        static_assert(std::is_base_of_v<QT_PREPEND_NAMESPACE(QCanvasCustomBrush), Class>, \
                      #Class " must inherit QCanvasCustomBrush"); \
        static_assert(sizeof(Class) == sizeof(QT_PREPEND_NAMESPACE(QCanvasCustomBrush)), \
                      #Class " must not have data members, store the state in uniforms"); \
    }

QT_END_NAMESPACE

#endif // QCANVASCUSTOMBRUSH_H
