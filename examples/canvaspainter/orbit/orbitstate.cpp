// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

#include "orbitstate.h"
#include <algorithm>
#include <cmath>

qreal easeInOut(qreal t)
{
    t = std::clamp(t, qreal(0), qreal(1));
    return t < 0.5 ? 4 * t * t * t : 1 - std::pow(-2 * t + 2, 3) / 2;
}

static QRectF lerpRect(const QRectF &a, const QRectF &b, qreal t)
{
    return QRectF(a.x() + (b.x() - a.x()) * t, a.y() + (b.y() - a.y()) * t,
                  a.width() + (b.width() - a.width()) * t, a.height() + (b.height() - a.height()) * t);
}

QColor mixColor(const QColor &a, const QColor &b, qreal t)
{
    return QColor::fromRgbF(a.redF() + (b.redF() - a.redF()) * t, a.greenF() + (b.greenF() - a.greenF()) * t,
                            a.blueF() + (b.blueF() - a.blueF()) * t, a.alphaF() + (b.alphaF() - a.alphaF()) * t);
}

// --- Color themes

static const ColorTheme Themes[] = {
    { "Ember", 0xd9480f, 0xffb454, 0x2b1d18,
      { 0xfffaf3, 0xefe0cf }, { 0x2c1b14, 0x0b0605 },
      0xf8f1ea, 0x1a1312,
      { 0xff8a3d, 0xffb454, 0xff5e62, 0xffd479, 0xe8590c, 0xffc2a1 },
      { 0xffb454, 0xff6b6b, 0xffe08a },
      { 0xffd479, 0xff8a3d, 0xe0525c },
      { 0xffd479, 0xff5e62 },
      { 0x5a2335, 0xa8344a, 0xf0645a, 0xff9f45, 0xffe08a } },
    { "Jade", 0x16a34a, 0x5ff28a, 0x13241e,
      { 0xfbfffc, 0xd5eadf }, { 0x0f2a24, 0x030a08 },
      0xedf4f0, 0x0f1715,
      { 0x41cd52, 0x2cde85, 0x27c6f2, 0xa3e635, 0x14b8a6, 0xd9fbe6 },
      { 0x5ff28a, 0x38d0f5, 0xd4f55a },
      { 0xa3e635, 0x2cde85, 0x14b8a6 },
      { 0xbef264, 0x14b8a6 },
      { 0x0b4f63, 0x0e8a84, 0x2cde85, 0xa3e635, 0xf4f27a } },
    { "Nebula", 0x8b3dff, 0xd29bff, 0x241a33,
      { 0xfffaff, 0xe4daf2 }, { 0x26133b, 0x07040d },
      0xf3eff8, 0x16111f,
      { 0xc084fc, 0xf472b6, 0x818cf8, 0xe879f9, 0xfda4af, 0xa78bfa },
      { 0xd29bff, 0xff7ac6, 0x8fa8ff },
      { 0xf0abfc, 0xa78bfa, 0xf472b6 },
      { 0x8fa8ff, 0xf472b6 },
      { 0x3b1a7a, 0x7c3aed, 0xc084fc, 0xf472b6, 0xfde68a } },
    { "Aurora", 0x0a84ff, 0x5ef2ff, 0x1a2234,
      { 0xffffff, 0xd6deee }, { 0x18223e, 0x05080f },
      0xeef1f6, 0x121826,
      { 0x27c6f2, 0x8b5cf6, 0xff4d8d, 0x2cde85, 0xffb020, 0x5ef2ff },
      { 0x5ef2ff, 0xff6bd5, 0xffd36b },
      { 0x78ffaa, 0x5aaaff, 0xff8c78 },
      { 0x5ad2ff, 0xa066ff },
      { 0x285ac8, 0x3cc8ff, 0x8cffaa, 0xffdc5a, 0xff5aaa } },
};

QSpan<const ColorTheme> themes()
{
    return Themes;
}

const ColorTheme &theme(int i)
{
    return Themes[std::clamp(i, 0, int(std::size(Themes)) - 1)];
}

static constexpr qreal LayoutDuration = 0.7;
static constexpr qreal LayoutStagger = 0.05; // Makes the motion feel more fluid

QRectF OrbitState::animatedRect(int i, qreal now) const
{
    const qreal t = easeInOut((now - animStart - LayoutStagger * i) / LayoutDuration);
    return lerpRect(panels[i].from, panels[i].to, t);
}

// --- Geometry

QRectF titleRect() { return QRectF(50, 50, 380, 72); }
QRectF fpsRect() { return QRectF(1450 - 300, 50, 300, 72); }

// Compact panels get smaller titles and fewer details
qreal panelScale(qreal w, qreal h)
{
    return std::clamp(std::min(w / 600.0, h / 360.0), 0.72, 1.0);
}

// The area of the chart in a panel of the size, below the title
QRectF contentArea(qreal w, qreal h)
{
    const qreal k = panelScale(w, h);
    return QRectF(28 * k, 70 * k, w - 56 * k, h - 98 * k);
}

// --- Network

static constexpr int NetworkColumns = 10;
static constexpr int NetworkRows = 5;

QPointF sideDirection(OrbitState::Side side)
{
    static const QPointF directions[] = { { 1, 0 }, { 0, 1 }, { -1, 0 }, { 0, -1 } };
    return directions[side];
}

// Nodes on a jittered grid, each linked to its neighbors from one to four sides
void OrbitState::makeNetwork(QList<Node> &nodes, QList<Link> &links)
{
    quint32 seed = 2026;
    auto random = [&seed]() {
        seed = seed * 1664525u + 1013904223u;
        return (seed >> 8) / qreal(1 << 24);
    };
    nodes.clear();
    links.clear();
    // In cells while linking, relative to the area in the end
    for (int r = 0; r < NetworkRows; ++r) {
        for (int c = 0; c < NetworkColumns; ++c) {
            Node node;
            node.base = QPointF(c + 0.5 + (random() - 0.5) * 0.5, r + 0.5 + (random() - 0.5) * 0.5);
            node.phase1 = random() * Tau;
            node.phase2 = random() * Tau;
            node.speed = 0.7 + 0.6 * random();
            node.size = int(random() * 3);
            nodes.append(node);
        }
    }
    const int count = nodes.size();
    QList<int> wanted(count), degree(count, 0);
    QList<std::array<bool, 4>> used(count, { false, false, false, false });
    for (int &w : wanted)
        w = 1 + int(random() * 4);
    // A free side facing the direction or next to it, or -1
    auto freeSide = [&](int node, QPointF direction) {
        const qreal a = std::atan2(direction.y(), direction.x()) / (Tau / 4);
        const int side = int(std::lround(a)) & 3;
        const int near = (a > std::round(a) ? side + 1 : side + 3) & 3;
        const int far = (near == ((side + 1) & 3) ? side + 3 : side + 1) & 3;
        for (int s : { side, near, far }) {
            if (!used[node][s])
                return s;
        }
        return -1;
    };
    auto link = [&](int a, int b) {
        const QPointF d = nodes[b].base - nodes[a].base;
        const int sa = freeSide(a, d), sb = freeSide(b, -d);
        if (sa < 0 || sb < 0)
            return;
        used[a][sa] = used[b][sb] = true;
        ++degree[a];
        ++degree[b];
        links.append({ a, b, Side(sa), Side(sb) });
    };
    // The neighbors, about the nearest first
    struct Pair { int a, b; qreal distance; };
    QList<Pair> pairs;
    for (int a = 0; a < count; ++a) {
        for (int b = a + 1; b < count; ++b) {
            const QPointF d = nodes[b].base - nodes[a].base;
            const qreal distance = std::hypot(d.x(), d.y());
            if (distance < 1.7)
                pairs.append({ a, b, distance * (0.85 + 0.3 * random()) });
        }
    }
    std::sort(pairs.begin(), pairs.end(), [](const Pair &x, const Pair &y) { return x.distance < y.distance; });
    for (const Pair &pair : pairs) {
        if (degree[pair.a] < wanted[pair.a] && degree[pair.b] < wanted[pair.b])
            link(pair.a, pair.b);
    }
    // Every node gets at least one link
    for (const Pair &pair : pairs) {
        if (degree[pair.a] == 0 || degree[pair.b] == 0)
            link(pair.a, pair.b);
    }
    for (Node &node : nodes)
        node.base = QPointF(node.base.x() / NetworkColumns, node.base.y() / NetworkRows);
}

QRectF OrbitState::networkArea() const
{
    for (int i = 0; i < panels.size(); ++i) {
        if (panels[i].kind == Panel::Network) {
            const QRectF rect = animatedRect(i, now);
            return contentArea(rect.width(), rect.height()).translated(rect.topLeft());
        }
    }
    return {};
}

// The nodes and the links grow with the panel
qreal networkScale(const QRectF &area)
{
    return std::clamp(std::min(area.width() / 640, area.height() / 340), 0.55, 1.4);
}

qreal OrbitState::nodeRadius(int i, const QRectF &area) const
{
    static const qreal sizes[] = { 13, 16, 20 };
    return sizes[nodes[i].size] * networkScale(area);
}

QPointF OrbitState::nodePosition(int i, const QRectF &area, bool keepInside) const
{
    QPointF pos;
    if (i == dragNode) {
        pos = pointer - dragGrab;
    } else {
        const Node &node = nodes[i];
        const qreal t = time * node.speed;
        const QPointF wander(0.2 / NetworkColumns * std::sin(t * 0.23 + node.phase1),
                             0.2 / NetworkRows * std::cos(t * 0.19 + node.phase2));
        const QPointF relative = node.base + node.offset + wander;
        pos = area.topLeft() + QPointF(relative.x() * area.width(), relative.y() * area.height());
    }
    if (!keepInside)
        return pos;
    // Also the dragged nodes, with room for the connectors and the highlight
    const qreal margin = nodeRadius(i, area) * 1.2 + 6;
    return QPointF(std::clamp(pos.x(), area.left() + margin, std::max(area.left() + margin, area.right() - margin)),
                   std::clamp(pos.y(), area.top() + margin, std::max(area.top() + margin, area.bottom() - margin)));
}

int OrbitState::nodeAt(QPointF design) const
{
    const QRectF area = networkArea();
    if (!area.contains(design))
        return -1;
    // The topmost, drawn last
    for (int i = nodes.size() - 1; i >= 0; --i) {
        const QPointF d = design - nodePosition(i, area);
        const qreal r = nodeRadius(i, area) + 3;
        if (d.x() * d.x() + d.y() * d.y() < r * r)
            return i;
    }
    return -1;
}
