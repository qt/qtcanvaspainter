// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

#include "orbititem.h"
#include "orbitrenderer.h"
#include <QCursor>
#include <QMouseEvent>
#include <algorithm>

static constexpr qreal ButtonSize = 84;
static constexpr qreal ButtonGap = 26;
static constexpr qreal SeparatorGap = 60;
static constexpr QRectF ChartsRect(50, 150, 1400, 780);

QRectF OrbitItem::buttonRect(OrbitState::Button button)
{
    const qreal total = 3 * ButtonSize + ButtonGap + SeparatorGap;
    const qreal x0 = (OrbitDesignSize.width() - total) / 2;
    const qreal x = button == OrbitState::ShuffleButton
            ? x0 + 2 * ButtonSize + ButtonGap + SeparatorGap
            : x0 + button * (ButtonSize + ButtonGap);
    return QRectF(x, 960, ButtonSize, ButtonSize);
}

// The warning dialog in the middle of the view, and its button
QRectF OrbitItem::dialogRect()
{
    const QSizeF size(660, 330);
    return QRectF(QPointF((OrbitDesignSize.width() - size.width()) / 2,
                          (OrbitDesignSize.height() - size.height()) / 2), size);
}

QRectF OrbitItem::dialogButtonRect()
{
    const QRectF d = dialogRect();
    return QRectF(d.right() - 46 - 220, d.bottom() - 46 - 62, 220, 62);
}

QRectF OrbitItem::separatorRect()
{
    const QRectF left = buttonRect(OrbitState::FocusButton);
    return QRectF(left.right() + SeparatorGap / 2 - 3, left.top() + 12, 6, ButtonSize - 24);
}

OrbitItem::OrbitItem(QQuickItem *parent)
    : QCanvasPainterItem(parent)
{
    updateFillColor();
    setAcceptedMouseButtons(Qt::LeftButton);
    setAcceptHoverEvents(true);
    m_clock.start();
    m_state.panels = {
        { OrbitState::Panel::Line, QStringLiteral("Telemetry") },
        { OrbitState::Panel::Watch, QStringLiteral("Crew") },
        { OrbitState::Panel::Bars, QStringLiteral("Power cells") },
        { OrbitState::Panel::Network, QStringLiteral("Constellation") },
    };
    OrbitState::makeNetwork(m_state.nodes, m_state.links);
    layout(false);
}

void OrbitItem::press(OrbitState::Button button)
{
    switch (button) {
    case OrbitState::GridButton:
        m_state.mode = OrbitState::Mode::Grid;
        break;
    case OrbitState::FocusButton:
        m_state.mode = OrbitState::Mode::Focus;
        break;
    case OrbitState::ShuffleButton:
        std::rotate(m_state.order.begin(), m_state.order.begin() + 1, m_state.order.end());
        break;
    default:
        return;
    }
    layout(true);
    update();
}

void OrbitItem::setDark(qreal dark)
{
    if (qFuzzyCompare(m_state.dark, dark))
        return;
    m_state.dark = dark;
    updateFillColor();
    emit darkChanged();
    update();
}

void OrbitItem::setBackgroundEffects(bool enabled)
{
    if (m_state.backgroundEffects == enabled)
        return;
    m_state.backgroundEffects = enabled;
    emit effectsChanged();
    update();
}

void OrbitItem::setBrushEffects(bool enabled)
{
    if (m_state.brushEffects == enabled)
        return;
    m_state.brushEffects = enabled;
    emit effectsChanged();
    update();
}

void OrbitItem::updateTime()
{
    m_state.now = m_clock.elapsed() / 1000.0;
    m_state.time = m_state.now;
}

void OrbitItem::updateFillColor()
{
    const ColorTheme &t = theme(m_state.colorTheme);
    setFillColor(mixColor(QColor(t.bgLight[1]), QColor(t.bgDark[1]), m_state.dark));
}

void OrbitItem::setColorTheme(int colorTheme)
{
    colorTheme = std::clamp(colorTheme, 0, int(themes().size()) - 1);
    if (m_state.colorTheme == colorTheme)
        return;
    m_state.colorTheme = colorTheme;
    updateFillColor();
    emit colorThemeChanged();
    update();
}

void OrbitItem::setWarningOpen(bool open)
{
    if (m_state.warningOpen == open)
        return;
    m_state.warningOpen = open;
    m_state.dialogButtonPressed = false;
    m_state.dialogButtonHover = open && m_state.pointerInside && dialogButtonRect().contains(m_state.pointer);
    if (open)
        m_state.hoverButton = OrbitState::NoButton;
    release();
    updateCursor();
    emit warningOpenChanged();
    update();
}

QStringList OrbitItem::colorThemes() const
{
    QStringList names;
    for (const ColorTheme &t : themes())
        names.append(QLatin1StringView(t.name));
    return names;
}

QVariantMap OrbitItem::themeColors() const
{
    const ColorTheme &t = theme(m_state.colorTheme);
    return {
        { QStringLiteral("lightAccent"), QColor(t.accentLight) },
        { QStringLiteral("darkAccent"), QColor(t.accentDark) },
        { QStringLiteral("lightText"), QColor(t.inkLight) },
        { QStringLiteral("lightWindow"), QColor(t.windowLight) },
        { QStringLiteral("darkWindow"), QColor(t.windowDark) },
    };
}

QPointF OrbitItem::toDesign(QPointF itemPos) const
{
    const qreal scale = std::min(width() / OrbitDesignSize.width(), height() / OrbitDesignSize.height());
    const QPointF offset((width() - OrbitDesignSize.width() * scale) / 2,
                         (height() - OrbitDesignSize.height() * scale) / 2);
    return (itemPos - offset) / scale;
}

void OrbitItem::setPointer(QPointF itemPos)
{
    m_state.pointer = toDesign(itemPos);
    m_state.pointerInside = true;
    m_state.hoverButton = OrbitState::NoButton;
    // The dialog is modal, only its button reacts
    m_state.dialogButtonHover = m_state.warningOpen && dialogButtonRect().contains(m_state.pointer);
    for (int b = 0; b < OrbitState::ButtonCount && !m_state.warningOpen; ++b) {
        if (buttonRect(OrbitState::Button(b)).contains(m_state.pointer))
            m_state.hoverButton = OrbitState::Button(b);
    }
    updateCursor();
    update();
}

// A hand over the nodes, which can be moved
void OrbitItem::updateCursor()
{
    updateTime();
    if (m_state.warningOpen) {
        if (m_state.dialogButtonHover)
            setCursor(Qt::PointingHandCursor);
        else
            unsetCursor();
    } else if (m_state.dragNode >= 0) {
        setCursor(Qt::ClosedHandCursor);
    } else if (m_state.pointerInside && m_state.nodeAt(m_state.pointer) >= 0)
        setCursor(Qt::OpenHandCursor);
    else
        unsetCursor();
}

void OrbitItem::mousePressEvent(QMouseEvent *event)
{
    setPointer(event->position());
    if (m_state.warningOpen) {
        m_state.dialogButtonPressed = m_state.dialogButtonHover;
        return;
    }
    if (m_state.hoverButton != OrbitState::NoButton) {
        m_state.pressedButton = m_state.hoverButton;
        press(m_state.pressedButton);
        return;
    }
    // Grab the node under the pointer
    updateTime();
    const int node = m_state.nodeAt(m_state.pointer);
    if (node >= 0) {
        m_state.dragGrab = m_state.pointer - m_state.nodePosition(node, m_state.networkArea());
        m_state.dragNode = node;
        updateCursor();
    }
}

void OrbitItem::mouseMoveEvent(QMouseEvent *event)
{
    setPointer(event->position());
}

void OrbitItem::mouseReleaseEvent(QMouseEvent *event)
{
    m_state.pointer = toDesign(event->position());
    const bool acknowledged = m_state.dialogButtonPressed && dialogButtonRect().contains(m_state.pointer);
    m_state.dialogButtonPressed = false;
    release();
    setPointer(event->position());
    if (acknowledged)
        setWarningOpen(false);
}

void OrbitItem::mouseUngrabEvent()
{
    release();
    updateCursor();
    update();
}

// Ends the press. A dragged node stays where it was dropped, and wanders on.
void OrbitItem::release()
{
    m_state.pressedButton = OrbitState::NoButton;
    const int node = m_state.dragNode;
    if (node < 0)
        return;
    updateTime();
    const QRectF area = m_state.networkArea();
    const QPointF dropped = m_state.nodePosition(node, area);
    m_state.dragNode = -1;
    const QPointF d = dropped - m_state.nodePosition(node, area, false);
    m_state.nodes[node].offset += QPointF(d.x() / area.width(), d.y() / area.height());
}

void OrbitItem::hoverEnterEvent(QHoverEvent *event)
{
    setPointer(event->position());
}

void OrbitItem::hoverMoveEvent(QHoverEvent *event)
{
    setPointer(event->position());
}

void OrbitItem::hoverLeaveEvent(QHoverEvent *)
{
    m_state.pointerInside = false;
    m_state.hoverButton = OrbitState::NoButton;
    m_state.dialogButtonHover = false;
    updateCursor();
    update();
}

// The target rects of the panels for the current mode
void OrbitItem::layout(bool animated)
{
    const QRectF charts = ChartsRect;
    const qreal gap = 30;
    QRectF targets[OrbitState::PanelCount];
    if (m_state.mode == OrbitState::Mode::Grid) {
        const qreal cw = (charts.width() - gap) / 2, ch = (charts.height() - gap) / 2;
        for (int i = 0; i < OrbitState::PanelCount; ++i)
            targets[i] = QRectF(charts.x() + (i % 2) * (cw + gap), charts.y() + (i / 2) * (ch + gap), cw, ch);
    } else {
        const qreal sideW = 380;
        const qreal sh = (charts.height() - 2 * gap) / 3;
        // The first slot is large, the others are in a column on the right
        targets[0] = QRectF(charts.x(), charts.y(), charts.width() - sideW - gap, charts.height());
        for (int i = 1; i < OrbitState::PanelCount; ++i)
            targets[i] = QRectF(charts.right() - sideW, charts.y() + (i - 1) * (sh + gap), sideW, sh);
    }
    const qreal now = m_clock.elapsed() / 1000.0;
    for (int i = 0; i < m_state.panels.size(); ++i) {
        OrbitState::Panel &panel = m_state.panels[i];
        const QRectF to = targets[m_state.order[i]];
        // Start from where the panel is now, also in the middle of an animation
        panel.from = animated ? m_state.animatedRect(i, now) : to;
        panel.to = to;
    }
    m_state.animStart = now;
}

QCanvasPainterItemRenderer *OrbitItem::createItemRenderer() const
{
    return new OrbitRenderer;
}
