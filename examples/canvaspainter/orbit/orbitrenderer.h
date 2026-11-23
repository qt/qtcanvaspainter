// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

#ifndef ORBITRENDERER_H
#define ORBITRENDERER_H

#include <QCanvasPainter>
#include <QCanvasPainterItemRenderer>
#include <QCanvasPath>
#include <QFont>
#include <QHash>

#include "orbitstate.h"

#include "circlebarbrush.h"
#include "dotfillbrush.h"
#include "liquidbarbrush.h"
#include "nebulabrush.h"
#include "nodelinkbrush.h"
#include "nodeorbbrush.h"
#include "pulselinebrush.h"
#include "watchfacebrush.h"

class OrbitRenderer : public QCanvasPainterItemRenderer
{
public:
    void initializeResources(QCanvasPainter *painter) override;
    void synchronizeData(QCanvasPainterItem *item) override;
    void paint(QCanvasPainter *painter) override;

private:
    using TextAlign = QCanvasPainter::TextAlign;
    // The hover focus of the panels, then of the header
    enum FocusSlot { TitleFocus = OrbitState::PanelCount, FpsFocus, FocusSlotCount };
    void animate();
    template <typename Content>
    void surface(const QRectF &rect, qreal radius, qreal highlight, qreal focus, Content content,
                 qreal opacity = 1, bool modal = false);
    void text(const QString &s, qreal x, qreal y, qreal size, QColor color, bool bold = false,
              TextAlign align = TextAlign::Left);
    QColor ink(int alpha = 255) const;
    QColor accent() const;
    // A theme color, a little deeper on the light background
    QColor color(QRgb rgb, int darker = 130) const;
    void drawBackground();
    void drawImageBackground(const QRectF &all);
    void drawNebula(const QRectF &all);
    void drawHeader();
    void drawPanel(int index);
    void drawLineChart(const QRectF &a, bool compact);
    void drawWatch(const QRectF &a);
    void drawClock(QPointF center, qreal radius);
    void drawActivity(QPointF center, qreal size);
    struct Ring {
        QPointF center;
        qreal radius = 100; // of the middle of the bars
        qreal thickness = 10;
        qreal startAngle = 0; // radians, clockwise from the right
        qreal spanAngle = Tau;
        int bars = 20;
        qreal value = 0;
        qreal distribution = 0.5;
        qreal smoothness = 1;
        qreal glowSize = 0; // 0 no glow
        bool stars = true; // In the glow
        qreal glowBloom = 1;
        QColor color1, color2, glowColor = Qt::transparent;
    };
    void drawRing(const Ring &ring);
    void drawBarChart(const QRectF &a, bool compact);
    void drawNetwork(const QRectF &a, const QPointF &panelPos, bool compact);
    void drawDock();
    void drawIcon(OrbitState::Button icon, QPointF c, bool active);
    void drawView();
    QColor warningColor() const;
    void drawWarning(qreal amount);
    void drawWarningIcon(const QRectF &rect, qreal pulse);
    void gridLines(const QRectF &a, int lines);

    QCanvasPainter *m_painter = nullptr;
    OrbitState m_state;
    // Grayscale backgrounds, tinted with the colors of the theme
    QCanvasImage m_backgroundDark;
    QCanvasImage m_backgroundLight;
    NebulaBrush m_nebula;
    PulseLineBrush m_pulseLine;
    DotFillBrush m_dotFill;
    LiquidBarBrush m_liquidBar;
    NodeLinkBrush m_nodeLink;
    NodeOrbBrush m_nodeOrb;
    WatchFaceBrush m_watchFace;
    CircleBarBrush m_circleBar;
    // By pixel size and weight
    QHash<int, QFont> m_fonts;
    // The minor ticks of the clock, built for the radius
    QCanvasPath m_minorTicks;
    qreal m_minorTicksRadius = 0;
    int m_frames = 0;
    int m_fps = 0; // 0 until measured, also after a pause in the rendering
    qreal m_fpsStart = 0;
    qreal m_lastNow = 0;
    qreal m_dt = 0;
    // The eased highlight of the nodes
    QList<qreal> m_nodeHighlight;
    // The eased directions of the connectors, two for each link
    QList<QPointF> m_connectors;
    QList<QPointF> m_nodePositions;
    // The pointer's push on the galaxy
    qreal m_pointerAmount = 0;
    QPointF m_pointer;
    // Fades the galaxy in and out when the background effects are toggled
    qreal m_backgroundAmount = -1;
    // Opens and closes the warning dialog
    qreal m_warningAmount = 0;
    std::array<qreal, FocusSlotCount> m_focus = {};
};

#endif // ORBITRENDERER_H
