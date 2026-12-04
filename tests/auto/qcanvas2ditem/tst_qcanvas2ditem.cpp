// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#include <QTest>
#include <QSignalSpy>
#include <QtQuick/qquickview.h>
#include <QtQuick/qquickitem.h>
#include <QtGui/qimage.h>

#include <memory>

using namespace Qt::StringLiterals;

class tst_QCanvas2DItem : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void textureSizeProperty();
    void textureSize_data();
    void textureSize();
};

void tst_QCanvas2DItem::initTestCase()
{
    if (QGuiApplication::platformName() == "offscreen"_L1
        || QGuiApplication::platformName() == "minimal"_L1) {
        QSKIP("Rendering requires a native platform");
    }
#ifdef Q_OS_ANDROID
    QSKIP("The grabbed window does not show the canvas on Android");
#endif
}

static std::unique_ptr<QQuickView> createView()
{
    auto view = std::make_unique<QQuickView>();
    view->setSource(QUrl(u"qrc:/data/texturesize.qml"_s));
    if (view->status() != QQuickView::Ready) {
        qWarning() << view->errors();
        return nullptr;
    }
    view->show();
    if (!QTest::qWaitForWindowExposed(view.get()))
        return nullptr;
    return view;
}

void tst_QCanvas2DItem::textureSizeProperty()
{
    auto view = createView();
    QVERIFY(view);
    QObject *canvas = view->rootObject()->property("canvas").value<QObject *>();
    QVERIFY(canvas);
    QSignalSpy spy(canvas, SIGNAL(textureSizeChanged()));

    QCOMPARE(canvas->property("textureSize").toSize(), QSize(0, 0));
    canvas->setProperty("textureSize", QSize(160, 80));
    QCOMPARE(canvas->property("textureSize").toSize(), QSize(160, 80));
    QCOMPARE(spy.count(), 1);
    canvas->setProperty("textureSize", QSize(160, 80));
    QCOMPARE(spy.count(), 1);
    // An empty size is the default
    canvas->setProperty("textureSize", QSize(160, 0));
    QCOMPARE(canvas->property("textureSize").toSize(), QSize(0, 0));
    QCOMPARE(spy.count(), 2);
}

// The pixels of other colors than a and b, from p0 in steps of d
static int blendedPixels(const QImage &image, QPoint p0, QPoint d, int count, QRgb a, QRgb b)
{
    int blended = 0;
    for (int i = 0; i < count; ++i) {
        const QRgb c = image.pixel(p0 + d * i);
        const auto near = [c](QRgb e) {
            return qAbs(qRed(c) - qRed(e)) < 5 && qAbs(qGreen(c) - qGreen(e)) < 5
                    && qAbs(qBlue(c) - qBlue(e)) < 5;
        };
        if (!near(a) && !near(b))
            ++blended;
    }
    return blended;
}

void tst_QCanvas2DItem::textureSize_data()
{
    QTest::addColumn<QSizeF>("scale"); // of the texture, times the item size and dpr
    QTest::addColumn<bool>("sharpX");
    QTest::addColumn<bool>("sharpY");

    QTest::newRow("default") << QSizeF() << false << false;
    QTest::newRow("scene") << QSizeF(4, 4) << true << true;
    QTest::newRow("stretched") << QSizeF(4, 1) << true << false;
    QTest::newRow("stretchedY") << QSizeF(1, 4) << false << true;
}

void tst_QCanvas2DItem::textureSize()
{
    QFETCH(QSizeF, scale);
    QFETCH(bool, sharpX);
    QFETCH(bool, sharpY);

    auto view = createView();
    QVERIFY(view);
    QObject *canvas = view->rootObject()->property("canvas").value<QObject *>();
    QVERIFY(canvas);
    QTRY_COMPARE(view->rootObject()->property("paintCount").toInt(), 1);

    const qreal dpr = view->effectiveDevicePixelRatio();
    if (!scale.isEmpty()) {
        canvas->setProperty("textureSize", QSize(qCeil(40 * dpr * scale.width()),
                                                 qCeil(40 * dpr * scale.height())));
    }

    // The canvas covers 160x160 in the window. The drawing keeps the
    // coordinates of the item: the edges of the colors are at 80.
    const auto scaled = [dpr](qreal v) { return int(v * dpr); };
    const int n = scaled(40);
    int blendedX = -1;
    int blendedY = -1;
    // About 2 blended pixels at a sharp edge, 8 when scaled up from the item size
    const auto matches = [&] {
        const QImage image = view->grabWindow();
        if (image.pixel(scaled(40), scaled(80)) != qRgb(255, 0, 0)
            || image.pixel(scaled(120), scaled(40)) != qRgb(0, 0, 255)
            || image.pixel(scaled(120), scaled(120)) != qRgb(0, 255, 0)
            || image.pixel(scaled(120), scaled(180)) != qRgb(255, 255, 255)) {
            return false;
        }
        blendedX = blendedPixels(image, QPoint(scaled(60), scaled(40)), QPoint(1, 0), n,
                                 qRgb(255, 0, 0), qRgb(0, 0, 255));
        blendedY = blendedPixels(image, QPoint(scaled(120), scaled(60)), QPoint(0, 1), n,
                                 qRgb(0, 0, 255), qRgb(0, 255, 0));
        return (blendedX <= 3) == sharpX && (blendedY <= 3) == sharpY;
    };
    QTRY_VERIFY2(matches(), qPrintable(u"blended x %1 y %2"_s.arg(blendedX).arg(blendedY)));

    // Repainting isn't needed for a new size
    QCOMPARE(view->rootObject()->property("paintCount").toInt(), 1);
}

QTEST_MAIN(tst_QCanvas2DItem)

#include "tst_qcanvas2ditem.moc"
