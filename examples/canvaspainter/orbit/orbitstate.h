// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

#ifndef ORBITSTATE_H
#define ORBITSTATE_H

#include <QColor>
#include <QList>
#include <QRectF>
#include <QSizeF>
#include <QSpan>
#include <QString>
#include <array>

// The scene, copied from the item to the renderer
struct OrbitState
{
    static constexpr int PanelCount = 4;
    struct Panel {
        enum Kind { Line, Watch, Bars, Network };
        Kind kind;
        QString title;
        QRectF rect, from, to;
    };
    enum class Mode { Grid, Focus }; // Focus enlarges the first slot
    enum Button { NoButton = -1, GridButton, FocusButton, ShuffleButton, ButtonCount };
    QList<Panel> panels;
    qreal dark = 1; // 0 light, 1 dark, animated in between
    int colorTheme = 0;
    // The galaxy of a custom brush, or the background image
    bool backgroundEffects = true;
    // The dynamic custom brushes of the panels, or plain colors and gradients
    bool brushEffects = true;
    Mode mode = Mode::Grid;
    std::array<int, PanelCount> order = { 0, 1, 2, 3 }; // chart -> layout slot
    Button hoverButton = NoButton;
    Button pressedButton = NoButton;
    // The warning dialog, modal over the view
    bool warningOpen = false;
    bool dialogButtonHover = false;
    bool dialogButtonPressed = false;
    QPointF pointer; // design coordinates
    bool pointerInside = false;
    qreal animStart = -10;
    qreal now = 0; // seconds, for the layout and the hover animations
    qreal time = 0; // seconds, for the charts
    QRectF animatedRect(int panel, qreal now) const;

    // The node graph, relative to its area in the network panel
    struct Node {
        QPointF base;
        QPointF offset; // Where the user has moved the node
        qreal phase1 = 0, phase2 = 0, speed = 1;
        int size = 0; // 0 small, 1 medium, 2 large, also the color
    };
    enum Side { Right, Down, Left, Up }; // The connectors of a node
    struct Link {
        int a, b;
        Side sideA, sideB;
    };
    QList<Node> nodes;
    QList<Link> links;
    int dragNode = -1;
    QPointF dragGrab; // From the node to the pointer
    static void makeNetwork(QList<Node> &nodes, QList<Link> &links);
    // The area of the nodes, in design coordinates, at now
    QRectF networkArea() const;
    qreal nodeRadius(int node, const QRectF &area) const;
    // In design coordinates, kept inside the area
    QPointF nodePosition(int node, const QRectF &area, bool keepInside = true) const;
    int nodeAt(QPointF design) const;
};

inline constexpr qreal Tau = 6.283185307179586;

// The main view is designed for this size, and scaled to the item
inline constexpr QSizeF OrbitDesignSize(1500, 1080);

struct ColorTheme
{
    const char *name;
    QRgb accentLight, accentDark;
    QRgb inkLight; // text on the light background
    QRgb bgLight[2], bgDark[2]; // center, edge
    QRgb windowLight, windowDark; // the Qt Quick Controls
    QRgb particles[6];
    QRgb lines[3];
    QRgb areas[3];
    QRgb bars[2];
    QRgb ramp[5]; // the steps ring, calm to busy
};

QSpan<const ColorTheme> themes();
const ColorTheme &theme(int i);

qreal easeInOut(qreal t);
QColor mixColor(const QColor &a, const QColor &b, qreal t);

// Geometry shared by the item and the renderer, design coordinates
QRectF titleRect();
QRectF fpsRect();
qreal panelScale(qreal w, qreal h);
QRectF contentArea(qreal w, qreal h);
QPointF sideDirection(OrbitState::Side side);
qreal networkScale(const QRectF &area);

#endif // ORBITSTATE_H
