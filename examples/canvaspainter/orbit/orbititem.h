// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

#ifndef ORBITITEM_H
#define ORBITITEM_H

#include <QCanvasPainterItem>
#include <QElapsedTimer>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include "orbitstate.h"

class OrbitItem : public QCanvasPainterItem
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(qreal dark READ dark WRITE setDark NOTIFY darkChanged)
    Q_PROPERTY(bool backgroundEffects READ backgroundEffects WRITE setBackgroundEffects NOTIFY effectsChanged)
    Q_PROPERTY(bool brushEffects READ brushEffects WRITE setBrushEffects NOTIFY effectsChanged)
    Q_PROPERTY(int colorTheme READ colorTheme WRITE setColorTheme NOTIFY colorThemeChanged)
    Q_PROPERTY(QStringList colorThemes READ colorThemes CONSTANT)
    // The colors of the Qt Quick Controls for the theme
    Q_PROPERTY(QVariantMap themeColors READ themeColors NOTIFY colorThemeChanged)
    Q_PROPERTY(bool warningOpen READ warningOpen WRITE setWarningOpen NOTIFY warningOpenChanged)

public:
    explicit OrbitItem(QQuickItem *parent = nullptr);

    qreal dark() const { return m_state.dark; }
    void setDark(qreal dark);
    bool backgroundEffects() const { return m_state.backgroundEffects; }
    void setBackgroundEffects(bool enabled);
    bool brushEffects() const { return m_state.brushEffects; }
    void setBrushEffects(bool enabled);
    int colorTheme() const { return m_state.colorTheme; }
    void setColorTheme(int theme);
    QStringList colorThemes() const;
    QVariantMap themeColors() const;
    bool warningOpen() const { return m_state.warningOpen; }
    void setWarningOpen(bool open);

    QCanvasPainterItemRenderer *createItemRenderer() const override;

    // Geometry shared by the hit testing and the painting, design coordinates
    static QRectF buttonRect(OrbitState::Button button);
    static QRectF separatorRect();
    static QRectF dialogRect();
    static QRectF dialogButtonRect();

signals:
    void darkChanged();
    void effectsChanged();
    void colorThemeChanged();
    void warningOpenChanged();

protected:
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseUngrabEvent() override;
    void hoverEnterEvent(QHoverEvent *event) override;
    void hoverMoveEvent(QHoverEvent *event) override;
    void hoverLeaveEvent(QHoverEvent *event) override;

private:
    friend class OrbitRenderer;
    QPointF toDesign(QPointF itemPos) const;
    void setPointer(QPointF itemPos);
    void press(OrbitState::Button button);
    void release();
    void updateTime();
    void updateCursor();
    void updateFillColor();
    void layout(bool animated);

    OrbitState m_state;
    QElapsedTimer m_clock;
};

#endif // ORBITITEM_H
