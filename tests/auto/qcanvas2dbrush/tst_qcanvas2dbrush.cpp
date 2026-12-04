// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#include <QTest>
#include <QtQuick/qquickview.h>
#include <QtQuick/qquickitem.h>
#include <QtQuick/qquickimageprovider.h>
#include <QtQml/qqmlengine.h>
#include <QtGui/qsurfaceformat.h>
#include <QtQml/qjsvalue.h>
#include <QtGui/qimage.h>
#include <QtGui/qvector4d.h>
#include <QtCore/qfile.h>
#include <QtCore/qtemporarydir.h>

#include <atomic>
#include <memory>

using namespace Qt::StringLiterals;

// Images that never finish loading
class PendingResponse : public QQuickImageResponse
{
public:
    QQuickTextureFactory *textureFactory() const override { return nullptr; }
};

class PendingImageProvider : public QQuickAsyncImageProvider
{
public:
    QQuickImageResponse *requestImageResponse(const QString &, const QSize &) override
    {
        return new PendingResponse;
    }
};

class tst_QCanvas2DBrush : public QObject
{
    Q_OBJECT

public:
    static void initMain()
    {
#ifdef Q_OS_MACOS
        // The shaders need GLSL 1.50 or later
        QSurfaceFormat format = QSurfaceFormat::defaultFormat();
        format.setVersion(4, 1);
        format.setProfile(QSurfaceFormat::CoreProfile);
        QSurfaceFormat::setDefaultFormat(format);
#endif
    }

private slots:
    void initTestCase();
    void fileBrush();
    void styles();
    void retryFailedFile();
    void loadingTexture();
    void textureBrush();
    void keptTextureBrush();
    void restoreTexture();
    void animation();
    void strokeFrame();
    void textureFiltering();
    void properties();
    void seekKeptBrush();

private:
    std::unique_ptr<QQuickView> createView(const QString &mode,
                                           const QVariantMap &properties = {});
    QVariantMap results(QQuickView *view) const;
    QRgb centerPixel(QQuickView *view) const;
    QRgb pixel(QQuickView *view, int x, int y) const;
};

void tst_QCanvas2DBrush::initTestCase()
{
    if (QGuiApplication::platformName() == "offscreen"_L1
        || QGuiApplication::platformName() == "minimal"_L1) {
        QSKIP("Rendering requires a native platform");
    }
#ifdef Q_OS_ANDROID
    QSKIP("The grabbed window does not show the canvas on Android");
#endif
}

std::unique_ptr<QQuickView> tst_QCanvas2DBrush::createView(const QString &mode,
                                                           const QVariantMap &properties)
{
    auto view = std::make_unique<QQuickView>();
    QVariantMap initialProperties = properties;
    initialProperties.insert(u"mode"_s, mode);
    view->setInitialProperties(initialProperties);
    view->engine()->addImageProvider(u"pending"_s, new PendingImageProvider);
    view->setSource(QUrl(u"qrc:/data/brushes.qml"_s));
    if (view->status() != QQuickView::Ready) {
        qWarning() << view->errors();
        return nullptr;
    }
    view->show();
    if (!QTest::qWaitForWindowExposed(view.get()))
        return nullptr;
    return view;
}

QVariantMap tst_QCanvas2DBrush::results(QQuickView *view) const
{
    return view->rootObject()->property("results").value<QJSValue>().toVariant().toMap();
}

// The window can be larger than the 100 x 100 root item, such as when it is
// shown full screen
QRgb tst_QCanvas2DBrush::centerPixel(QQuickView *view) const
{
    return pixel(view, 50, 50);
}

void tst_QCanvas2DBrush::fileBrush()
{
    QTest::ignoreMessage(QtWarningMsg,
                         QRegularExpression(u"No uniform called.*unknown"_s));
    QTest::ignoreMessage(QtWarningMsg,
                         QRegularExpression(u".*Missing\\.qcb.*"_s));
    QTest::ignoreMessage(QtWarningMsg,
                         QRegularExpression(u".*createCustomBrush\\(\\): Failed to create.*"_s));
    QTest::ignoreMessage(QtWarningMsg,
                         QRegularExpression(u".*Not a valid file.*SolidBrush\\.frag\\.qsb.*"_s));
    QTest::ignoreMessage(QtWarningMsg,
                         QRegularExpression(u".*createCustomBrush\\(\\): Failed to create.*"_s));
    // A brush file as an absolute local path
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    for (const QString &file : { u"SolidBrush.qcb"_s, u"SolidBrush.frag.qsb"_s })
        QVERIFY(QFile::copy(u":/brushes/"_s + file, dir.filePath(file)));
    auto view = createView(u"file"_s,
                           { { u"absoluteBrush"_s, dir.filePath(u"SolidBrush.qcb"_s) } });
    QVERIFY(view);
    QTRY_VERIFY(view->rootObject()->property("paintCount").toInt() > 0);

    const QVariantMap r = results(view.get());
    QVERIFY(r.value(u"valid"_s).toBool());
    QCOMPARE(r.value(u"uniformNames"_s).toStringList(),
             QStringList({ u"baseColor"_s, u"offset"_s, u"weights"_s, u"cells"_s }));
    QVERIFY(r.value(u"textureNames"_s).toStringList().isEmpty());
    QVERIFY(!r.value(u"animationRunning"_s).toBool());

    // Color names are converted to premultiplied colors
    QVERIFY(r.value(u"setColor"_s).toBool());
    QCOMPARE(r.value(u"color"_s).value<QVector4D>(), QVector4D(0, 1, 0, 1));
    QVERIFY(r.value(u"setOffset"_s).toBool());
    QCOMPARE(r.value(u"offset"_s).value<QVector2D>(), QVector2D(1, 2));
    QVERIFY(r.value(u"setOffsetArray"_s).toBool());
    QCOMPARE(r.value(u"offsetArray"_s).value<QVector2D>(), QVector2D(3, 4));
    QVERIFY(r.value(u"setWeights"_s).toBool());
    const QVariantList weights = r.value(u"weights"_s).toList();
    QCOMPARE(weights.size(), 2);
    QCOMPARE(weights.at(0).toFloat(), 0.25f);
    QCOMPARE(weights.at(1).toFloat(), 0.5f);
    QVERIFY(r.value(u"setCells"_s).toBool());
    QCOMPARE(r.value(u"cells"_s).toPoint(), QPoint(2, 4));
    QVERIFY(r.value(u"setCellsSize"_s).toBool());
    QCOMPARE(r.value(u"cellsSize"_s).toPoint(), QPoint(5, 6));
    QVERIFY(!r.value(u"setUnknown"_s).toBool());

    // Relative URLs, urls, absolute paths, plain shaders, and missing files
    QVERIFY(r.value(u"relativeValid"_s).toBool());
    QVERIFY(r.value(u"urlValid"_s).toBool());
    QVERIFY(r.value(u"absoluteValid"_s).toBool());
    QVERIFY(!r.value(u"qsbValid"_s).toBool());
    QVERIFY(!r.value(u"missingValid"_s).toBool());

    QCOMPARE(centerPixel(view.get()), qRgb(0, 255, 0));

    // Changing the canvas renders the previous paint again
    QObject *canvas = view->rootObject()->findChild<QObject *>(u"canvas"_s);
    QVERIFY(canvas);
    std::atomic_int frames = 0;
    connect(view.get(), &QQuickWindow::frameSwapped, this,
            [&frames] { ++frames; }, Qt::DirectConnection);
    canvas->setProperty("fillColor", QColor(Qt::white));
    QTRY_VERIFY(frames >= 1);
    QCOMPARE(centerPixel(view.get()), qRgb(0, 255, 0));
    QCOMPARE(view->rootObject()->property("paintCount").toInt(), 1);
}

// The getters of fillStyle and strokeStyle return the brush in use
void tst_QCanvas2DBrush::styles()
{
    auto view = createView(u"styles"_s);
    QVERIFY(view);
    QTRY_VERIFY(view->rootObject()->property("paintCount").toInt() > 0);

    const QVariantMap r = results(view.get());
    QCOMPARE(r.value(u"fill"_s).toString(), u"object"_s);
    QCOMPARE(r.value(u"stroke"_s).toString(), u"object"_s);
    QCOMPARE(r.value(u"savedFill"_s).toString(), u"#ff0000"_s);
    QCOMPARE(r.value(u"restoredFill"_s).toString(), u"object"_s);
    QCOMPARE(r.value(u"restoredStroke"_s).toString(), u"object"_s);
    QCOMPARE(r.value(u"invalidFill"_s).toString(), u"object"_s);
    QCOMPARE(r.value(u"colorFill"_s).toString(), u"#00ff00"_s);

    // Assigning the getter values keeps the brush
    QCOMPARE(pixel(view.get(), 25, 50), qRgb(0, 0, 255));
    QCOMPARE(pixel(view.get(), 75, 50), qRgb(0, 0, 255));
}

// A brush file that failed to load is loaded again after it changes
void tst_QCanvas2DBrush::retryFailedFile()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u".*Unable to load file.*"_s));
    QTest::ignoreMessage(QtWarningMsg,
                         QRegularExpression(u".*createCustomBrush\\(\\): Failed to create.*"_s));
    auto view = createView(u"retry"_s,
                           { { u"absoluteBrush"_s, dir.filePath(u"SolidBrush.qcb"_s) } });
    QVERIFY(view);
    QTRY_VERIFY(view->rootObject()->property("paintCount").toInt() > 0);
    QVERIFY(!results(view.get()).value(u"valid"_s).toBool());

    for (const QString &file : { u"SolidBrush.qcb"_s, u"SolidBrush.frag.qsb"_s })
        QVERIFY(QFile::copy(u":/brushes/"_s + file, dir.filePath(file)));
    QObject *canvas = view->rootObject()->findChild<QObject *>(u"canvas"_s);
    QVERIFY(canvas);
    QMetaObject::invokeMethod(canvas, "requestPaint");
    QTRY_VERIFY(view->rootObject()->property("paintCount").toInt() > 1);
    QVERIFY(results(view.get()).value(u"valid"_s).toBool());
    QTRY_COMPARE(centerPixel(view.get()), qRgb(255, 0, 0));
}

// The texture of an image still loading is transparent
void tst_QCanvas2DBrush::loadingTexture()
{
    auto view = createView(u"loading"_s);
    QVERIFY(view);
    QTRY_VERIFY(view->rootObject()->property("paintCount").toInt() > 0);
    QVERIFY(results(view.get()).value(u"setTexture"_s).toBool());
    QCOMPARE(centerPixel(view.get()), qRgb(255, 0, 255));
}

// A texture set to a brush kept in a property
void tst_QCanvas2DBrush::keptTextureBrush()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QImage image(4, 4, QImage::Format_RGBA8888);
    image.fill(Qt::blue);
    const QString imageFile = dir.filePath(u"blue.png"_s);
    QVERIFY(image.save(imageFile));

    auto view = createView(u"keptTexture"_s,
                           { { u"imageUrl"_s, QUrl::fromLocalFile(imageFile) } });
    QVERIFY(view);
    QTRY_VERIFY(view->rootObject()->property("paintCount").toInt() > 0);
    QVERIFY(results(view.get()).value(u"setTexture"_s).toBool());
    QTRY_COMPARE(centerPixel(view.get()), qRgb(0, 0, 255));
}

void tst_QCanvas2DBrush::textureBrush()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QImage image(4, 4, QImage::Format_RGBA8888);
    image.fill(Qt::blue);
    const QString imageFile = dir.filePath(u"blue.png"_s);
    QVERIFY(image.save(imageFile));

    auto view = createView(u"texture"_s,
                           { { u"imageUrl"_s, QUrl::fromLocalFile(imageFile) } });
    QVERIFY(view);
    QTRY_VERIFY(view->rootObject()->property("paintCount").toInt() > 0);

    const QVariantMap r = results(view.get());
    QCOMPARE(r.value(u"textureNames"_s).toStringList(), QStringList(u"source"_s));
    QVERIFY(r.value(u"setTexture"_s).toBool());

    // The image is loaded asynchronously and painted again after loading
    QTRY_COMPARE(centerPixel(view.get()), qRgb(0, 0, 255));
}

// restore() sets the brush again also when it differs only in its texture
void tst_QCanvas2DBrush::restoreTexture()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QImage image(4, 4, QImage::Format_RGBA8888);
    image.fill(Qt::blue);
    const QString blueFile = dir.filePath(u"blue.png"_s);
    QVERIFY(image.save(blueFile));
    image.fill(Qt::red);
    const QString redFile = dir.filePath(u"red.png"_s);
    QVERIFY(image.save(redFile));

    auto view = createView(u"restore"_s,
                           { { u"imageUrl"_s, QUrl::fromLocalFile(blueFile) },
                             { u"secondImageUrl"_s, QUrl::fromLocalFile(redFile) } });
    QVERIFY(view);
    QTRY_COMPARE(pixel(view.get(), 25, 50), qRgb(255, 0, 0));
    QTRY_COMPARE(pixel(view.get(), 75, 50), qRgb(0, 0, 255));
}

void tst_QCanvas2DBrush::animation()
{
    auto view = createView(u"animation"_s);
    QVERIFY(view);
    QQuickItem *root = view->rootObject();
    QTRY_COMPARE(root->property("paintCount").toInt(), 1);
    // The animation is not running by default
    QVERIFY(!results(view.get()).value(u"animationRunning"_s).toBool());
    QCOMPARE(root->property("brushTime").toReal(), 0.0);

    std::atomic_int frames = 0;
    connect(view.get(), &QQuickWindow::frameSwapped, this,
            [&frames] { ++frames; }, Qt::DirectConnection);

    // The animated brush keeps rendering frames without painting again
    QTRY_VERIFY(frames >= 5);
    QCOMPARE(root->property("paintCount").toInt(), 1);
    QCOMPARE(qRed(centerPixel(view.get())), 255);

    // The brush kept in a property continues its animation, so starting it
    // again in the next paint does not restart it
    QObject *canvas = root->findChild<QObject *>(u"canvas"_s);
    QVERIFY(canvas);
    QMetaObject::invokeMethod(canvas, "requestPaint");
    QTRY_COMPARE(root->property("paintCount").toInt(), 2);
    QVariantMap r = results(view.get());
    QVERIFY(r.value(u"animationRunning"_s).toBool());
    QVERIFY(root->property("brushTime").toReal() > 0.0);
    // The other brushes of the same file have their own animations
    QCOMPARE(r.value(u"pausedTime"_s).toReal(), 1.0);
    QCOMPARE(r.value(u"created"_s).toList(), QVariantList({ false, 0.0 }));

    // Pausing keeps the time of the brush
    root->setProperty("animate", false);
    QMetaObject::invokeMethod(canvas, "requestPaint");
    QTRY_COMPARE(root->property("paintCount").toInt(), 3);
    const qreal pausedTime = root->property("brushTime").toReal();

    // The brush stays paused at the same time in the next paint, and
    // resumes from it
    root->setProperty("animate", true);
    QMetaObject::invokeMethod(canvas, "requestPaint");
    QTRY_COMPARE(root->property("paintCount").toInt(), 4);
    QVERIFY(!results(view.get()).value(u"animationRunning"_s).toBool());
    QCOMPARE(root->property("brushTime").toReal(), pausedTime);
    frames = 0;
    QTRY_VERIFY(frames >= 5);
    QCOMPARE(root->property("paintCount").toInt(), 4);
}

QRgb tst_QCanvas2DBrush::pixel(QQuickView *view, int x, int y) const
{
    const QImage image = view->grabWindow();
    const qreal scale = qreal(image.width()) / view->width();
    return image.pixel(int(x * scale), int(y * scale));
}

void tst_QCanvas2DBrush::strokeFrame()
{
    auto view = createView(u"frame"_s);
    QVERIFY(view);
    QTRY_VERIFY(view->rootObject()->property("paintCount").toInt() > 0);

    // The tangent points to the left, and the right-hand side is up
    auto near = [](int value, int expected) { return qAbs(value - expected) <= 8; };
    QTRY_VERIFY(near(qRed(pixel(view.get(), 50, 50)), 0));
    QRgb c = pixel(view.get(), 50, 50);
    QVERIFY(near(qGreen(c), 128));
    QVERIFY(near(qBlue(c), 128));
    c = pixel(view.get(), 50, 40);
    QVERIFY2(near(qBlue(c), 191), qPrintable(QString::number(qBlue(c))));
    c = pixel(view.get(), 50, 60);
    QVERIFY2(near(qBlue(c), 64), qPrintable(QString::number(qBlue(c))));
}

void tst_QCanvas2DBrush::textureFiltering()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    // A checker of single pixels
    QImage checker(256, 256, QImage::Format_RGBA8888);
    for (int y = 0; y < checker.height(); ++y) {
        for (int x = 0; x < checker.width(); ++x)
            checker.setPixel(x, y, (x + y) % 2 ? 0xffffffff : 0xff000000);
    }
    const QString checkerFile = dir.filePath(u"checker.png"_s);
    QVERIFY(checker.save(checkerFile));
    // A black and a white pixel
    QImage pair(2, 1, QImage::Format_RGBA8888);
    pair.setPixel(0, 0, 0xff000000);
    pair.setPixel(1, 0, 0xffffffff);
    const QString pairFile = dir.filePath(u"pair.png"_s);
    QVERIFY(pair.save(pairFile));

    auto view = createView(u"filtering"_s,
                           { { u"imageUrl"_s, QUrl::fromLocalFile(checkerFile) },
                             { u"secondImageUrl"_s, QUrl::fromLocalFile(pairFile) } });
    QVERIFY(view);
    // The images are loaded asynchronously and painted again after loading
    QTRY_VERIFY(qRed(pixel(view.get(), 75, 62)) > 200);

    const QVariantMap r = results(view.get());
    QVERIFY(r.value(u"setSharp"_s).toBool());
    QVERIFY(r.value(u"setSmooth"_s).toBool());

    const QImage image = view->grabWindow();
    const qreal scale = qreal(image.width()) / view->width();
    // The largest difference from the average gray inside the rectangle
    auto maxDeviation = [&](int left) {
        int result = 0;
        for (int y = 4; y < 28; ++y) {
            for (int x = left + 4; x < left + 28; ++x) {
                const QRgb c = image.pixel(int(x * scale), int(y * scale));
                result = qMax(result, qAbs(qGreen(c) - 128));
            }
        }
        return result;
    };
    // Without mipmaps, the minified checker aliases. The same image with
    // mipmaps is a different texture, and it is smooth gray.
    const int sharpDeviation = maxDeviation(0);
    QVERIFY2(sharpDeviation > 64, qPrintable(QString::number(sharpDeviation)));
    const int smoothDeviation = maxDeviation(50);
    QVERIFY2(smoothDeviation <= 12, qPrintable(QString::number(smoothDeviation)));

    // Without smoothing, the left half is black. With it, it is a gradient.
    const int nearestLeft = qRed(image.pixel(int(40 * scale), int(62 * scale)));
    QVERIFY2(nearestLeft < 8, qPrintable(QString::number(nearestLeft)));
    const int linearLeft = qRed(image.pixel(int(40 * scale), int(87 * scale)));
    QVERIFY2(linearLeft > 30 && linearLeft < 130, qPrintable(QString::number(linearLeft)));
}

// The values are properties, and the setters of 6.12 still work
void tst_QCanvas2DBrush::properties()
{
    auto view = createView(u"properties"_s);
    QVERIFY(view);
    QTRY_VERIFY(view->rootObject()->property("paintCount").toInt() > 0);
    const QVariantMap r = results(view.get());

    const QVariantList linear = r.value(u"linear"_s).toList();
    QCOMPARE(linear.at(0).toPointF(), QPointF(1, 2));
    QCOMPARE(linear.at(1).toPointF(), QPointF(3, 4));
    QCOMPARE(r.value(u"linearChanged"_s).toPointF(), QPointF(5, 6));

    const QVariantList shadow = r.value(u"shadow"_s).toList();
    QCOMPARE(shadow.at(0).toReal(), 2.0);
    QCOMPARE(shadow.at(1).toReal(), 3.0);
    QCOMPARE(shadow.at(2).value<QColor>(), QColor(Qt::red));
    QCOMPARE(shadow.at(3).toReal(), 4.0);
    QVERIFY(shadow.at(4).toRectF().contains(QRectF(0, 0, 10, 10)));

    const QVariantList grid = r.value(u"grid"_s).toList();
    QCOMPARE(grid.at(0).toSizeF(), QSizeF(4, 5));
    QCOMPARE(grid.at(1).value<QColor>(), QColor(Qt::blue));

    const QVariantList brush = r.value(u"brush"_s).toList();
    QVERIFY(brush.at(0).toBool());
    QVERIFY(brush.at(1).toReal() >= 2.0);
}

// The brush in the property gets the new time
void tst_QCanvas2DBrush::seekKeptBrush()
{
    auto view = createView(u"seek"_s);
    QVERIFY(view);
    QTRY_VERIFY(view->rootObject()->property("paintCount").toInt() > 0);
    const QVariantMap r = results(view.get());
    QCOMPARE(r.value(u"propertyTime"_s).toReal(), 5.0);
    QCOMPARE(r.value(u"setterTime"_s).toReal(), 7.0);
}

QTEST_MAIN(tst_QCanvas2DBrush)

#include "tst_qcanvas2dbrush.moc"
