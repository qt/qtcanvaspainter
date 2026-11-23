// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

#include "orbitrenderer.h"
#include "orbititem.h"
#include <QCanvasBoxShadow>
#include <QCanvasLinearGradient>
#include <QCanvasRadialGradient>
#include <QImage>
#include <QTime>
#include <QtMath>
#include <QVector3D>
#include <algorithm>
#include <cmath>

// Eases the value towards the target
static void ease(qreal &value, qreal target, qreal amount)
{
    value += (target - value) * amount;
    if (std::abs(target - value) < 0.002)
        value = target;
}

void OrbitRenderer::initializeResources(QCanvasPainter *painter)
{
    // The animation time of the brushes advances while they are drawn. The
    // FrameAnimation in Main.qml requests the frames, also for the charts
    // drawn without the brushes.
    for (QCanvasCustomBrush *brush : std::initializer_list<QCanvasCustomBrush *>{
                 &m_nebula, &m_pulseLine, &m_dotFill, &m_liquidBar, &m_watchFace, &m_circleBar,
                 &m_nodeLink, &m_nodeOrb })
        brush->setAnimationRunning(true);
    m_backgroundDark = painter->addImage(QImage(QStringLiteral(":/images/background_dark_bw.webp")));
    m_backgroundLight = painter->addImage(QImage(QStringLiteral(":/images/background_light_bw.webp")));
    // Tiling textures for the gas of the galaxy, and the stars of the rings
    m_nebula.setClouds(painter->addImage(QImage(QStringLiteral(":/images/clouds.webp")),
                                         QCanvasPainter::ImageFlag::Repeat));
    m_nebula.setFog(painter->addImage(QImage(QStringLiteral(":/images/fog.webp")),
                                      QCanvasPainter::ImageFlag::Repeat));
    m_circleBar.setRain(painter->addImage(QImage(QStringLiteral(":/images/rain.webp")),
                                          QCanvasPainter::ImageFlag::Repeat));
}

//! [sync]
void OrbitRenderer::synchronizeData(QCanvasPainterItem *item)
{
    auto *orbitItem = static_cast<OrbitItem *>(item);
    orbitItem->updateTime();
    m_state = orbitItem->m_state;
}
//! [sync]

void OrbitRenderer::animate()
{
    for (int i = 0; i < m_state.panels.size(); ++i)
        m_state.panels[i].rect = m_state.animatedRect(i, m_state.now);

    const qreal elapsed = m_state.now - m_lastNow;
    if (elapsed > 0.5) { // A pause, for example while the window was hidden
        m_fps = 0;
        m_frames = 0;
        m_fpsStart = m_state.now;
    }
    // Ease the pointer and the hover focus, independent of the frame rate
    const qreal dt = std::clamp(elapsed, qreal(0), qreal(0.1));
    m_lastNow = m_state.now;
    m_dt = dt;
    const qreal background = m_state.backgroundEffects ? 1.0 : 0.0;
    if (m_backgroundAmount < 0)
        m_backgroundAmount = background; // No fade at the start
    ease(m_backgroundAmount, background, 1 - std::exp(-dt * 6));
    ease(m_pointerAmount, m_state.pointerInside ? 1.0 : 0.0, 1 - std::exp(-dt * 9));
    ease(m_warningAmount, m_state.warningOpen ? 1.0 : 0.0, 1 - std::exp(-dt * 7));
    if (m_state.pointerInside)
        m_pointer += (m_state.pointer - m_pointer) * (m_pointerAmount < 0.01 ? 1.0 : 1 - std::exp(-dt * 14));

    int hovered = -1;
    if (m_state.pointerInside) {
        if (titleRect().contains(m_state.pointer))
            hovered = TitleFocus;
        else if (fpsRect().contains(m_state.pointer))
            hovered = FpsFocus;
        for (int i = 0; i < m_state.panels.size(); ++i) {
            if (m_state.panels[i].rect.contains(m_state.pointer))
                hovered = i;
        }
    }
    for (int i = 0; i < int(m_focus.size()); ++i)
        ease(m_focus[i], i == hovered ? 1.0 : 0.0, 1 - std::exp(-dt * 12));
}

QColor OrbitRenderer::ink(int alpha) const
{
    QColor c = mixColor(QColor(theme(m_state.colorTheme).inkLight), QColor(255, 255, 255), m_state.dark);
    c.setAlpha(alpha);
    return c;
}

QColor OrbitRenderer::accent() const
{
    const ColorTheme &t = theme(m_state.colorTheme);
    return mixColor(QColor(t.accentLight), QColor(t.accentDark), m_state.dark);
}

QColor OrbitRenderer::color(QRgb rgb, int darker) const
{
    const QColor c(rgb);
    return mixColor(c.darker(darker), c, m_state.dark);
}

void OrbitRenderer::paint(QCanvasPainter *painter)
{
    m_painter = painter;
    animate();

    // The scene in design coordinates, scaled to fit
    const qreal w = width(), h = height();
    const qreal scale = std::min(w / OrbitDesignSize.width(), h / OrbitDesignSize.height());
    m_painter->translate((w - OrbitDesignSize.width() * scale) / 2,
                         (h - OrbitDesignSize.height() * scale) / 2);
    m_painter->scale(scale);

    drawView();
    const qreal dialog = m_warningAmount;
    if (dialog > 0) {
        // A shade over the view behind the dialog
        m_painter->setFillStyle(QColor(0, 0, 0, int(110 * dialog)));
        m_painter->fillRect(m_painter->getTransform().inverted().mapRect(QRectF(0, 0, w, h)));
    }
    if (dialog > 0.002)
        drawWarning(dialog);
}

void OrbitRenderer::drawView()
{
    drawBackground();
    drawHeader();
    for (int i = 0; i < m_state.panels.size(); ++i)
        drawPanel(i);
    drawDock();
}

QColor OrbitRenderer::warningColor() const
{
    return mixColor(QColor(214, 118, 0), QColor(255, 184, 48), m_state.dark);
}

// The warning dialog: a panel with an animated dashed frame, a pulsing icon
// and a button that closes it. It grows a little and fades in with amount.
void OrbitRenderer::drawWarning(qreal amount)
{
    const QRectF rect = OrbitItem::dialogRect();
    const QPointF center = rect.center();
    const qreal t = m_state.time;
    const QColor amber = warningColor();
    m_painter->save();
    const qreal grow = 0.9 + 0.1 * amount;
    m_painter->translate(center);
    m_painter->scale(grow);
    m_painter->translate(-center);
    surface(rect, 34, 0.25, 0.5, [&](qreal w, qreal h) {
        //! [dashes]
        // The frame, with the dashes running around it
        m_painter->save();
        const qreal dashes[] = { 16, 10 };
        m_painter->setLineDash(dashes);
        m_painter->setLineDashOffset(-t * 30);
        m_painter->setLineWidth(3);
        m_painter->setStrokeStyle(amber);
        m_painter->beginPath();
        m_painter->roundRect(QRectF(14, 14, w - 28, h - 28), 22);
        m_painter->stroke();
        m_painter->restore();
        //! [dashes]

        drawWarningIcon(QRectF(52, h / 2 - 96, 150, 150), 0.5 + 0.5 * std::sin(t * 3.4));

        const qreal x = 236;
        text(QStringLiteral("Meteor shower ahead"), x, 86, 34, ink(), true);
        text(QStringLiteral("Debris crosses the orbit of the station in four"), x, 138, 19, ink(190));
        text(QStringLiteral("minutes. Secure the panels before it arrives."), x, 166, 19, ink(190));

        const QRectF button = OrbitItem::dialogButtonRect().translated(-rect.topLeft());
        const qreal press = m_state.dialogButtonPressed ? 1.0 : m_state.dialogButtonHover ? 0.5 : 0.0;
        m_painter->setFillStyle(mixColor(amber, ink(), 0.15 * press));
        m_painter->beginPath();
        m_painter->roundRect(button, button.height() / 2);
        m_painter->fill();
        text(QStringLiteral("Acknowledge"), button.center().x(), button.center().y(), 22,
             mixColor(QColor(40, 24, 0), QColor(30, 18, 0), m_state.dark), true, TextAlign::Center);
    }, amount, true);
    m_painter->restore();
}

// A rounded triangle with an exclamation mark, in a glow that pulses
void OrbitRenderer::drawWarningIcon(const QRectF &rect, qreal pulse)
{
    const QColor amber = warningColor();
    const QPointF c = rect.center();
    m_painter->save();
    m_painter->translate(c);
    m_painter->scale((1 + 0.05 * pulse) * rect.width() / 150);
    QColor glow = amber;
    glow.setAlphaF(0.2 + 0.25 * pulse);
    QCanvasRadialGradient halo(0, 8, 30, 90 + 12 * pulse);
    halo.setColorAt(0, glow);
    glow.setAlpha(0);
    halo.setColorAt(1, glow);
    m_painter->setFillStyle(halo);
    m_painter->fillRect(-110, -102, 220, 220);
    QColor fill = amber;
    fill.setAlphaF(0.18);
    m_painter->setFillStyle(fill);
    m_painter->setStrokeStyle(amber);
    m_painter->setLineWidth(11);
    m_painter->setLineJoin(QCanvasPainter::LineJoin::Round);
    m_painter->beginPath();
    m_painter->moveTo(0, -58);
    m_painter->lineTo(64, 54);
    m_painter->lineTo(-64, 54);
    m_painter->closePath();
    m_painter->fill();
    m_painter->stroke();
    m_painter->setFillStyle(amber);
    m_painter->beginPath();
    m_painter->roundRect(-6.5, -24, 13, 50, 6.5);
    m_painter->circle(0, 40, 7.5);
    m_painter->fill();
    m_painter->restore();
}

// The background image, and the galaxy of the custom brush fading over it
void OrbitRenderer::drawBackground()
{
    const QTransform inv = m_painter->getTransform().inverted();
    const QRectF all = inv.mapRect(QRectF(0, 0, width(), height()));
    if (m_backgroundAmount < 1)
        drawImageBackground(all);
    if (m_backgroundAmount > 0) {
        m_painter->save();
        m_painter->setGlobalAlpha(m_backgroundAmount);
        drawNebula(all);
        m_painter->restore();
    }
}

// A grayscale image tinted with the colors of the theme, covering the view.
// The dark and the light image cross-fade with the theme.
void OrbitRenderer::drawImageBackground(const QRectF &all)
{
    const ColorTheme &th = theme(m_state.colorTheme);
    const qreal dark = m_state.dark;
    const QSizeF size = QSizeF(m_backgroundDark.width(), m_backgroundDark.height())
            .scaled(all.size(), Qt::KeepAspectRatioByExpanding);
    const QRectF rect(all.center() - QPointF(size.width(), size.height()) / 2, size);
    // The dark image glows in the accent color, the light one stays pale
    const QColor darkTint = mixColor(QColor(th.bgDark[0]).lighter(250), QColor(th.accentDark), 0.3);
    const QColor lightTint = mixColor(QColor(th.bgLight[1]), QColor(th.accentLight), 0.06);
    m_painter->save();
    if (dark < 1) {
        m_backgroundLight.setTintColor(lightTint);
        m_painter->drawImage(m_backgroundLight, rect);
    }
    if (dark > 0) {
        m_painter->setGlobalAlpha(dark);
        m_backgroundDark.setTintColor(darkTint);
        m_painter->drawImage(m_backgroundDark, rect);
    }
    m_painter->restore();
}

// The galaxy of the custom brush in one fill, pushed away by the pointer
void OrbitRenderer::drawNebula(const QRectF &all)
{
    const ColorTheme &th = theme(m_state.colorTheme);
    m_nebula.setCenter(QVector2D(OrbitDesignSize.width() / 2, OrbitDesignSize.height() / 2));
    m_nebula.setPointer(QVector3D(m_pointer.x(), m_pointer.y(), m_pointerAmount));
    m_nebula.setBackgroundCenter(mixColor(QColor(th.bgLight[0]), QColor(th.bgDark[0]), m_state.dark));
    m_nebula.setBackgroundEdge(mixColor(QColor(th.bgLight[1]), QColor(th.bgDark[1]), m_state.dark));
    m_nebula.setGas1(color(th.particles[0], 125));
    m_nebula.setGas2(color(th.particles[1], 125));
    m_nebula.setGas3(color(th.particles[2], 125));
    m_nebula.setGlow(accent());
    m_nebula.setDark(m_state.dark);
    //! [nebula]
    m_painter->setFillStyle(m_nebula);
    m_painter->fillRect(all);
    //! [nebula]
}

// Draws a panel over rect, with content() drawn on it in panel coordinates.
// The panel is translucent, unless it is modal.
template <typename Content>
void OrbitRenderer::surface(const QRectF &rect, qreal radius, qreal highlight, qreal focus, Content content,
                            qreal opacity, bool modal)
{
    if (rect.width() < 2 || rect.height() < 2)
        return;
    m_painter->save();
    m_painter->setGlobalAlpha(opacity);
    const ColorTheme &th = theme(m_state.colorTheme);
    const QColor bg = mixColor(QColor(th.bgLight[0]), QColor(th.bgDark[0]), m_state.dark);
    QColor fill = mixColor(mixColor(QColor(255, 255, 255), bg.lighter(135), m_state.dark), accent(),
                           0.12 * std::min(highlight, qreal(1)));
    fill.setAlpha(modal ? 255 : 204);
    m_painter->setFillStyle(fill);
    m_painter->beginPath();
    m_painter->roundRect(rect, radius);
    m_painter->fill();
    m_painter->setStrokeStyle(mixColor(ink(45), accent(), focus));
    m_painter->setLineWidth(1.5);
    m_painter->stroke();
    m_painter->translate(rect.topLeft());
    content(rect.width(), rect.height());
    m_painter->restore();
}

void OrbitRenderer::text(const QString &s, qreal x, qreal y, qreal size, QColor color, bool bold,
                         TextAlign align)
{
    const int pixelSize = std::max(1, int(size));
    const int key = pixelSize * 2 + (bold ? 1 : 0);
    auto font = m_fonts.constFind(key);
    if (font == m_fonts.cend()) {
        QFont f;
        f.setPixelSize(pixelSize);
        f.setWeight(bold ? QFont::DemiBold : QFont::Normal);
        font = m_fonts.insert(key, f);
    }
    m_painter->setFont(*font);
    m_painter->setTextAlign(align);
    m_painter->setTextBaseline(QCanvasPainter::TextBaseline::Middle);
    m_painter->setFillStyle(color);
    m_painter->fillText(s, x, y);
}

void OrbitRenderer::drawHeader()
{
    surface(titleRect(), 36, 0, m_focus[TitleFocus], [&](qreal, qreal h) {
        m_painter->setFillStyle(accent());
        m_painter->beginPath();
        m_painter->circle(40, h / 2, 14);
        m_painter->fill();
        m_painter->setFillStyle(QColor(255, 255, 255, 200));
        m_painter->beginPath();
        m_painter->circle(35, h / 2 - 5, 5);
        m_painter->fill();
        text(QStringLiteral("Orbit"), 70, h / 2 - 9, 26, ink(), true);
        text(QStringLiteral("Custom brushes with Qt Canvas Painter"), 70, h / 2 + 15, 15, ink(170));
    });
    surface(fpsRect(), 36, 0, m_focus[FpsFocus], [&](qreal w, qreal h) {
        const QString fps = m_fps > 0 ? QStringLiteral("%1 FPS").arg(m_fps) : QStringLiteral("\u2013 FPS");
        text(fps, w / 2, h / 2 - 8, 28, ink(), true, TextAlign::Center);
        text(QStringLiteral("Rendered on the GPU"), w / 2, h / 2 + 17, 14, ink(170), false,
             TextAlign::Center);
    });
    ++m_frames;
    if (m_state.now - m_fpsStart >= 1.0) {
        m_fps = m_frames;
        m_frames = 0;
        m_fpsStart = m_state.now;
    }
}

void OrbitRenderer::drawPanel(int index)
{
    const OrbitState::Panel &panel = m_state.panels[index];
    surface(panel.rect, 32, 0, m_focus[index], [&](qreal w, qreal h) {
        const qreal k = panelScale(w, h);
        const bool compact = k < 0.9; // Fewer details
        text(panel.title, 28 * k, 38 * k, 24 * k, ink(), true);
        const QRectF area = contentArea(w, h);
        switch (panel.kind) {
        case OrbitState::Panel::Line: drawLineChart(area, compact); break;
        case OrbitState::Panel::Watch: drawWatch(area); break;
        case OrbitState::Panel::Bars: drawBarChart(area, compact); break;
        case OrbitState::Panel::Network: drawNetwork(area, panel.rect.topLeft(), compact); break;
        }
    });
}

static qreal wave(qreal x, qreal t, int series)
{
    const qreal ph = series * 1.7;
    return 0.5 + 0.22 * std::sin(x * Tau * (1.1 + 0.3 * series) + t * (0.9 + 0.25 * series) + ph)
            + 0.12 * std::sin(x * Tau * 3.1 - t * 1.7 + ph * 2) + 0.05 * std::sin(x * Tau * 7.0 + t * 2.3);
}

void OrbitRenderer::gridLines(const QRectF &a, int lines)
{
    m_painter->setStrokeStyle(ink(40));
    m_painter->setLineWidth(1);
    for (int i = 0; i <= lines; ++i) {
        const qreal y = a.top() + a.height() * i / lines;
        m_painter->beginPath();
        m_painter->moveTo(a.left(), y);
        m_painter->lineTo(a.right(), y);
        m_painter->stroke();
    }
}

void OrbitRenderer::drawLineChart(const QRectF &a, bool compact)
{
    const QRgb *colors = theme(m_state.colorTheme).lines;
    const qreal t = m_state.time;
    const bool brushes = m_state.brushEffects;
    gridLines(a, 4);
    constexpr int n = 80;
    std::array<std::array<QPointF, n + 1>, 3> points;
    for (int s = 0; s < 3; ++s) {
        for (int i = 0; i <= n; ++i) {
            const qreal x = qreal(i) / n;
            points[s][i] = QPointF(a.left() + x * a.width(), a.bottom() - wave(x, t, s) * a.height());
        }
    }
    // On the light theme the colors are a little deeper
    auto color = [&](int s) { return this->color(colors[s]); };
    // The areas under all the series, each fading down from its line
    for (int s = 2; s >= 0; --s) {
        qreal top = a.bottom();
        for (const QPointF &q : points[s])
            top = std::min(top, q.y());
        QColor c = color(s);
        c.setAlpha(s == 0 ? 120 : 80);
        if (brushes) {
            // Glowing dots, fading down from the top of the line
            DotFillBrush brush = m_dotFill;
            brush.setFillColor(c);
            brush.setRange(QVector2D(top, a.bottom()));
            m_painter->setFillStyle(brush);
        } else {
            QCanvasLinearGradient g(0, top, 0, a.bottom());
            g.setColorAt(0, c);
            c.setAlpha(0);
            g.setColorAt(1, c);
            m_painter->setFillStyle(g);
        }
        m_painter->beginPath();
        m_painter->moveTo(a.left(), a.bottom());
        for (const QPointF &q : points[s])
            m_painter->lineTo(q);
        m_painter->lineTo(a.right(), a.bottom());
        m_painter->closePath();
        m_painter->fill();
    }
    for (int s = 2; s >= 0; --s) {
        if (brushes) {
            // Data pulses flowing along wider lines
            PulseLineBrush brush = m_pulseLine;
            brush.setLineColor(color(s));
            brush.setPhase(s * 0.37f);
            m_painter->setStrokeStyle(brush);
            m_painter->setLineWidth(s == 0 ? 7 : 5);
        } else {
            m_painter->setStrokeStyle(color(s));
            m_painter->setLineWidth(s == 0 ? 3.5 : 2.5);
        }
        m_painter->setLineJoin(QCanvasPainter::LineJoin::Round);
        m_painter->beginPath();
        m_painter->moveTo(points[s][0]);
        for (int i = 1; i <= n; ++i)
            m_painter->lineTo(points[s][i]);
        m_painter->stroke();
        const QPointF last = points[s][n];
        m_painter->setFillStyle(color(s));
        m_painter->beginPath();
        m_painter->circle(last.x(), last.y(), 6);
        m_painter->fill();
    }
    if (compact)
        return;
    const QString value = QStringLiteral("%1 MB/s").arg(int(wave(1.0, t, 0) * 1000));
    text(value, a.right(), 38, 22, ink(), true, TextAlign::Right);
    // The legend, right to left, leaving room for the widest value
    qreal x = a.right() - m_painter->textBoundingBox(QStringLiteral("888 MB/s"), 0, 0).width() - 36;
    static const char *names[] = { "Downlink", "Uplink", "Relay" };
    for (int s = 2; s >= 0; --s) {
        const QString name = QLatin1StringView(names[s]);
        text(name, x, 38, 16, ink(210), false, TextAlign::Right);
        x -= m_painter->textBoundingBox(name, 0, 0).width() + 12;
        m_painter->setFillStyle(color(s));
        m_painter->beginPath();
        m_painter->circle(x, 38, 6);
        m_painter->fill();
        x -= 28;
    }
}

// An analog clock on the left and the activity rings on the right
void OrbitRenderer::drawWatch(const QRectF &a)
{
    const qreal half = a.width() / 2;
    const qreal size = std::min(half, a.height());
    drawClock(QPointF(a.left() + half / 2, a.center().y()), size * 0.47);
    drawActivity(QPointF(a.left() + half * 1.5, a.center().y()), size);
}

void OrbitRenderer::drawClock(QPointF center, qreal radius)
{
    const ColorTheme &th = theme(m_state.colorTheme);
    const qreal dark = m_state.dark;
    const QTime now = QTime::currentTime();
    // Fractional units, so that each hand creeps along with the smaller one.
    // The plain clock renders once a second.
    const qreal seconds = now.second() + now.msec() * 0.001;
    const qreal minutes = now.minute() + seconds / 60;
    const qreal hours = (now.hour() % 12) + minutes / 60;
    const qreal secondAngle = seconds * Tau / 60;

    m_painter->save();
    m_painter->translate(center);

    // The dial
    const QColor bg = mixColor(QColor(th.bgLight[0]), QColor(th.bgDark[0]), dark);
    QColor dial = mixColor(bg.lighter(125), bg.darker(125), dark);
    dial.setAlpha(255 - 100 * dark);
    if (m_state.brushEffects) {
        // A network of light, lit up by the second hand
        m_watchFace.setCenter(QVector2D(0, 0));
        m_watchFace.setRadius(radius);
        m_watchFace.setDialColor(dial);
        m_watchFace.setLightColor(accent());
        m_watchFace.setLightAngle(secondAngle - Tau / 4);
        m_painter->setFillStyle(m_watchFace);
    } else {
        m_painter->setFillStyle(dial);
    }
    m_painter->beginPath();
    m_painter->circle(0, 0, radius);
    m_painter->fill();

    // The minor ticks, a path cached on the GPU for the radius
    const qreal tickRadius = radius * 0.94;
    if (m_minorTicksRadius != tickRadius) {
        m_minorTicksRadius = tickRadius;
        m_minorTicks.clear();
        m_painter->removePathGroup(0);
        const qreal inner = tickRadius * 0.97;
        for (int i = 0; i < 60; ++i) {
            if (i % 5 == 0)
                continue;
            const qreal angle = i * Tau / 60;
            const qreal s = std::sin(angle), c = std::cos(angle);
            m_minorTicks.moveTo(-tickRadius * s, tickRadius * c);
            m_minorTicks.lineTo(-inner * s, inner * c);
        }
    }
    m_painter->setLineCap(QCanvasPainter::LineCap::Butt);
    m_painter->setStrokeStyle(ink(140));
    m_painter->setLineWidth(std::max(1.0, radius * 0.01));
    m_painter->stroke(m_minorTicks, 0);
    // The major ticks
    m_painter->beginPath();
    for (int i = 0; i < 12; ++i) {
        const qreal angle = i * Tau / 12;
        const qreal s = std::sin(angle), c = std::cos(angle);
        const qreal inner = tickRadius * 0.92;
        m_painter->moveTo(-tickRadius * s, tickRadius * c);
        m_painter->lineTo(-inner * s, inner * c);
    }
    m_painter->setStrokeStyle(ink());
    m_painter->setLineWidth(std::max(1.5, radius * 0.025));
    m_painter->stroke();

    // The mission time on a soft shadow
    QCanvasBoxShadow shadow(-radius * 0.55, radius * 0.12, radius * 1.1, radius * 0.5);
    shadow.setRadius(radius * 0.25);
    shadow.setBlur(radius * 0.25);
    shadow.setColor(mixColor(QColor(255, 255, 255, 150), QColor(0, 0, 0, 140), dark));
    m_painter->drawBoxShadow(shadow);
    text(QStringLiteral("MISSION TIME"), 0, radius * 0.24, radius * 0.11, ink(150), false,
         TextAlign::Center);
    text(now.toString(QStringLiteral("hh:mm:ss")), 0, radius * 0.45, radius * 0.22, ink(220), false,
         TextAlign::Center);

    // The hands
    m_painter->setLineCap(QCanvasPainter::LineCap::Round);
    auto hand = [&](qreal angle, qreal length, qreal width) {
        m_painter->save();
        m_painter->rotate(angle);
        m_painter->setLineWidth(width);
        m_painter->beginPath();
        m_painter->moveTo(0, 0);
        m_painter->lineTo(0, -length);
        m_painter->stroke();
        m_painter->restore();
    };
    const qreal secondLength = radius * 0.9;
    QColor light = accent();
    QCanvasRadialGradient secondGradient(0, 0, 0, secondLength);
    light.setAlpha(0);
    secondGradient.setColorAt(0, light);
    light.setAlpha(60);
    secondGradient.setColorAt(0.75, light);
    light.setAlpha(255);
    secondGradient.setColorAt(1, light);
    m_painter->setStrokeStyle(secondGradient);
    hand(secondAngle, secondLength, std::max(1.5, radius * 0.015));
    m_painter->setStrokeStyle(ink());
    hand(minutes * Tau / 60, radius * 0.7, radius * 0.04);
    hand(hours * Tau / 12, radius * 0.42, radius * 0.06);
    m_painter->setFillStyle(ink(210));
    m_painter->setLineWidth(radius * 0.01);
    m_painter->beginPath();
    m_painter->circle(0, 0, radius * 0.045);
    m_painter->fill();
    m_painter->stroke();
    m_painter->restore();
}

// Easings like the ones of the Qt Quick animations
static qreal easeInOutQuad(qreal t)
{
    return t < 0.5 ? 2 * t * t : 1 - std::pow(-2 * t + 2, 2) / 2;
}

static qreal easeInOutBack(qreal t)
{
    const qreal s = 1.70158 * 1.525;
    return t < 0.5 ? (std::pow(2 * t, 2) * ((s + 1) * 2 * t - s)) / 2
                   : (std::pow(2 * t - 2, 2) * ((s + 1) * (t * 2 - 2) + s) + 2) / 2;
}

// A value rising to the top in up seconds and falling back in down seconds
static qreal riseAndFall(qreal t, qreal up, qreal down)
{
    const qreal phase = std::fmod(t, up + down);
    return phase < up ? 1.01 * easeInOutQuad(phase / up) : 1.01 * (1 - easeInOutQuad((phase - up) / down));
}

// The rings turn to the left, to the right and back, pausing in between
static qreal ringsRotation(qreal t)
{
    static constexpr qreal angles[] = { 0, -45, 45, 0 };
    const qreal phase = std::fmod(t, 12.0);
    const int step = int(phase / 4);
    const qreal turn = easeInOutBack(std::min(phase - step * 4, 1.0));
    return (angles[step] + (angles[step + 1] - angles[step]) * turn) * Tau / 360;
}

void OrbitRenderer::drawActivity(QPointF center, qreal size)
{
    const ColorTheme &th = theme(m_state.colorTheme);
    const qreal t = m_state.time;
    const qreal rotation = ringsRotation(t);
    // The rings leave a gap at the bottom for the heart rate
    const qreal span = Tau * 0.8;
    const qreal start = Tau * 0.75 - span / 2 + rotation;
    auto ramp = [&](qreal v) {
        const qreal x = std::clamp(v, qreal(0), qreal(1)) * 4;
        const int i = std::min(int(x), 3);
        return color(mixColor(QColor(th.ramp[i]), QColor(th.ramp[i + 1]), x - i).rgb(), 125);
    };

    // Activity, changing color as it rises
    Ring steps;
    steps.center = center;
    steps.radius = size * 0.36;
    steps.thickness = size * 0.08;
    steps.startAngle = start;
    steps.spanAngle = span;
    steps.bars = 40;
    steps.value = riseAndFall(t, 6, 2);
    steps.distribution = 0.6;
    steps.glowSize = size * 0.03;
    steps.glowBloom = 1.6;
    steps.color1 = ramp(0.45 + 0.3 * steps.value);
    steps.color2 = ramp(0.7 + 0.3 * steps.value);
    drawRing(steps);

    // EVA distance, thin bars around the activity
    Ring distance;
    distance.center = center;
    distance.radius = size * 0.465;
    distance.thickness = size * 0.035;
    distance.startAngle = start;
    distance.spanAngle = span;
    distance.bars = 50;
    distance.value = riseAndFall(t, 13.4, 3.4);
    distance.distribution = 0.25;
    distance.smoothness = 0.5;
    distance.color1 = distance.color2 = ink(230);
    drawRing(distance);

    // The heart rate in the gap, moving with the rings but staying upright
    const qreal hrRadius = size * 0.1;
    const QPointF hrCenter = center + QPointF(-std::sin(rotation), std::cos(rotation)) * size * 0.37;
    Ring heart;
    heart.center = hrCenter;
    heart.radius = hrRadius;
    heart.thickness = size * 0.035;
    heart.spanAngle = Tau * 0.75;
    heart.startAngle = Tau * 0.25 - heart.spanAngle / 2;
    heart.bars = 30;
    heart.value = riseAndFall(t, 8.8, 2.4);
    heart.distribution = 0.6;
    heart.glowSize = size * 0.02;
    heart.glowBloom = 1.0;
    heart.stars = false;
    heart.color1 = heart.color2 = accent();
    heart.glowColor = accent();
    drawRing(heart);

    // A beating heart above the heart rate
    const qreal beat = std::fmod(t, 0.8);
    const qreal scale = beat < 0.2 ? 0.6 + 0.4 * std::sin(beat / 0.2 * Tau / 4)
                                   : 1.0 - 0.4 * easeInOutQuad((beat - 0.2) / 0.6);
    const qreal hs = hrRadius * 0.28 * scale;
    const QPointF hc = hrCenter + QPointF(0, -hrRadius * 0.38);
    m_painter->setFillStyle(mixColor(ink(110), accent(), 0.5));
    m_painter->beginPath();
    m_painter->moveTo(hc.x(), hc.y() + hs * 0.9);
    m_painter->bezierCurveTo(hc.x() - hs * 1.4, hc.y() + hs * 0.1, hc.x() - hs * 0.9, hc.y() - hs * 1.0,
                             hc.x(), hc.y() - hs * 0.35);
    m_painter->bezierCurveTo(hc.x() + hs * 0.9, hc.y() - hs * 1.0, hc.x() + hs * 1.4, hc.y() + hs * 0.1,
                             hc.x(), hc.y() + hs * 0.9);
    m_painter->fill();
    text(QString::number(56 + qRound(std::min(heart.value, qreal(1)) * 142)), hrCenter.x(), hrCenter.y() + hrRadius * 0.18,
         hrRadius * 0.5, ink(), true, TextAlign::Center);
    text(QStringLiteral("BPM"), hrCenter.x(), hrCenter.y() + hrRadius * 0.55, hrRadius * 0.2, ink(150), false,
         TextAlign::Center);

    // The values in the middle
    const qreal k = size / 300;
    const qreal y = center.y() - size * 0.05;
    text(QStringLiteral("EVA"), center.x(), y - size * 0.2, 12 * k, ink(150), false, TextAlign::Center);
    text(QString::number(std::min(distance.value, qreal(1)) * 8.4, 'f', 1) + QStringLiteral(" km"), center.x(), y - size * 0.12,
         22 * k, ink(), true, TextAlign::Center);
    text(QStringLiteral("ACTIVITY"), center.x(), y - size * 0.01, 12 * k, ink(150), false,
         TextAlign::Center);
    // The rings rise a little past 1 to light up the last bar fully
    text(QStringLiteral("%1 %").arg(qRound(std::min(steps.value, qreal(1)) * 100)), center.x(), y + size * 0.08,
         34 * k, ink(), true, TextAlign::Center);
}

// A ring of bars lit up to the value, a stroke bent by the brush or plain arcs
void OrbitRenderer::drawRing(const Ring &ring)
{
    const QColor off = ink(50);
    m_painter->save();
    m_painter->setLineCap(QCanvasPainter::LineCap::Butt);
    if (m_state.brushEffects) {
        CircleBarBrush brush = m_circleBar;
        brush.setCenter(QVector2D(ring.center));
        brush.setRadius(ring.radius);
        brush.setStartAngle(ring.startAngle);
        brush.setSpanAngle(ring.spanAngle);
        brush.setColor1(ring.color1);
        brush.setColor2(ring.color2);
        brush.setOffColor(off);
        brush.setGlowColor(ring.glowColor);
        brush.setValue(ring.value);
        brush.setBars(ring.bars);
        brush.setThickness(ring.thickness);
        brush.setDistribution(ring.distribution);
        brush.setSmoothness(ring.smoothness);
        brush.setGlowSize(ring.glowSize);
        brush.setGlowBloom(ring.glowBloom);
        brush.setStars(ring.stars ? 1 : 0);
        //! [ring]
        m_painter->setStrokeStyle(brush);
        // Wider than the bars, for the glow and the stars
        m_painter->setLineWidth(ring.thickness + 10 * ring.glowSize + 2);
        // A straight stroke through the center, in segments of a few pixels
        const int segments = std::clamp(int(ring.spanAngle * ring.radius / 4), 16, 256);
        m_painter->beginPath();
        m_painter->moveTo(ring.center.x() - ring.radius, ring.center.y());
        for (int i = 1; i <= segments; ++i)
            m_painter->lineTo(ring.center.x() - ring.radius + 2 * ring.radius * i / segments, ring.center.y());
        m_painter->stroke();
        //! [ring]
    } else {
        m_painter->setLineWidth(ring.thickness);
        const qreal slot = ring.spanAngle / ring.bars;
        for (int i = 0; i < ring.bars; ++i) {
            const qreal lit = std::clamp(ring.value * ring.bars - i, qreal(0), qreal(1));
            const QColor c = mixColor(ring.color1, ring.color2, (i + 0.5) / ring.bars);
            m_painter->setStrokeStyle(mixColor(off, c, lit));
            const qreal a = ring.startAngle + (i + 0.5) * slot;
            const qreal w = slot * ring.distribution / 2;
            m_painter->beginPath();
            m_painter->arc(ring.center, ring.radius, a - w, a + w);
            m_painter->stroke();
        }
    }
    m_painter->restore();
}

void OrbitRenderer::drawBarChart(const QRectF &a, bool compact)
{
    const qreal t = m_state.time;
    gridLines(a, 4);
    const int n = 14;
    const qreal slot = a.width() / n;
    const qreal bw = slot * 0.56;
    // Room for the value bubbles above the bars
    const qreal bubble = std::clamp(bw * 0.62, 9.0, 21.0);
    const qreal maxH = a.height() - 2 * bubble - 20;
    const QColor from = color(theme(m_state.colorTheme).bars[0], 115);
    const QColor to = color(theme(m_state.colorTheme).bars[1], 115);
    qreal total = 0;
    for (int i = 0; i < n; ++i) {
        const qreal v = 0.15 + 0.8 * (0.5 + 0.5 * std::sin(i * 0.9 + t * 1.2) * std::cos(i * 0.37 - t * 0.5));
        total += v;
        const QColor c = mixColor(from, to, qreal(i) / (n - 1));
        const QRectF bar(a.left() + i * slot + (slot - bw) / 2, a.bottom() - v * maxH, bw, v * maxH);
        if (m_state.brushEffects) {
            // A glass tube of the full height, filled up to the value
            const QRectF tube(bar.left(), a.bottom() - maxH, bw, maxH);
            LiquidBarBrush brush = m_liquidBar;
            brush.setLiquidColor(c);
            brush.setLevel(v);
            brush.setSeed(i * 0.618f);
            m_painter->setFillStyle(brush);
            m_painter->beginPath();
            m_painter->roundRect(tube, std::min(bw / 2, 10.0));
            m_painter->fill();
            m_painter->setStrokeStyle(ink(60));
            m_painter->setLineWidth(1.5);
            m_painter->stroke();
        } else {
            QCanvasLinearGradient g(0, bar.top(), 0, a.bottom());
            g.setColorAt(0, c);
            QColor faded = c;
            faded.setAlphaF(0.25);
            g.setColorAt(1, faded);
            m_painter->setFillStyle(g);
            m_painter->beginPath();
            m_painter->roundRect(bar, std::min(bw / 2, 10.0));
            m_painter->fill();
            // An outline keeps the bars visible on any background
            QColor outline = mixColor(c.darker(140), c.lighter(130), m_state.dark);
            outline.setAlphaF(0.85f);
            m_painter->setStrokeStyle(outline);
            m_painter->setLineWidth(1.5);
            m_painter->stroke();
        }
        // The value in a bubble on top
        const QPointF bc(bar.center().x(), bar.top() - bubble - 16);
        m_painter->setFillStyle(QColor(255, 255, 255, 235));
        m_painter->beginPath();
        m_painter->circle(bc.x(), bc.y(), bubble);
        m_painter->fill();
        m_painter->setStrokeStyle(c);
        m_painter->setLineWidth(2);
        m_painter->stroke();
        if (bubble >= 11)
            text(QString::number(int(v * 100)), bc.x(), bc.y() + 0.5, bubble * 0.95, QColor(20, 30, 50), true,
                 TextAlign::Center);
    }
    if (!compact) {
        text(QStringLiteral("Average %1 %").arg(qRound(total / n * 100)), a.right(), 38, 18, ink(), true,
             TextAlign::Right);
    }
}

// The network of wandering nodes, which can be moved with the mouse
void OrbitRenderer::drawNetwork(const QRectF &a, const QPointF &panelPos, bool compact)
{
    const ColorTheme &th = theme(m_state.colorTheme);
    // The positions are in design coordinates, the panel is drawn from its corner
    const QRectF area = a.translated(panelPos);
    const int count = m_state.nodes.size();
    QList<QPointF> &pos = m_nodePositions;
    pos.resize(count);
    for (int i = 0; i < count; ++i)
        pos[i] = m_state.nodePosition(i, area) - panelPos;
    const qreal scale = networkScale(area);

    // The dragged node or the one under the pointer lights up
    const int active = m_state.dragNode >= 0 ? m_state.dragNode
                     : m_state.pointerInside ? m_state.nodeAt(m_state.pointer) : -1;
    if (m_nodeHighlight.size() != count)
        m_nodeHighlight = QList<qreal>(count, 0);
    const qreal highlightEase = 1 - std::exp(-m_dt * 12);
    for (int i = 0; i < count; ++i)
        ease(m_nodeHighlight[i], i == active ? 1.0 : 0.0, highlightEase);
    auto radius = [&](int i) { return m_state.nodeRadius(i, area) * (1 + 0.18 * m_nodeHighlight[i]); };

    // Beyond 70 degrees from the other end, a connector slides around the node
    const int links = m_state.links.size();
    const bool snap = m_connectors.size() != links * 2;
    if (snap)
        m_connectors = QList<QPointF>(links * 2);
    const qreal limit = qDegreesToRadians(70.0);
    const qreal connectorEase = 1 - std::exp(-m_dt * 14);
    for (int l = 0; l < links; ++l) {
        const OrbitState::Link &link = m_state.links[l];
        for (int end = 0; end < 2; ++end) {
            const int node = end == 0 ? link.a : link.b;
            const int other = end == 0 ? link.b : link.a;
            const QPointF side = sideDirection(end == 0 ? link.sideA : link.sideB);
            const QPointF d = pos[other] - pos[node];
            const qreal facing = std::atan2(d.y(), d.x());
            // From the direction of the other end to the side, within the limit
            qreal turn = std::atan2(side.y(), side.x()) - facing;
            turn = std::remainder(turn, Tau);
            const qreal a = facing + std::clamp(turn, -limit, limit);
            const QPointF target(std::cos(a), std::sin(a));
            QPointF &dir = m_connectors[l * 2 + end];
            dir = snap ? target : dir + (target - dir) * connectorEase;
            const qreal length = std::hypot(dir.x(), dir.y());
            dir = length > 0.001 ? dir / length : target;
        }
    }
    auto port = [&](int link, int end) {
        const OrbitState::Link &l = m_state.links[link];
        return pos[end == 0 ? l.a : l.b] + m_connectors[link * 2 + end] * radius(end == 0 ? l.a : l.b);
    };
    // The curves leave the connectors straight out
    auto addLink = [&](int l) {
        const QPointF pa = port(l, 0), pb = port(l, 1);
        const qreal reach = std::min(QLineF(pa, pb).length() * 0.45, 110 * scale);
        m_painter->moveTo(pa);
        m_painter->bezierCurveTo(pa + m_connectors[l * 2] * reach, pb + m_connectors[l * 2 + 1] * reach, pb);
    };

    const bool effects = m_state.brushEffects;
    const qreal dark = m_state.dark;
    const QColor nodeColors[] = { color(th.lines[0]), color(th.lines[1]), color(th.lines[2]) };
    const QColor bg = mixColor(QColor(th.bgLight[0]), QColor(th.bgDark[0]), dark);
    const QColor surface = mixColor(QColor(255, 255, 255), bg.lighter(135), dark);

    // The links, and the links of the active node over them
    for (int pass = 0; pass < 2; ++pass) {
        if (pass == 1 && active < 0)
            break;
        m_painter->beginPath();
        for (int l = 0; l < links; ++l) {
            const OrbitState::Link &link = m_state.links[l];
            if ((link.a == active || link.b == active) == (pass == 1))
                addLink(l);
        }
        if (effects) {
            m_nodeLink.setLineColor(accent());
            m_nodeLink.setPulseColor(QColor(255, 255, 255));
            m_nodeLink.setCoreWidth((pass == 1 ? 3.5 : 2.5) * scale);
            m_nodeLink.setSpeed(90 * scale);
            m_nodeLink.setSpacing(240 * scale);
            m_nodeLink.setGlow(0.35 + 0.65 * dark);
            m_nodeLink.setHighlight(pass);
            m_painter->setStrokeStyle(m_nodeLink);
            m_painter->setLineWidth((pass == 1 ? 24 : 18) * scale);
        } else {
            m_painter->setStrokeStyle(pass == 1 ? accent() : ink(80));
            m_painter->setLineWidth((pass == 1 ? 4 : 2.5) * scale);
        }
        m_painter->stroke();
    }

    // The connectors at both ends of the links, half under the nodes
    m_painter->beginPath();
    for (int l = 0; l < links; ++l) {
        m_painter->circle(port(l, 0), 5.5 * scale);
        m_painter->circle(port(l, 1), 5.5 * scale);
    }
    m_painter->setFillStyle(effects ? mixColor(accent(), QColor(255, 255, 255), 0.4 * dark) : ink(160));
    m_painter->fill();

    // The nodes grouped by size, the highlighted ones on top
    if (effects) {
        m_nodeOrb.setCoreColor(mixColor(surface, bg.darker(160), dark));
        m_nodeOrb.setGlow(0.35 + 0.65 * dark);
        // A closed circle stroked from the center, starting at the phase of the arcs
        //! [orbs]
        auto addOrb = [&](int i) {
            m_painter->arc(pos[i], radius(i) * 0.8, m_state.nodes[i].phase1, m_state.nodes[i].phase1 + Tau,
                   QCanvasPainter::PathWinding::ClockWise, QCanvasPainter::PathConnection::NotConnected);
            m_painter->closePath();
        };
        auto strokeOrbs = [&](int size, qreal r, qreal highlight) {
            m_nodeOrb.setRimColor(nodeColors[size]);
            m_nodeOrb.setHighlight(highlight);
            m_painter->setStrokeStyle(m_nodeOrb);
            m_painter->setLineWidth(r * 1.6);
            m_painter->stroke();
        };
        //! [orbs]
        for (int size = 0; size < 3; ++size) {
            m_painter->beginPath();
            int first = -1;
            for (int i = 0; i < count; ++i) {
                if (m_state.nodes[i].size == size && m_nodeHighlight[i] == 0) {
                    addOrb(i);
                    if (first < 0)
                        first = i;
                }
            }
            if (first >= 0)
                strokeOrbs(size, radius(first), 0);
        }
        for (int i = 0; i < count; ++i) {
            if (m_nodeHighlight[i] > 0) {
                m_painter->beginPath();
                addOrb(i);
                strokeOrbs(m_state.nodes[i].size, radius(i), m_nodeHighlight[i]);
            }
        }
    } else {
        for (int size = 0; size < 3; ++size) {
            m_painter->beginPath();
            for (int i = 0; i < count; ++i) {
                if (m_state.nodes[i].size == size && m_nodeHighlight[i] == 0)
                    m_painter->circle(pos[i], radius(i));
            }
            m_painter->setFillStyle(surface);
            m_painter->fill();
            m_painter->setStrokeStyle(nodeColors[size]);
            m_painter->setLineWidth(3 * scale);
            m_painter->stroke();
        }
        for (int i = 0; i < count; ++i) {
            const qreal h = m_nodeHighlight[i];
            if (h == 0)
                continue;
            m_painter->beginPath();
            m_painter->circle(pos[i], radius(i));
            m_painter->setFillStyle(mixColor(surface, accent(), 0.3 * h));
            m_painter->fill();
            m_painter->setStrokeStyle(mixColor(nodeColors[m_state.nodes[i].size], accent(), h));
            m_painter->setLineWidth((3 + 2 * h) * scale);
            m_painter->stroke();
        }
    }

    // The numbers of the nodes
    for (int i = 0; i < count; ++i) {
        text(QStringLiteral("%1").arg(i + 1, 2, 10, QLatin1Char('0')), pos[i].x(), pos[i].y() + 0.5,
             std::max(radius(i) * 0.85, 9.0), ink(), true, TextAlign::Center);
    }
    if (!compact)
        text(QStringLiteral("%1 satellites").arg(count), a.right(), 38, 18, ink(), true, TextAlign::Right);
}

void OrbitRenderer::drawDock()
{
    for (int b = 0; b < OrbitState::ButtonCount; ++b) {
        const auto button = OrbitState::Button(b);
        const QRectF rect = OrbitItem::buttonRect(button);
        // Grid and focus are toggles, shuffle is an action
        const bool active = (button == OrbitState::GridButton && m_state.mode == OrbitState::Mode::Grid)
                || (button == OrbitState::FocusButton && m_state.mode == OrbitState::Mode::Focus);
        const qreal highlight = (m_state.pressedButton == button ? 0.8
                                 : m_state.hoverButton == button ? 0.4 : 0.0)
                + (active ? 0.3 : 0.0);
        surface(rect, rect.width() / 2, highlight, 0, [&](qreal w, qreal h) {
            drawIcon(button, QPointF(w / 2, h / 2), active);
        });
    }
    // The separator between the toggles and the action
    const QRectF sep = OrbitItem::separatorRect();
    surface(sep, sep.width() / 2, 0.2, 0, [](qreal, qreal) {});
}

void OrbitRenderer::drawIcon(OrbitState::Button icon, QPointF c, bool active)
{
    const QColor color = active ? accent() : ink();
    m_painter->setStrokeStyle(color);
    m_painter->setFillStyle(color);
    m_painter->setLineWidth(3.5);
    m_painter->setLineCap(QCanvasPainter::LineCap::Round);
    m_painter->setLineJoin(QCanvasPainter::LineJoin::Round);
    switch (icon) {
    case OrbitState::GridButton:
        for (int i = 0; i < 4; ++i) {
            m_painter->beginPath();
            m_painter->roundRect(c.x() - 17 + (i % 2) * 19, c.y() - 17 + (i / 2) * 19, 15, 15, 4);
            m_painter->fill();
        }
        break;
    case OrbitState::FocusButton: // A big tile and three small ones
        m_painter->beginPath();
        m_painter->roundRect(c.x() - 18, c.y() - 16, 22, 32, 4);
        m_painter->fill();
        for (int i = 0; i < 3; ++i) {
            m_painter->beginPath();
            m_painter->roundRect(c.x() + 8, c.y() - 16 + i * 11.5, 10, 9, 2.5);
            m_painter->fill();
        }
        break;
    case OrbitState::ShuffleButton: // Two crossing arrows
        for (int dir = 0; dir < 2; ++dir) {
            const qreal s = dir ? -1 : 1;
            m_painter->beginPath();
            m_painter->moveTo(c.x() - 18, c.y() - 10 * s);
            m_painter->bezierCurveTo(c.x() - 2, c.y() - 10 * s, c.x() + 2, c.y() + 10 * s,
                                     c.x() + 16, c.y() + 10 * s);
            m_painter->stroke();
            m_painter->beginPath();
            m_painter->moveTo(c.x() + 10, c.y() + 10 * s - 6);
            m_painter->lineTo(c.x() + 17, c.y() + 10 * s);
            m_painter->lineTo(c.x() + 10, c.y() + 10 * s + 6);
            m_painter->stroke();
        }
        break;
    default:
        break;
    }
    m_painter->setLineCap(QCanvasPainter::LineCap::Butt);
}
