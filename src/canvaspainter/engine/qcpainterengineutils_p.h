// Copyright (C) 2025 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only
// Qt-Security score:significant reason:default


#ifndef QCPAINTERENGINEUTILS_P_H
#define QCPAINTERENGINEUTILS_P_H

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

#include <QList>
#include <QVarLengthArray>
#include <QTransform>
#include <QElapsedTimer>
#include <QTimer>
#include <QObject>
#include <QDebug>
#include <QMetaEnum>
#include <QVariantMap>
#include "qcanvaspainter.h"
#include "qcanvasbrush.h"
#include <QtCanvasPainter/private/qcpaint_p.h>
#ifndef QCPAINTER_DISABLE_TEXT_SUPPORT
#include "qcrhidistancefieldglyphcache_p.h"
#endif

QT_BEGIN_NAMESPACE

class QCPainterRhiRenderer;
class QCanvasCustomBrush;
struct QCDebugCounters;

// Enable this to get performance logging outputs
//#define QCPAINTER_PERF_DEBUG

struct QCDebugCounters {
    // Draw
    int fillDrawCallCount = 0;
    int strokeDrawCallCount = 0;
    int textDrawCallCount = 0;
    int fillTriangleCount = 0;
    int strokeTriangleCount = 0;
    int textTriangleCount = 0;
    // Total amounts
    int drawCallCount = 0;
    int triangleCount = 0;
    // Images
    qsizetype imageMemoryUsage = 0;
    int imageCount = 0;
    // Path caching
    int pathGroupCount = 0;
    int cachedSubpathCount = 0;
    int cachedPathVertexDataSize = 0;
    int pathGroupUploadSize = 0; // in the frame
    int pathGroupBufferRebuildCount = 0; // in the frame
};

enum QCCommand : quint8 {
    MoveTo,
    LineTo,
    BezierTo,
    Close,
    WindingCW,
    WindingCCW,
};
typedef QVarLengthArray<QCCommand> QCCommands;
typedef QVarLengthArray<float> QCCommandsData;

enum QCTextureFormat {
    TextureFormatAlpha,
    TextureFormatRGBA
};

struct QCClip {
    enum class Mode : quint8 {
        None,
        Simple, // rect is the scissor rectangle
        Transformed // transform and extent are for the fragment shader
    };
    QTransform transform;
    float extent[2];
    QRectF rect;
    Mode mode = Mode::None;
};

struct QCVertex {
    float x, y, u, v;
};
typedef QVarLengthArray<QCVertex> QCVertices;

// Position and direction of a stroke vertex along its subpath, for custom
// brushes. All follow the drawing direction, also for reversed subpaths.
struct QCStrokeFrame {
    float distance; // from the start of the subpath, negative in the start cap
    float length; // length of the subpath
    float tx, ty; // unit tangent, interpolated between the vertices
    float across; // -1 on the left edge and 1 on the right edge of the stroke
};
typedef QVarLengthArray<QCStrokeFrame> QCStrokeFrames;

// Converts lengths between the points to the user space, for the points
// transformed with the state transform (not those of cached paths)
struct QCUserLengths {
    float ia = 1.0f, ib = 0.0f, ic = 0.0f, id = 1.0f; // inverse of the linear part
    float uniformScale = 1.0f; // when the inverse has no skew or non-uniform scale
    // -1 when the transform mirrors, so the right-hand side of the points is
    // the left-hand side in the user space
    float handedness = 1.0f;
    bool uniform = true;

    static QCUserLengths make(const QTransform &t, bool pointsTransformed)
    {
        QCUserLengths l;
        if (!pointsTransformed)
            return l;
        const double det = t.m11() * t.m22() - t.m12() * t.m21();
        // Relative to the scale, so that small uniform scales are inverted too
        const double norm = t.m11() * t.m11() + t.m12() * t.m12()
                            + t.m21() * t.m21() + t.m22() * t.m22();
        if (!(std::abs(det) > 1.0e-12 * norm && qIsFinite(det) && qIsFinite(norm)))
            return l;
        QCUserLengths inv;
        inv.uniform = (t.m11() == t.m22() && t.m12() == -t.m21())
                      || (t.m11() == -t.m22() && t.m12() == t.m21());
        inv.uniformScale = float(1.0 / std::sqrt(std::abs(det)));
        inv.handedness = det < 0.0 ? -1.0f : 1.0f;
        inv.ia = float(t.m22() / det);
        inv.ib = float(-t.m12() / det);
        inv.ic = float(-t.m21() / det);
        inv.id = float(t.m11() / det);
        if (!(qIsFinite(inv.uniformScale) && qIsFinite(inv.ia) && qIsFinite(inv.ib)
              && qIsFinite(inv.ic) && qIsFinite(inv.id))) {
            return l;
        }
        return inv;
    }
    // Maps the vector (dx, dy) between the points to the user space
    void map(float *dx, float *dy) const
    {
        const float ux = ia * *dx + ic * *dy;
        *dy = ib * *dx + id * *dy;
        *dx = ux;
    }
    // The user space length of a unit vector (dx, dy) between the points
    float factor(float dx, float dy) const
    {
        if (uniform)
            return uniformScale;
        map(&dx, &dy);
        return std::sqrt(dx * dx + dy * dy);
    }
};

// Where a dash is on the subpath it was split from, for the stroke distances
struct QCDash {
    float distanceBase; // user space distance of the first point from the start of the subpath
    float subpathLength;
};
typedef QVarLengthArray<QCDash> QCDashes;

// The parts of QCStrokeFrame that expandStroke() calculates
enum class QCStrokeData : quint8 {
    None,
    Distances, // distance and length
    Frames // also the tangent and across
};

struct QCPath {
    // Offset and count of fill & stroke vertices in the vertex cache
    int fillOffset = 0;
    int fillCount = 0;
    int strokeOffset = 0;
    int strokeCount = 0;
    int pointsOffset = 0;
    int pointsCount = 0;
    int bevelCount = 0;
    QCanvasPainter::PathWinding winding = QCanvasPainter::PathWinding::CounterClockWise;
    bool isConvex = false;
    bool isClosed = false;
    // The points are in the reverse order of drawing, except that the first
    // point of a closed path stays first, see enforceWinding() and
    // commandsToPaths()
    bool isReversed = false;
};
typedef QVarLengthArray<QCPath> QCPaths;

// The bounds of a path, see QCPainterEngine::orientEvenOddHoles()
struct QCPathBounds {
    float minX;
    float minY;
    float maxX;
    float maxY;
    int index; // in the paths
};

struct QCState {
    QTransform transform;
    QTransform brushTransform;
    QFont font;
    QCClip clip;
    QCPaint fill;
    QCPaint stroke;
    QCanvasBrush customFill;
    QCanvasBrush customStroke;
    float strokeWidth;
    float antialias;
    float miterLimit;
    // Even number of dash and gap lengths, empty when not dashing
    QList<qreal> lineDash;
    qreal lineDashOffset = 0.0;
    float alpha;
    float brightness;
    float contrast;
    float saturation;
    float textLineHeight;
    float textAntialias;
    QCanvasPainter::CompositeOperation compositeOperation;
    QCanvasPainter::LineJoin lineJoin;
    QCanvasPainter::LineCap lineCap;
    QCanvasPainter::WrapMode textWrapMode = QCanvasPainter::WrapMode::NoWrap;
    QCanvasPainter::TextAlign textAlignment = QCanvasPainter::TextAlign::Start;
    QCanvasPainter::TextBaseline textBaseline = QCanvasPainter::TextBaseline::Alphabetic;
    QCanvasPainter::TextDirection textDirection = QCanvasPainter::TextDirection::Inherit;
    QCanvasPainter::FillRule fillRule = QCanvasPainter::FillRule::NonZero;
    bool blendEnable;
};

struct QCPoint {
    float x;
    float y;
    float dx;
    float dy;
    float len;
    float dmx;
    float dmy;
    quint8 flags;
};
typedef QVarLengthArray<QCPoint> QCPoints;

// Variables to determine if the QCanvasPath has changed so that paths, points &
// vertices need to be recreated.
struct QCCachedPath
{
    int pathGroup = -1;
    int pathIterations = -1;
    int commandsCount = 0;
};

// Variables to determine if related state has changed so that paths, points &
// vertices need to be recreated.
struct QCCachedPathFillProperties
{
    float antialias = 1.0f;
    int renderHints = 0;
    // The geometry is in the units of the path, which the vertex shader scales.
    // The antialiasing fringe is sized in device pixels, so with antialiasing
    // this is the scale of the transform rounded by quantizedScale(), otherwise
    // 0. See QCCachedPathStrokeProperties::scale.
    float scale = 0.0f;
    // See QCPainterEngine::orientEvenOddHoles()
    bool evenOdd = false;
    // The curves are flattened with a tolerance in device pixels, also when
    // the data is used at all scales
    float devicePixelRatio = 1.0f;
};

inline bool operator==(const QCCachedPathFillProperties &a, const QCCachedPathFillProperties &b) noexcept
{
    return qFuzzyCompare(a.antialias, b.antialias)
           && a.renderHints == b.renderHints
           && a.scale == b.scale
           && a.evenOdd == b.evenOdd
           && a.devicePixelRatio == b.devicePixelRatio;
}

inline bool operator!=(const QCCachedPathFillProperties &a, const QCCachedPathFillProperties &b) noexcept
{
    return !(a == b);
}

inline size_t qHash(const QCCachedPathFillProperties &s, size_t seed) noexcept
{
    return qHash(s.antialias, seed) ^ s.renderHints ^ qHash(s.scale) ^ int(s.evenOdd)
           ^ qHash(s.devicePixelRatio);
}

// Variables to determine if related state has changed so that paths, points &
// vertices need to be recreated.
struct QCCachedPathStrokeProperties
{
    float antialias = 1.0f;
    float strokeWidth = 1.0f;
    QCanvasPainter::LineCap lineCap = QCanvasPainter::LineCap::Butt;
    QCanvasPainter::LineJoin lineJoin = QCanvasPainter::LineJoin::Miter;
    int renderHints = 0;
    // The offset is wrapped to the length of the pattern, so that offsets
    // that differ by whole patterns share the data
    QList<qreal> lineDash;
    qreal lineDashOffset = 0.0;
    // The geometry is in the units of the path, which the vertex shader scales.
    // It depends on the scale of the transform only when something in it is
    // sized in device pixels (the antialiasing fringe, a minimum or maximum
    // width, the segments of round caps and joins), and then this is the scale
    // rounded by quantizedScale(), otherwise 0. The data is made again only
    // when the scale changes to another power of two, so zooming a path does
    // not update it at every step.
    float scale = 0.0f;
    // See QCCachedPathFillProperties::devicePixelRatio
    float devicePixelRatio = 1.0f;
};

inline bool operator==(const QCCachedPathStrokeProperties &a, const QCCachedPathStrokeProperties &b) noexcept
{
    return qFuzzyCompare(a.antialias, b.antialias)
           && qFuzzyCompare(a.strokeWidth, b.strokeWidth)
           && a.lineCap == b.lineCap
           && a.lineJoin == b.lineJoin
           && a.renderHints == b.renderHints
           && a.lineDash == b.lineDash
           && a.lineDashOffset == b.lineDashOffset
           && a.scale == b.scale
           && a.devicePixelRatio == b.devicePixelRatio;
}

inline bool operator!=(const QCCachedPathStrokeProperties &a, const QCCachedPathStrokeProperties &b) noexcept
{
    return !(a == b);
}

inline size_t qHash(const QCCachedPathStrokeProperties &s, size_t seed) noexcept
{
    size_t h = qHash(s.antialias, seed) ^ qHash(s.strokeWidth) ^ int(s.lineCap) ^ int(s.lineJoin)
               ^ s.renderHints ^ qHash(s.scale) ^ qHash(s.devicePixelRatio);
    if (!s.lineDash.isEmpty())
        h ^= qHashRange(s.lineDash.cbegin(), s.lineDash.cend()) ^ qHash(s.lineDashOffset);
    return h;
}

struct QCContext {
    QCCommands commands;
    QCCommandsData commandsData;
    QCPoints points;
    QCPaths paths;
    // The dashes of paths when stroking with a dash pattern
    QCPoints dashPoints;
    QCPaths dashPaths;
    QCDashes dashes; // indexed like dashPaths
    // For the stroke distances in the user space, see expandStroke()
    QCUserLengths userLengths;
    QCVertices vertices;
    // Distances and frames of the stroke vertices, indexed like vertices
    QCStrokeFrames strokeDistances;
    // What the last expandStroke() filled in strokeDistances
    QCStrokeData strokeData = QCStrokeData::None;
    // Currently active path, so paths[pathsCount - 1]
    QCPath *currentPath = nullptr;
    // Transform which was used for the prepared path
    QTransform preparedPathTransform;
    QHash<uint, QCCachedPath> cachedFillPaths;
    QHash<uint, QCCachedPath> cachedStrokePaths;
    QList<QCState> states;
    QRectF view;
    QRectF bounds;
    // Reused by orientEvenOddHoles()
    QList<QCPathBounds> pathBounds;
    QMatrix4x4 customMatrix;
    // Under the user transform, see QCPainterEngine::setBaseTransform()
    QTransform baseTransform;
    QCDebugCounters debugCounters;
    float dpr;
    float divsTol;
    float tessTol;
    float distTol;
    float devicePxRatio = 1.0f;
    float prevX;
    float prevY;
    QCanvasPainter::PathWinding winding = QCanvasPainter::PathWinding::CounterClockWise;
    // Effectively used amounts
    int commandsCount = 0;
    int commandsDataCount = 0;
    int verticesCount = 0;
    int pointsCount = 0;
    int pathsCount = 0;
    int dashPointsCount = 0;
    int dashPathsCount = 0;
    int fontId;
    int colorFontId;
    float fontAlphaMin;
    float fontAlphaMax;
    // Currently prepared painter path.
    // Means that current commands & commandsData are from this path.
    uint preparedPathSerial = 0;
    int preparedPathIterations = -1;
    int preparedPathCommandsCount = 0;
    bool customMatrixValid;
};

#ifdef QCPAINTER_PERF_DEBUG

// Collects data of out how much CPU time in ms different rendering steps takes:
// - PAINT: Whole painting inside render.
// - FILL: All fill calls combined.
// - STROKE: All stroke calls combined.
//
// Call count tells how many times those methods were called during the inteval.

class QCPerfLogging : public QObject {
    Q_OBJECT
public:
    enum QCPerfCategory {
        PAINT,
        FILL,
        STROKE,
        C2P,
        CLEAR,
    };
    Q_ENUM(QCPerfCategory)

    // Call this once, to start logging
    void start() {
        const int QCPAINTER_PERF_LOG_INTERVAL = 60000;
        const int QCPAINTER_PERF_LOG_WARMUP_TIME = 10000;
        m_loggingTimer.setInterval(QCPAINTER_PERF_LOG_INTERVAL);
        QObject::connect(&m_loggingTimer, &QTimer::timeout, this, &QCPerfLogging::print);
        QTimer::singleShot(QCPAINTER_PERF_LOG_WARMUP_TIME, this, [this] () {
            m_loggingTimer.start();
            m_perfTimer.start();
        });
    }

    // Call this once per frame
    void tick() {
        m_frameCount++;
    }

    void logStart(QCPerfCategory category)
    {
        m_logStart[category] = m_perfTimer.nsecsElapsed();
    }

    void logEnd(QCPerfCategory category)
    {
        if (m_logStart.contains(category)) {
            qint64 startns = m_logStart.value(category);
            qint64 timens = m_perfTimer.nsecsElapsed() - startns;
            m_log[category] += timens;
            m_logCount[category] = ++m_logCount[category];
        }
    }

    void print() {
        QString log;
        QString callsLog;
        for (auto i = m_log.cbegin(), end = m_log.cend(); i != end; ++i) {
            auto category = i.key();
            int callCount = m_logCount.value(category);
            int count = m_frameCount;
            qint64 totalns = i.value();
            double avgms = 0.0;
            if (count > 0)
                avgms = double(totalns * 0.000001) / count;
            QString avg = QString::number(avgms, 'f', 4);
            QMetaEnum metaEnum = QMetaEnum::fromType<QCPerfCategory>();
            log += QString(metaEnum.key(category)) + ": " + avg + " | ";
            callsLog += QString(metaEnum.key(category)) + ": " + QString::number(callCount) + " | ";
            m_logCount[category] = 0;
            m_log[category] = 0;
        }
        m_frameCount = 0;
        qDebug() << qPrintable("TIME: " + log);
        //qDebug() << qPrintable("CALLS:" + callsLog);
        //exit(0);
    }

private:
    QMap<QCPerfCategory, qint64> m_logStart;
    QMap<QCPerfCategory, qint64> m_log;
    QMap<QCPerfCategory, int> m_logCount;
    int m_frameCount = 0;
    QElapsedTimer m_perfTimer;
    QTimer m_loggingTimer;
};
#endif // QCPAINTER_PERF_DEBUG


// Length proportional to radius of a cubic bezier handle for 90deg arcs.
const float KAPPA90 = 0.5522847498f;
const float COMP_KAPPA90 = 1.0f - KAPPA90;

// Returns true if the distance between points (x1, y1) and (x2, y2)
// is less than tol, so they can be considered to be equal.
inline constexpr bool pointsEquals(float x1, float y1, float x2, float y2, float tol = 0.01f) noexcept
{
    float dx = x2 - x1;
    float dy = y2 - y1;
    return (dx * dx) + (dy * dy) < (tol * tol);
}

// Normalizes point (x, y) and returns the length.
inline float normalizePoint(float *x, float *y) noexcept
{
    float length = std::sqrt((*x)*(*x) + (*y)*(*y));
    if (length > 1e-6f) {
        const float invDist = 1.0f / length;
        *x *= invDist;
        *y *= invDist;
    }
    return length;
}

// Calculates cross product of (dx0, dy0) and (dx1, dy1).
inline constexpr float crossProduct(float dx0, float dy0, float dx1, float dy1) noexcept
{
    return (dx1 * dy0) - (dx0 * dy1);
}

// Returns true if point (x, y) distance from segment (px, py) - (qx, qy)
// is less than tol, so point can be condered to be inside the segment.
inline constexpr bool pointInSegment(float x, float y, float px, float py, float qx, float qy, float tol = 0.01f) noexcept
{
    float pqx = qx - px;
    float pqy = qy - py;
    float dx = x - px;
    float dy = y - py;
    float d = pqx * pqx + pqy * pqy;
    float t = pqx * dx + pqy * dy;
    if (d > 0)
        t /= d;
    t = qBound(0.0f, t, 1.0f);
    dx = px + t * pqx - x;
    dy = py + t * pqy - y;
    return (dx * dx) + (dy * dy) < (tol * tol);
}

// Returns sign (1.0 or -1.0) of the (a).
inline constexpr float sign(float a) noexcept
{
    return a >= 0.0f ? 1.0f : -1.0f;
}

// The maximum stroke width in device pixels
inline constexpr float QCPAINTER_MAX_STROKE_WIDTH = 1000.0f;

// Returns the scale that the geometry of a cached stroke is made for, when it
// has parts sized in device pixels: scale rounded to a power of two. At other
// scales those parts are up to sqrt(2) times too wide or narrow.
inline float quantizedScale(float scale) noexcept
{
    return scale > 0.0f ? std::exp2(std::round(std::log2(scale))) : 0.0f;
}

// Returns the average scaling and shearing factor
// in vertically and horizontally of the transform.
inline float getAverageScale(const QTransform &transform) noexcept
{
    const float m1 = transform.m11();
    const float m2 = transform.m21();
    const float m3 = transform.m12();
    const float m4 = transform.m22();
    const float sx = std::sqrt(m1 * m1 + m2 * m2);
    const float sy = std::sqrt(m3 * m3 + m4 * m4);
    return (sx + sy) * 0.5f;
}

// Returns the amount of divisions a round curve at
// line width r and resolution of tol requires.
inline int curveDivs(float r, float tol = 0.25f)
{
    float da = std::acos(r / (r + tol)) * 2.0f;
    return std::max(2, (int)ceilf(float(M_PI) / da));
}

namespace QCanvasPainterDebugCounterUtils {

void fillDebugCounters(QVariantMap *dst, const QCDebugCounters &src);

} // namespace QQCanvasPainterDebugCounterUtils

QT_END_NAMESPACE

#endif // QCPAINTERENGINEUTILS_P_H
