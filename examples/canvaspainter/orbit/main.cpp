// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QScreen>

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    QQmlApplicationEngine engine;
    engine.loadFromModule("Orbit", "Main");
    if (engine.rootObjects().isEmpty())
        return -1;

    // Fit the window on smaller screens, keeping its aspect ratio
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    if (QScreen *screen = window ? window->screen() : nullptr) {
        const QSize available = screen->availableSize() * 0.95;
        if (window->width() > available.width() || window->height() > available.height())
            window->resize(window->size().scaled(available, Qt::KeepAspectRatio));
    }
    return app.exec();
}
