// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#include <QTest>
#include <QSignalSpy>
#include <QtQuick/qquickwindow.h>
#include <QtQuick/qquickitem.h>
#include <QtGui/qimage.h>
#include <QtCanvasPainter/qcanvaspainter.h>
#include <QtCanvasPainter/qcanvaspainteritem.h>
#include <QtCanvasPainter/qcanvaspainteritemrenderer.h>

#include <atomic>
#include <memory>

using namespace Qt::StringLiterals;

// Red on the left half, blue on the top right and green on the bottom right,
// in the coordinates of a 40x40 item.
class TestRenderer : public QCanvasPainterItemRenderer
{
public:
    std::atomic<int> *paintSize;

    explicit TestRenderer(std::atomic<int> *size) : paintSize(size) { }

    void paint(QCanvasPainter *p) override
    {
        paintSize->store(int(width()) * 1000 + int(height()));
        p->setFillStyle(QColor(255, 0, 0));
        p->fillRect(0, 0, 20, 40);
        // Keeps the scale to the texture
        p->setTransform(QTransform());
        p->setFillStyle(QColor(0, 0, 255));
        p->fillRect(20, 0, 20, 20);
        p->reset();
        p->setFillStyle(QColor(0, 255, 0));
        p->fillRect(20, 20, 20, 20);
    }
};

class TestItem : public QCanvasPainterItem
{
public:
    mutable std::atomic<int> paintSize = 0;

    TestItem(QQuickItem *parent) : QCanvasPainterItem(parent)
    {
        setFillColor(Qt::white);
    }

protected:
    QCanvasPainterItemRenderer *createItemRenderer() const override
    {
        return new TestRenderer(&paintSize);
    }
};

class tst_QCanvasPainterItem : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void textureSizeProperty();
    void textureSize_data();
    void textureSize();
    void textureSizeResize();
};

void tst_QCanvasPainterItem::initTestCase()
{
    if (QGuiApplication::platformName() == "offscreen"_L1
        || QGuiApplication::platformName() == "minimal"_L1) {
        QSKIP("Rendering requires a native platform");
    }
#ifdef Q_OS_ANDROID
    QSKIP("The grabbed window does not show the canvas on Android");
#endif
}

struct Scene
{
    std::unique_ptr<QQuickWindow> window;
    TestItem *item = nullptr;
};

// A 40x40 item scaled 4 times
static Scene createScene()
{
    Scene s;
    s.window = std::make_unique<QQuickWindow>();
    s.window->resize(200, 200);
    s.window->setColor(Qt::white);
    auto *zoom = new QQuickItem(s.window->contentItem());
    zoom->setSize(QSizeF(40, 40));
    zoom->setTransformOrigin(QQuickItem::TopLeft);
    zoom->setScale(4);
    s.item = new TestItem(zoom);
    s.item->setSize(QSizeF(40, 40));
    s.window->show();
    if (!QTest::qWaitForWindowExposed(s.window.get()))
        s.window.reset();
    return s;
}

void tst_QCanvasPainterItem::textureSizeProperty()
{
    Scene s = createScene();
    QVERIFY(s.window);
    TestItem *item = s.item;
    QSignalSpy spy(item, &QCanvasPainterItem::textureSizeChanged);

    QCOMPARE(item->textureSize(), QSize(0, 0));
    item->setTextureSize(QSize(160, 80));
    QCOMPARE(item->textureSize(), QSize(160, 80));
    QCOMPARE(item->fixedColorBufferWidth(), 160);
    QCOMPARE(item->fixedColorBufferHeight(), 80);
    QCOMPARE(spy.count(), 1);
    item->setTextureSize(QSize(160, 80));
    QCOMPARE(spy.count(), 1);

    // An empty size is the default
    item->setTextureSize(QSize(160, 0));
    QCOMPARE(item->textureSize(), QSize(0, 0));
    QCOMPARE(item->fixedColorBufferWidth(), 0);
    QCOMPARE(item->fixedColorBufferHeight(), 0);
    QCOMPARE(spy.count(), 2);

    // The fixed color buffer size replaces it, also the other dimension
    item->setTextureSize(QSize(160, 80));
    QCOMPARE(spy.count(), 3);
    item->setFixedColorBufferWidth(100);
    QCOMPARE(item->textureSize(), QSize(0, 0));
    QCOMPARE(item->fixedColorBufferWidth(), 100);
    QCOMPARE(item->fixedColorBufferHeight(), 0);
    QCOMPARE(spy.count(), 4);
    item->setTextureSize(QSize(160, 80));
    item->setFixedColorBufferHeight(50);
    QCOMPARE(item->textureSize(), QSize(0, 0));
    QCOMPARE(item->fixedColorBufferWidth(), 0);
    QCOMPARE(item->fixedColorBufferHeight(), 50);
    QCOMPARE(spy.count(), 6);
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

void tst_QCanvasPainterItem::textureSize_data()
{
    QTest::addColumn<QSizeF>("scale"); // of the texture, times the item size and dpr
    QTest::addColumn<bool>("sharpX");
    QTest::addColumn<bool>("sharpY");

    QTest::newRow("default") << QSizeF() << false << false;
    QTest::newRow("scene") << QSizeF(4, 4) << true << true;
    QTest::newRow("stretched") << QSizeF(4, 1) << true << false;
    QTest::newRow("stretchedY") << QSizeF(1, 4) << false << true;
}

void tst_QCanvasPainterItem::textureSize()
{
    QFETCH(QSizeF, scale);
    QFETCH(bool, sharpX);
    QFETCH(bool, sharpY);

    Scene s = createScene();
    QVERIFY(s.window);
    const qreal dpr = s.window->effectiveDevicePixelRatio();
    if (!scale.isEmpty()) {
        s.item->setTextureSize(QSize(qCeil(40 * dpr * scale.width()),
                                     qCeil(40 * dpr * scale.height())));
    }

    // The item covers 160x160 in the window. The painting keeps the
    // coordinates of the item: the edges of the colors are at 80.
    const auto scaled = [dpr](qreal v) { return int(v * dpr); };
    const int n = scaled(40);
    int blendedX = -1;
    int blendedY = -1;
    // About 2 blended pixels at a sharp edge, 8 when scaled up from the item size
    const auto matches = [&] {
        const QImage image = s.window->grabWindow();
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

    // The renderer has the size of the item
    QCOMPARE(s.item->paintSize.load(), 40 * 1000 + 40);
}

// The painting follows the item size with the same texture size
void tst_QCanvasPainterItem::textureSizeResize()
{
    Scene s = createScene();
    QVERIFY(s.window);
    const qreal dpr = s.window->effectiveDevicePixelRatio();
    s.item->setTextureSize(QSize(qCeil(160 * dpr), qCeil(160 * dpr)));
    QTRY_COMPARE(s.item->paintSize.load(), 40 * 1000 + 40);

    // Stretched to 40x20: the item covers 160x80 in the window
    s.item->setHeight(20);
    QTRY_COMPARE(s.item->paintSize.load(), 40 * 1000 + 20);
    const auto scaled = [dpr](qreal v) { return int(v * dpr); };
    const auto matches = [&] {
        const QImage image = s.window->grabWindow();
        return image.pixel(scaled(40), scaled(40)) == qRgb(255, 0, 0)
                && image.pixel(scaled(120), scaled(40)) == qRgb(0, 0, 255)
                && image.pixel(scaled(120), scaled(120)) == qRgb(255, 255, 255);
    };
    QTRY_VERIFY(matches());
}

QTEST_MAIN(tst_QCanvasPainterItem)

#include "tst_qcanvaspainteritem.moc"
