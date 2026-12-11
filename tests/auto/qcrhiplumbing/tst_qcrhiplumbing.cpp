// Copyright (C) 2025 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

// Frame capture needs qtbase built with the graphicsframecapture feature
// enabled. The feature flag is private, so cannot test for it in an
// application. Just enable it manually, when this is wanted.
// May cause warnings and some test cases failing, that is as expected.
//#define FRAME_CAPTURE

#include <QTest>
#include <algorithm>
#include <array>
#include <memory>
#include <vector>
#include <rhi/qrhi.h>
#include <QFont>
#include <QRawFont>
#include <QGlyphRun>
#include <QtCore/qset.h>
#include <QTextLayout>

#ifdef FRAME_CAPTURE
#include <QtGui/private/qgraphicsframecapture_p.h>
#endif

#include "qcanvaspainter.h"
#include "qcanvaspainterfactory.h"
#include "qcanvasrhipaintdriver.h"
#include "qcanvasimagepattern.h"
#include "qcanvaspath.h"
#include "qcanvascustombrush.h"
#include <QtCanvasPainter/private/qcanvaspainterfactory_p.h>
#include <QtCanvasPainter/private/qcanvaspainter_p.h>
#include <QtCanvasPainter/private/qcpainterengine_p.h>
#include <QtCanvasPainter/private/qcpainterrhirenderer_p.h>
#include <QtCanvasPainter/private/qcanvascustombrush_p.h>
#include <QtCanvasPainter/private/qcanvasshaderprogram_p.h>
#include <QtCore/qfile.h>

#if QT_CONFIG(opengl)
#include <QOffscreenSurface>
#include <QtGui/private/qguiapplication_p.h>
#include <qpa/qplatformintegration.h>
#define TST_GL
#endif

using namespace Qt::StringLiterals;

// Loads a baked shader, to construct a brush from QShaders
static QShader qsb(const QString &fileName)
{
    QFile f(fileName);
    return f.open(QIODevice::ReadOnly) ? QShader::fromSerialized(f.readAll()) : QShader();
}

#if QT_CONFIG(vulkan)
#include <QVulkanInstance>
#define TST_VK
#endif

#ifdef Q_OS_WIN
#define TST_D3D11
#define TST_D3D12
#endif

#if QT_CONFIG(metal)
#define TST_MTL
#endif

Q_DECLARE_METATYPE(QRhi::Implementation)
Q_DECLARE_METATYPE(QRhiInitParams *)

class tst_CanvasRhiRendering : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();

    void rhiTestData();
    void create_data();
    void create();
    void createShared_data();
    void createShared();
    void render_data();
    void render();
    void renderWithDepthTest_data();
    void renderWithDepthTest();
    void canvasRender_data();
    void canvasRender();
    void canvasGrab_data();
    void canvasGrab();
    void canvasGrabContext_data();
    void canvasGrabContext();
    void canvasRenderMipMap_data();
    void canvasRenderMipMap();
    void canvasRenderHqStroking_data();
    void canvasRenderHqStroking();
    void canvasRenderPathGroups_data();
    void canvasRenderPathGroups();
    void canvasRenderGlyphEviction_data();
    void canvasRenderGlyphEviction();
    void canvasRenderEmojiGlyphEviction_data();
    void canvasRenderEmojiGlyphEviction();
    void customBrushRender_data();
    void customBrushRender();
    void canvasBrushRender_data();
    void canvasBrushRender();
    void strokeDistanceRender_data();
    void strokeDistanceRender();
    void strokeDistanceAtJoins_data();
    void strokeDistanceAtJoins();
    void strokeDistanceInDefines_data();
    void strokeDistanceInDefines();
    void strokeDistanceTransformed_data();
    void strokeDistanceTransformed();
    void strokeTangentAtLargeScale_data();
    void strokeTangentAtLargeScale();
    void strokeDistanceDashes_data();
    void strokeDistanceDashes();
    void strokeDataRebuiltInFrame_data();
    void strokeDataRebuiltInFrame();
    void strokeInputsInVertexShader_data();
    void strokeInputsInVertexShader();
    void movedFillStencil_data();
    void movedFillStencil();
    void discardedFillStencil_data();
    void discardedFillStencil();
    void overlappingCustomFill_data();
    void overlappingCustomFill();
    void movedShapeClip_data();
    void movedShapeClip();
    void clearRectWithCustomBrush_data();
    void clearRectWithCustomBrush();
    void strokeFrameRender_data();
    void strokeFrameRender();
    void strokeFrameMirrored_data();
    void strokeFrameMirrored();
    void strokeFrameStreams();
    void strokeFrameOverhead_data();
    void strokeFrameOverhead();
    void multiPathRender_data();
    void multiPathRender();
    void cachedPathVariantsUpdate_data();
    void cachedPathVariantsUpdate();
    void cachedStrokeScale_data();
    void cachedStrokeScale();
    void cachedPathMirrored_data();
    void cachedPathMirrored();
    void cachedPathTransformedClip_data();
    void cachedPathTransformedClip();
    void lineDashRender_data();
    void lineDashRender();
    void cachedFillScale_data();
    void cachedFillScale();
    void cachedCurveScale_data();
    void cachedCurveScale();
    void cachedPathDevicePixelRatio_data();
    void cachedPathDevicePixelRatio();
    void tessellationLevelLimit_data();
    void tessellationLevelLimit();
    void zeroSizeCurves_data();
    void zeroSizeCurves();
    void perspectiveTransformIgnored();
    void restoreClip_data();
    void restoreClip();
    void pathWindingNotKept_data();
    void pathWindingNotKept();
    void clockwiseFillWithoutWindingEnforce_data();
    void clockwiseFillWithoutWindingEnforce();
    void shapeDirection_data();
    void shapeDirection();
    void textLineBreaks_data();
    void textLineBreaks();
    void customBrushTextureFiltering_data();
    void customBrushTextureFiltering();
    void customBrushLocalSpace_data();
    void customBrushLocalSpace();
    void customBrushCanvasSpace_data();
    void customBrushCanvasSpace();
    void customBrushMaxTextures_data();
    void customBrushMaxTextures();
    void cachedPathGroupUploads_data();
    void cachedPathGroupUploads();

private:
    void setWindowType(QWindow *window, QRhi::Implementation impl);

    struct RenderTarget
    {
        QRhiTexture *tex = nullptr;
        QRhiRenderBuffer *ds = nullptr;
        QRhiTextureRenderTarget *rt = nullptr;
        QRhiRenderPassDescriptor *rp = nullptr;
        static void deleter(RenderTarget *rt) {
            delete rt->tex;
            delete rt->ds;
            delete rt->rt;
            delete rt->rp;
        }
    };
    using RenderTargetPtr = std::unique_ptr<RenderTarget, decltype(&RenderTarget::deleter)>;
    RenderTargetPtr createRenderTarget(QRhi *rhi);

    struct {
        QRhiNullInitParams null;
#ifdef TST_GL
        QRhiGles2InitParams gl;
#endif
#ifdef TST_VK
        QRhiVulkanInitParams vk;
#endif
#ifdef TST_D3D11
        QRhiD3D11InitParams d3d11;
#endif
#ifdef TST_D3D12
        QRhiD3D12InitParams d3d12;
#endif
#ifdef TST_MTL
        QRhiMetalInitParams mtl;
#endif
    } initParams;

#ifdef TST_VK
    QVulkanInstance vulkanInstance;
#endif
#ifdef TST_GL
    QOffscreenSurface *fallbackSurface = nullptr;
#endif
#ifdef FRAME_CAPTURE
    std::unique_ptr<QGraphicsFrameCapture> m_cap;
#endif

    QRhi::Flags rhiCreateFlags;
};

#ifdef FRAME_CAPTURE
// must be done very early, before any QRhi is ever created (RenderDoc hooking limitations etc.)
static std::unique_ptr<QGraphicsFrameCapture> createFrameCapture()
{
    std::unique_ptr<QGraphicsFrameCapture> cap(new QGraphicsFrameCapture);
    return cap;
}

static void configureFrameCapture(QGraphicsFrameCapture *cap, QRhi *rhi)
{
    if (rhi->backend() == QRhi::Null)
        return;

    cap->setRhi(rhi);
}

static void startFrameCapture(QGraphicsFrameCapture *cap, QRhi *rhi, const char *filePrefix)
{
    if (!cap->isLoaded())
        return;

    const QString capPrefix = QString::asprintf("%s_%s", filePrefix, rhi->backendName());
    cap->setCapturePrefix(capPrefix);
    cap->setCapturePath(QLatin1String("."));
    cap->startCaptureFrame();
}

static void endFrameCapture(QGraphicsFrameCapture *cap)
{
    if (cap->isLoaded() && cap->isCapturing()) {
        cap->endCaptureFrame();
        qDebug() << "Frame capture saved to" << cap->capturedFileName();
    }
}
#endif

void tst_CanvasRhiRendering::initTestCase()
{
#ifdef FRAME_CAPTURE
    m_cap = createFrameCapture();
#endif

    // Have QRhi's own resource leak checking active in release builds too.
    qputenv("QT_RHI_LEAK_CHECK", "1");

#ifdef TST_GL
    QSurfaceFormat fmt;
    fmt.setDepthBufferSize(24);
    fmt.setStencilBufferSize(8);
#ifdef Q_OS_MACOS
    fmt.setVersion(4, 1);
    fmt.setProfile(QSurfaceFormat::CoreProfile);
#endif
    QSurfaceFormat::setDefaultFormat(fmt);

    initParams.gl.format = QSurfaceFormat::defaultFormat();
    fallbackSurface = QRhiGles2InitParams::newFallbackSurface();
    initParams.gl.fallbackSurface = fallbackSurface;
#endif

#ifdef TST_VK
    const QVersionNumber supportedVersion = vulkanInstance.supportedApiVersion();
    if (supportedVersion >= QVersionNumber(1, 2))
        vulkanInstance.setApiVersion(QVersionNumber(1, 2));
    else if (supportedVersion >= QVersionNumber(1, 1))
        vulkanInstance.setApiVersion(QVersionNumber(1, 1));
    vulkanInstance.setLayers({ "VK_LAYER_KHRONOS_validation" });
    vulkanInstance.setExtensions(QRhiVulkanInitParams::preferredInstanceExtensions());
    vulkanInstance.create();
    initParams.vk.inst = &vulkanInstance;
#endif

#ifdef TST_D3D11
    initParams.d3d11.enableDebugLayer = true;
#endif
#ifdef TST_D3D12
    initParams.d3d12.enableDebugLayer = true;
#endif
}

void tst_CanvasRhiRendering::cleanupTestCase()
{
#ifdef TST_VK
    vulkanInstance.destroy();
#endif

#ifdef TST_GL
    delete fallbackSurface;
#endif
}

void tst_CanvasRhiRendering::rhiTestData()
{
    QTest::addColumn<QRhi::Implementation>("impl");
    QTest::addColumn<QRhiInitParams *>("initParams");

#ifndef Q_OS_WEBOS
    QTest::newRow("Null") << QRhi::Null << static_cast<QRhiInitParams *>(&initParams.null);
#endif
#ifdef TST_GL
    if (QGuiApplicationPrivate::platformIntegration()->hasCapability(QPlatformIntegration::OpenGL))
        QTest::newRow("OpenGL") << QRhi::OpenGLES2 << static_cast<QRhiInitParams *>(&initParams.gl);
#endif
#ifdef TST_VK
    if (vulkanInstance.isValid())
        QTest::newRow("Vulkan") << QRhi::Vulkan << static_cast<QRhiInitParams *>(&initParams.vk);
#endif
#ifdef TST_D3D11
    QTest::newRow("Direct3D 11") << QRhi::D3D11 << static_cast<QRhiInitParams *>(&initParams.d3d11);
#endif
#ifdef TST_D3D12
    QTest::newRow("Direct3D 12") << QRhi::D3D12 << static_cast<QRhiInitParams *>(&initParams.d3d12);
#endif
#ifdef TST_MTL
    QTest::newRow("Metal") << QRhi::Metal << static_cast<QRhiInitParams *>(&initParams.mtl);
#endif

#ifdef FRAME_CAPTURE
    rhiCreateFlags |= QRhi::EnableDebugMarkers;
#endif
}

static constexpr int RT_WIDTH = 1280;
static constexpr int RT_HEIGHT = 720;

tst_CanvasRhiRendering::RenderTargetPtr tst_CanvasRhiRendering::createRenderTarget(QRhi *rhi)
{
    RenderTargetPtr result(nullptr, &RenderTarget::deleter);
    std::unique_ptr<QRhiTexture> tex(rhi->newTexture(QRhiTexture::RGBA8,
                                                     QSize(RT_WIDTH, RT_HEIGHT),
                                                     1,
                                                     QRhiTexture::RenderTarget | QRhiTexture::UsedAsTransferSource));
    if (!tex->create())
        return result;

    std::unique_ptr<QRhiRenderBuffer> ds(rhi->newRenderBuffer(QRhiRenderBuffer::DepthStencil, tex->pixelSize()));
    if (!ds->create())
        return result;

    QRhiTextureRenderTargetDescription rtDesc;
    rtDesc.setColorAttachments({ tex.get() });
    rtDesc.setDepthStencilBuffer(ds.get());
    std::unique_ptr<QRhiTextureRenderTarget> rt(rhi->newTextureRenderTarget(rtDesc));
    std::unique_ptr<QRhiRenderPassDescriptor> rp(rt->newCompatibleRenderPassDescriptor());
    rt->setRenderPassDescriptor(rp.get());
    if (!rt->create())
        return result;

    result.reset(new RenderTarget);
    *result = { tex.release(), ds.release(), rt.release(), rp.release() };
    return result;
}

void tst_CanvasRhiRendering::create_data()
{
    rhiTestData();
}

void tst_CanvasRhiRendering::create()
{
    QFETCH(QRhi::Implementation, impl);
    QFETCH(QRhiInitParams *, initParams);

    std::unique_ptr<QRhi> rhi(QRhi::create(impl, initParams));
    if (!rhi)
        QSKIP("Failed to create QRhi, skip");

    RenderTargetPtr rt = createRenderTarget(rhi.get());
    QVERIFY(rt);

    std::unique_ptr<QCanvasPainterFactory> factory(new QCanvasPainterFactory);
    QCanvasPainter *painter = factory->create(rhi.get());
    QVERIFY(painter);
    QCOMPARE(painter, factory->painter());
    QVERIFY(factory->isValid());
    QCanvasRhiPaintDriver *pd = factory->paintDriver();
    QVERIFY(pd);

    QCanvasPainter *samePainter = factory->create(rhi.get());
    QCanvasRhiPaintDriver *samePaintDriver = factory->paintDriver();
    QCOMPARE(samePainter, painter);
    QCOMPARE(samePaintDriver, pd);
    QVERIFY(factory->isValid());

    factory->destroy();
    QVERIFY(!factory->isValid());
    painter = factory->create(rhi.get());
    QVERIFY(painter);
}

void tst_CanvasRhiRendering::createShared_data()
{
    rhiTestData();
}

void tst_CanvasRhiRendering::createShared()
{
    QFETCH(QRhi::Implementation, impl);
    QFETCH(QRhiInitParams *, initParams);

    std::unique_ptr<QRhi> rhi(QRhi::create(impl, initParams));
    if (!rhi)
        QSKIP("Failed to create QRhi, skip");

    RenderTargetPtr rt = createRenderTarget(rhi.get());
    QVERIFY(rt);

    QCanvasPainterFactory *factory1 = QCanvasPainterFactory::sharedInstance(rhi.get());
    QVERIFY(factory1);
    QVERIFY(factory1->isValid());
    QCanvasPainter *painter1 = factory1->painter();
    QVERIFY(painter1);
    QCanvasRhiPaintDriver *pd1 = factory1->paintDriver();
    QVERIFY(pd1);

    QCanvasPainterFactory *factory2 = QCanvasPainterFactory::sharedInstance(rhi.get());
    QVERIFY(factory2);
    QVERIFY(factory2->isValid());
    QCOMPARE(factory1, factory2);
    QCanvasPainter *painter2 = factory2->painter();
    QCOMPARE(painter1, painter2);
    QCanvasRhiPaintDriver *pd2 = factory2->paintDriver();
    QCOMPARE(pd1, pd2);

    // sharedInstance with another QRhi should give a different factory
    std::unique_ptr<QRhi> anotherRhi(QRhi::create(impl, initParams));
    QVERIFY(anotherRhi);
    QCanvasPainterFactory *factory3 = QCanvasPainterFactory::sharedInstance(anotherRhi.get());
    QVERIFY(factory3);
    QVERIFY(factory3->isValid());
    QCOMPARE_NE(factory1, factory3);
    QCanvasPainter *painter3 = factory3->painter();
    QCOMPARE_NE(painter1, painter3);
    QCanvasRhiPaintDriver *pd3 = factory3->paintDriver();
    QCOMPARE_NE(pd1, pd3);
}

static void drawCircleInCenter(QCanvasPainter *painter)
{
    painter->beginPath();
    painter->circle(RT_WIDTH / 2, RT_HEIGHT / 2, std::min(RT_WIDTH, RT_HEIGHT) / 2);
    painter->setStrokeStyle(Qt::green);
    painter->setLineWidth(4);
    painter->stroke();
    painter->setFillStyle("#ff0000");
    painter->fill();
}

static void drawCircleInCenter(QCanvasPainter *painter, const QCanvasImage &imageForPattern)
{
    painter->beginPath();
    painter->circle(RT_WIDTH / 2, RT_HEIGHT / 2, std::min(RT_WIDTH, RT_HEIGHT) / 2);
    painter->setStrokeStyle(Qt::blue);
    painter->setLineWidth(4);
    painter->stroke();
    QCanvasImagePattern pattern(imageForPattern, 0, 0, 100, 100);
    painter->setFillStyle(pattern);
    painter->fill();
}

static void drawCircleAndTextInCenter(QCanvasPainter *painter)
{
    const QPointF center(RT_WIDTH / 2, RT_HEIGHT / 2);
    painter->beginPath();
    painter->circle(center.x(), center.y(), std::min(RT_WIDTH, RT_HEIGHT) / 2);
    painter->setStrokeStyle(Qt::green);
    painter->setLineWidth(4);
    painter->stroke();
    painter->setFillStyle("#ff0000");
    painter->fill();
    painter->setTextAlign(QCanvasPainter::TextAlign::Center);
    painter->setTextBaseline(QCanvasPainter::TextBaseline::Middle);
    QFont font1;
    font1.setWeight(QFont::Weight::Bold);
    font1.setItalic(true);
    font1.setPixelSize(24);
    painter->setFont(font1);
    painter->setFillStyle(Qt::blue);
    painter->fillText("Hello", center.x(), center.y());
}

static bool testColor(const QImage &image, int x, int y, const QColor &expected, bool warnOnMismatch = true)
{
    const int maxFuzz = 1;
    QRgb c1 = image.pixel(x, y);
    QRgb c2 = expected.rgba();
    bool result = qAbs(qRed(c1) - qRed(c2)) <= maxFuzz
                  && qAbs(qGreen(c1) - qGreen(c2)) <= maxFuzz
                  && qAbs(qBlue(c1) - qBlue(c2)) <= maxFuzz
                  && qAbs(qAlpha(c1) - qAlpha(c2)) <= maxFuzz;
    if (!result && warnOnMismatch)
        qWarning() << "Color mismatch at" << x << "," << y << ": got" << QColor(c1) << "expected" << QColor(c2);
    return result;
}

static QImage imageFromReadback(QRhi *rhi, const QRhiReadbackResult &readbackResult)
{
    QImage image(reinterpret_cast<const uchar *>(readbackResult.data.constData()),
                 readbackResult.pixelSize.width(),
                 readbackResult.pixelSize.height(),
                 QImage::Format_RGBA8888);

    if (rhi->isYUpInFramebuffer())
        return image.flipped();

    return image.copy();
}

static QImage imageFromReadback(QRhi *rhi, QRhiTexture *texture)
{
    QRhiReadbackResult readbackResult;
    QRhiCommandBuffer *cb;
    rhi->beginOffscreenFrame(&cb);
    QRhiResourceUpdateBatch *u = rhi->nextResourceUpdateBatch();
    u->readBackTexture({ texture }, &readbackResult);
    cb->resourceUpdate(u);
    rhi->endOffscreenFrame();
    return imageFromReadback(rhi, readbackResult);
}

void tst_CanvasRhiRendering::render_data()
{
    rhiTestData();
}

void tst_CanvasRhiRendering::render()
{
    QFETCH(QRhi::Implementation, impl);
    QFETCH(QRhiInitParams *, initParams);

    std::unique_ptr<QRhi> rhi(QRhi::create(impl, initParams, rhiCreateFlags));
    if (!rhi)
        QSKIP("Failed to create QRhi, skip");

#ifdef FRAME_CAPTURE
    configureFrameCapture(m_cap.get(), rhi.get());
    startFrameCapture(m_cap.get(), rhi.get(), "render");
#endif

    RenderTargetPtr rt = createRenderTarget(rhi.get());
    QVERIFY(rt);

    std::unique_ptr<QCanvasPainterFactory> factory(new QCanvasPainterFactory);
    QCanvasPainter *painter = factory->create(rhi.get());
    QVERIFY(painter);
    QCanvasRhiPaintDriver *pd = factory->paintDriver();
    QVERIFY(pd);

    QRhiReadbackResult readbackResult;
    QRhiCommandBuffer *cb;
    rhi->beginOffscreenFrame(&cb);

    pd->resetForNewFrame();

    pd->beginPaint(cb, rt->rt);
    drawCircleInCenter(painter);
    pd->endPaint(QCanvasRhiPaintDriver::EndPaintFlag::DoNotRecordRenderPass);

    cb->beginPass(rt->rt, Qt::black, { 1.0f, 0 });
    pd->renderPaint();
    QRhiResourceUpdateBatch *u = rhi->nextResourceUpdateBatch();
    u->readBackTexture({ rt->tex }, &readbackResult);
    cb->endPass(u);

    rhi->endOffscreenFrame();

#ifdef FRAME_CAPTURE
    endFrameCapture(m_cap.get());
#endif

    // cannot check rendering results with Null, because there is no rendering there
    if (impl == QRhi::Null)
        return;

    QImage image = imageFromReadback(rhi.get(), readbackResult);

    QVERIFY(testColor(image, 1, 1, Qt::black));
    QVERIFY(testColor(image, RT_WIDTH / 2, RT_HEIGHT / 2, Qt::red));
}

void tst_CanvasRhiRendering::renderWithDepthTest_data()
{
    rhiTestData();
}

void tst_CanvasRhiRendering::renderWithDepthTest()
{
    QFETCH(QRhi::Implementation, impl);
    QFETCH(QRhiInitParams *, initParams);

    std::unique_ptr<QRhi> rhi(QRhi::create(impl, initParams, rhiCreateFlags));
    if (!rhi)
        QSKIP("Failed to create QRhi, skip");

    RenderTargetPtr rt = createRenderTarget(rhi.get());
    QVERIFY(rt);

    const int centerX = RT_WIDTH / 2;
    const int centerY = RT_HEIGHT / 2;

    std::unique_ptr<QCanvasPainterFactory> factory(new QCanvasPainterFactory);
    QCanvasPainter *painter = factory->create(rhi.get());
    QCanvasRhiPaintDriver *pd = factory->paintDriver();

    QRhiCommandBuffer *cb;
    rhi->beginOffscreenFrame(&cb);
    pd->resetForNewFrame();
    pd->beginPaint(cb, rt->rt, Qt::black, QSize(), 0.0f, QCanvasRhiPaintDriver::BeginPaintFlag::DepthTest);
    drawCircleInCenter(painter);
    pd->endPaint(QCanvasRhiPaintDriver::EndPaintFlag::DoNotRecordRenderPass);
    // Depth buffer is cleared to the usual 1.0, so the the circle should show up normally.
    cb->beginPass(rt->rt, Qt::black, { 1.0f, 0 });
    pd->renderPaint();
    cb->endPass();
    rhi->endOffscreenFrame();

    if (impl != QRhi::Null) {
        const QImage image = imageFromReadback(rhi.get(), rt->tex);
        QVERIFY(testColor(image, 1, 1, Qt::black));
        QVERIFY(testColor(image, centerX, centerY, Qt::red));
    }

    // Now clear the depth buffer to 0, so that the default Less comparison
    // fails. First verify however that rendering without the DepthTest flag
    // still does what it should (ignoring the depth buffer contents).
    rhi->beginOffscreenFrame(&cb);
    pd->resetForNewFrame();
    pd->beginPaint(cb, rt->rt);
    drawCircleInCenter(painter);
    pd->endPaint(QCanvasRhiPaintDriver::EndPaintFlag::DoNotRecordRenderPass);
    cb->beginPass(rt->rt, Qt::black, { 0.0f, 0 }); // note that depth is cleared to 0
    pd->renderPaint();
    cb->endPass();
    rhi->endOffscreenFrame();

    if (impl != QRhi::Null) {
        const QImage image = imageFromReadback(rhi.get(), rt->tex);
        QVERIFY(testColor(image, 1, 1, Qt::black));
        QVERIFY(testColor(image, centerX, centerY, Qt::red));
    }

    // Now repeat with the DepthTest flag
    rhi->beginOffscreenFrame(&cb);
    pd->resetForNewFrame();
    pd->beginPaint(cb, rt->rt, Qt::black, QSize(), 0.0f, QCanvasRhiPaintDriver::BeginPaintFlag::DepthTest);
    drawCircleInCenter(painter);
    pd->endPaint(QCanvasRhiPaintDriver::EndPaintFlag::DoNotRecordRenderPass);
    cb->beginPass(rt->rt, Qt::black, { 0.0f, 0 }); // note that depth is cleared to 0
    pd->renderPaint();
    cb->endPass();
    rhi->endOffscreenFrame();

    if (impl != QRhi::Null) {
        const QImage image = imageFromReadback(rhi.get(), rt->tex);
        QVERIFY(testColor(image, 1, 1, Qt::black));
        // the red circle should not be there
        QVERIFY(!testColor(image, centerX, centerY, Qt::red, false));
    }
}

void tst_CanvasRhiRendering::canvasRender_data()
{
    rhiTestData();
}

void tst_CanvasRhiRendering::canvasRender()
{
    QFETCH(QRhi::Implementation, impl);
    QFETCH(QRhiInitParams *, initParams);

    std::unique_ptr<QRhi> rhi(QRhi::create(impl, initParams, rhiCreateFlags));
    if (!rhi)
        QSKIP("Failed to create QRhi, skip");

#ifdef FRAME_CAPTURE
    configureFrameCapture(m_cap.get(), rhi.get());
    startFrameCapture(m_cap.get(), rhi.get(), "canvasRender");
#endif

    std::unique_ptr<QCanvasPainterFactory> factory(new QCanvasPainterFactory);
    QCanvasPainter *painter = factory->create(rhi.get());
    QVERIFY(painter);
    QCanvasRhiPaintDriver *pd = factory->paintDriver();
    QVERIFY(pd);

    QCanvasOffscreenCanvas canvas;
    QVERIFY(canvas.isNull());
    canvas = painter->createCanvas(QSize(RT_WIDTH, RT_HEIGHT));
    QVERIFY(!canvas.isNull());
    canvas.setFillColor(Qt::black);

    QRhiCommandBuffer *cb;
    rhi->beginOffscreenFrame(&cb);
    pd->resetForNewFrame();
    pd->beginPaint(canvas, cb);
    drawCircleInCenter(painter);
    pd->endPaint();
    rhi->endOffscreenFrame();

    QVERIFY(canvas.texture());
    QCOMPARE(canvas.texture()->pixelSize().width(), RT_WIDTH);
    QCOMPARE(canvas.texture()->pixelSize().height(), RT_HEIGHT);
    if (impl != QRhi::Null) {
        QImage image = imageFromReadback(rhi.get(), canvas.texture());
        QVERIFY(testColor(image, 1, 1, Qt::black));
        QVERIFY(testColor(image, RT_WIDTH / 2, RT_HEIGHT / 2, Qt::red));
    }

    RenderTargetPtr rt = createRenderTarget(rhi.get());
    QVERIFY(rt);

    rhi->beginOffscreenFrame(&cb);
    pd->resetForNewFrame();
    pd->beginPaint(cb, rt->rt);
    QCanvasImage canvasImage;
    QVERIFY(canvasImage.isNull());
    canvasImage = painter->addImage(canvas, QCanvasPainter::ImageFlag::Repeat);
    QVERIFY(!canvasImage.isNull());
    QCOMPARE(canvasImage.width(), canvas.width());
    QCOMPARE(canvasImage.height(), canvas.height());
    QCOMPARE(canvasImage.size(), canvas.size());
    QCanvasImage secondRegistrationImage = painter->addImage(canvas, QCanvasPainter::ImageFlag::Repeat);
    QCOMPARE(canvasImage, secondRegistrationImage);
    drawCircleInCenter(painter, canvasImage);
    pd->endPaint();
    rhi->endOffscreenFrame();

    if (impl != QRhi::Null) {
        QImage image = imageFromReadback(rhi.get(), rt->tex);
        int x = RT_WIDTH / 2;
        int y = RT_HEIGHT / 2;
        // the distorted circle in the middle
        QVERIFY(testColor(image, x, y, Qt::red));
        // black between columns and rows
        QVERIFY(testColor(image, x - 50, y, Qt::black));
        // the distorted circle to the left
        QVERIFY(testColor(image, x - 100, y, Qt::red));
    }

    // Now render some text.
    rhi->beginOffscreenFrame(&cb);
    pd->resetForNewFrame();
    pd->beginPaint(cb, rt->rt);
    drawCircleAndTextInCenter(painter);
    pd->endPaint();
    rhi->endOffscreenFrame();

    if (impl != QRhi::Null) {
        QImage image = imageFromReadback(rhi.get(), rt->tex);
        // the image only has red, green, blue, and black
        int redCount = 0, greenCount = 0, blueCount = 0;
        for (int y = 0; y < image.height(); ++y) {
            for (int x = 0; x < image.width(); ++x) {
                if (qRed(image.pixel(x, y)) > 240)
                    ++redCount;
                else if (qGreen(image.pixel(x, y)) > 240)
                    ++greenCount;
                else if (qBlue(image.pixel(x, y)) > 240)
                    ++blueCount;
            }
        }
        // the fill
        QCOMPARE_GT(redCount, 400000);
        // the border
        QCOMPARE_GT(greenCount, 2000);
        // the text, use a low threshold since the font may differ between
        // platforms, and so it may mean fewer or more blue pixels.
        QCOMPARE_GT(blueCount, 200);
    }

    QCanvasOffscreenCanvas canvas2 = canvas;
    QCOMPARE(canvas, canvas2);
    canvas2.setFillColor(Qt::red);
    QCOMPARE_NE(canvas, canvas2);

    QCanvasOffscreenCanvas canvas3 = canvas;
    painter->destroyCanvas(canvas);
    QVERIFY(canvas.isNull());
    QVERIFY(canvas3.isNull());
    QCOMPARE(canvas, canvas3);
    // This is evil, since destroyCanvas was used explicitly and canvas2 may still seem valid, but it is not.
    // Should not happen in practice, though.
    QVERIFY(!canvas2.isNull());
    QCOMPARE_NE(canvas, canvas2);

    canvas = painter->createCanvas(QSize(RT_WIDTH, RT_HEIGHT));
    QVERIFY(!canvas.isNull());
    QVERIFY(canvas.texture());

    // let the painter destroy 'canvas' automatically

#ifdef FRAME_CAPTURE
    endFrameCapture(m_cap.get());
#endif
}

void tst_CanvasRhiRendering::canvasGrab_data()
{
    rhiTestData();
}

void tst_CanvasRhiRendering::canvasGrab()
{
    QFETCH(QRhi::Implementation, impl);
    QFETCH(QRhiInitParams *, initParams);

    std::unique_ptr<QRhi> rhi(QRhi::create(impl, initParams, rhiCreateFlags));
    if (!rhi)
        QSKIP("Failed to create QRhi, skip");

    std::unique_ptr<QCanvasPainterFactory> factory(new QCanvasPainterFactory);
    QCanvasPainter *painter = factory->create(rhi.get());
    QCanvasRhiPaintDriver *pd = factory->paintDriver();
    QVERIFY(pd && painter);

    QCanvasOffscreenCanvas canvas = painter->createCanvas(QSize(RT_WIDTH, RT_HEIGHT));
    QVERIFY(!canvas.isNull());
    canvas.setFillColor(Qt::black);

    QRhiCommandBuffer *cb;
    rhi->beginOffscreenFrame(&cb);
    pd->resetForNewFrame();
    pd->beginPaint(canvas, cb);
    drawCircleInCenter(painter);
    pd->endPaint();
    rhi->endOffscreenFrame();

    const QSize expectedSize(RT_WIDTH, RT_HEIGHT);

    // A context object is mandatory. This one outlives every grab issued below,
    // so it never cancels anything. See canvasGrabContext() for cancellation.
    QObject context;

    // Grabbing outside of a frame. The callback is invoked before grabCanvas() returns.
    {
        int calls = 0;
        QImage grabbed;
        pd->grabCanvas(canvas, &context, [&calls, &grabbed](const QImage &image) {
            ++calls;
            // the QImage only references the readback data, which is gone once
            // the callback returns
            grabbed = image.copy();
        });
        QCOMPARE(calls, 1);
        QCOMPARE(grabbed.size(), expectedSize);
        if (impl != QRhi::Null) {
            QVERIFY(testColor(grabbed, 1, 1, Qt::black));
            QVERIFY(testColor(grabbed, RT_WIDTH / 2, RT_HEIGHT / 2, Qt::red));
        }
    }

    // A move-only callable. Does not compile with a std::function based API.
    {
        auto moveOnlyState = std::make_unique<QSize>(expectedSize);
        bool called = false;
        QSize stateSeenInCallback;
        QImage grabbed;
        pd->grabCanvas(canvas, &context, [state = std::move(moveOnlyState), &called,
                                          &stateSeenInCallback, &grabbed](const QImage &image) {
            called = true;
            // the captured move-only state must have survived the type erasure
            stateSeenInCallback = *state;
            grabbed = image.copy();
        });
        QVERIFY(called);
        QCOMPARE(stateSeenInCallback, expectedSize);
        QCOMPARE(grabbed.size(), expectedSize);
        if (impl != QRhi::Null) {
            QVERIFY(testColor(grabbed, 1, 1, Qt::black));
            QVERIFY(testColor(grabbed, RT_WIDTH / 2, RT_HEIGHT / 2, Qt::red));
        }
    }

    RenderTargetPtr rt = createRenderTarget(rhi.get());
    QVERIFY(rt);

    // Grabbing while a frame is being recorded. The callback is invoked later,
    // by the time endOffscreenFrame() returns. Paint to the render target, not
    // to the canvas, so that the canvas contents are the ones drawn above.
    {
        int calls = 0;
        QImage grabbed;
        rhi->beginOffscreenFrame(&cb);
        pd->resetForNewFrame();
        pd->beginPaint(cb, rt->rt);
        pd->grabCanvas(canvas, &context, [&calls, &grabbed](const QImage &image) {
            ++calls;
            grabbed = image.copy();
        });
        // Null performs resource updates immediately, so there the grab has
        // already completed at this point. Every other backend defers it.
        if (impl != QRhi::Null)
            QCOMPARE(calls, 0);
        pd->endPaint();
        rhi->endOffscreenFrame();

        QCOMPARE(calls, 1);
        QCOMPARE(grabbed.size(), expectedSize);
        if (impl != QRhi::Null) {
            QVERIFY(testColor(grabbed, 1, 1, Qt::black));
            QVERIFY(testColor(grabbed, RT_WIDTH / 2, RT_HEIGHT / 2, Qt::red));
        }
    }

    // Multiple grabs pending at the same time must each invoke their own
    // callback. Completing one must not disturb the ones still outstanding.
    {
        QList<int> completed;
        QList<QImage> grabbed;
        rhi->beginOffscreenFrame(&cb);
        pd->resetForNewFrame();
        pd->beginPaint(cb, rt->rt);
        for (int i = 1; i <= 3; ++i) {
            pd->grabCanvas(canvas, &context, [&completed, &grabbed, i](const QImage &image) {
                completed.append(i);
                grabbed.append(image.copy());
            });
        }
        pd->endPaint();
        rhi->endOffscreenFrame();

        // The order in which simultaneous readbacks complete is up to the
        // backend, some of them run their completion callbacks in reverse.
        std::sort(completed.begin(), completed.end());
        QCOMPARE(completed, QList<int>({ 1, 2, 3 }));

        // All three grabbed the same canvas, so each must have gotten its own
        // copy of the same contents.
        QCOMPARE(grabbed.size(), 3);
        for (const QImage &image : std::as_const(grabbed)) {
            QCOMPARE(image.size(), expectedSize);
            if (impl != QRhi::Null) {
                QVERIFY(testColor(image, 1, 1, Qt::black));
                QVERIFY(testColor(image, RT_WIDTH / 2, RT_HEIGHT / 2, Qt::red));
            }
        }
    }

    // Grabbing a null canvas is a no-op apart from the warning.
    {
        int calls = 0;
        QCanvasOffscreenCanvas nullCanvas;
        QVERIFY(nullCanvas.isNull());
        QTest::ignoreMessage(QtWarningMsg, "Cannot grab null canvas");
        pd->grabCanvas(nullCanvas, &context, [&calls](const QImage &) { ++calls; });
        QCOMPARE(calls, 0);
    }
}

// Not a Q_OBJECT, none of this needs moc, but it has to be a QObject to serve
// as a context object.
class GrabReceiver : public QObject
{
public:
    void onGrabbed(const QImage &image)
    {
        ++calls;
        grabbed = image.copy();
    }

    int calls = 0;
    QImage grabbed;
};

void tst_CanvasRhiRendering::canvasGrabContext_data()
{
    rhiTestData();
}

void tst_CanvasRhiRendering::canvasGrabContext()
{
    QFETCH(QRhi::Implementation, impl);
    QFETCH(QRhiInitParams *, initParams);

    std::unique_ptr<QRhi> rhi(QRhi::create(impl, initParams, rhiCreateFlags));
    if (!rhi)
        QSKIP("Failed to create QRhi, skip");

    std::unique_ptr<QCanvasPainterFactory> factory(new QCanvasPainterFactory);
    QCanvasPainter *painter = factory->create(rhi.get());
    QCanvasRhiPaintDriver *pd = factory->paintDriver();
    QVERIFY(pd && painter);

    QCanvasOffscreenCanvas canvas = painter->createCanvas(QSize(RT_WIDTH, RT_HEIGHT));
    QVERIFY(!canvas.isNull());
    canvas.setFillColor(Qt::black);

    QRhiCommandBuffer *cb;
    rhi->beginOffscreenFrame(&cb);
    pd->resetForNewFrame();
    pd->beginPaint(canvas, cb);
    drawCircleInCenter(painter);
    pd->endPaint();
    rhi->endOffscreenFrame();

    RenderTargetPtr rt = createRenderTarget(rhi.get());
    QVERIFY(rt);

    const QSize expectedSize(RT_WIDTH, RT_HEIGHT);

    // A context object that outlives the readback changes nothing.
    {
        QObject context;
        int calls = 0;
        QImage grabbed;
        rhi->beginOffscreenFrame(&cb);
        pd->resetForNewFrame();
        pd->beginPaint(cb, rt->rt);
        pd->grabCanvas(canvas, &context, [&calls, &grabbed](const QImage &image) {
            ++calls;
            grabbed = image.copy();
        });
        pd->endPaint();
        rhi->endOffscreenFrame();

        QCOMPARE(calls, 1);
        QCOMPARE(grabbed.size(), expectedSize);
        if (impl != QRhi::Null) {
            QVERIFY(testColor(grabbed, 1, 1, Qt::black));
            QVERIFY(testColor(grabbed, RT_WIDTH / 2, RT_HEIGHT / 2, Qt::red));
        }
    }

    // Cancelling a grab that is still pending needs a backend that actually
    // defers the readback. Null completes it right away, within grabCanvas().
    if (impl != QRhi::Null) {
        // Destroying the context object before the readback completes cancels
        // the grab, the callback is not invoked.
        {
            auto context = std::make_unique<QObject>();
            int calls = 0;
            rhi->beginOffscreenFrame(&cb);
            pd->resetForNewFrame();
            pd->beginPaint(cb, rt->rt);
            pd->grabCanvas(canvas, context.get(), [&calls](const QImage &) { ++calls; });
            pd->endPaint();
            context.reset();
            rhi->endOffscreenFrame();

            QCOMPARE(calls, 0);
        }

        // Cancelling one grab must leave the others alone.
        {
            auto context = std::make_unique<QObject>();
            QObject survivingContext;
            int cancelledCalls = 0;
            QList<int> completed;
            QList<QImage> grabbed;
            rhi->beginOffscreenFrame(&cb);
            pd->resetForNewFrame();
            pd->beginPaint(cb, rt->rt);
            auto surviving = [&completed, &grabbed](int id) {
                return [&completed, &grabbed, id](const QImage &image) {
                    completed.append(id);
                    grabbed.append(image.copy());
                };
            };
            pd->grabCanvas(canvas, &survivingContext, surviving(1));
            pd->grabCanvas(canvas, context.get(),
                           [&cancelledCalls](const QImage &) { ++cancelledCalls; });
            pd->grabCanvas(canvas, &survivingContext, surviving(3));
            pd->endPaint();
            context.reset();
            rhi->endOffscreenFrame();

            QCOMPARE(cancelledCalls, 0);
            std::sort(completed.begin(), completed.end());
            QCOMPARE(completed, QList<int>({ 1, 3 }));

            // Cancelling the middle grab must not corrupt what the other two get.
            QCOMPARE(grabbed.size(), 2);
            for (const QImage &image : std::as_const(grabbed)) {
                QCOMPARE(image.size(), expectedSize);
                QVERIFY(testColor(image, 1, 1, Qt::black));
                QVERIFY(testColor(image, RT_WIDTH / 2, RT_HEIGHT / 2, Qt::red));
            }
        }

        // The same, with a member function pointer, cancelled by destroying
        // the receiver.
        {
            auto receiver = std::make_unique<GrabReceiver>();
            rhi->beginOffscreenFrame(&cb);
            pd->resetForNewFrame();
            pd->beginPaint(cb, rt->rt);
            pd->grabCanvas(canvas, receiver.get(), &GrabReceiver::onGrabbed);
            pd->endPaint();
            QCOMPARE(receiver->calls, 0);
            receiver.reset();
            rhi->endOffscreenFrame();
        }
    }

    // A member function pointer, with the receiver acting as the context.
    {
        GrabReceiver receiver;
        pd->grabCanvas(canvas, &receiver, &GrabReceiver::onGrabbed);
        QCOMPARE(receiver.calls, 1);
        QCOMPARE(receiver.grabbed.size(), expectedSize);
        if (impl != QRhi::Null) {
            QVERIFY(testColor(receiver.grabbed, 1, 1, Qt::black));
            QVERIFY(testColor(receiver.grabbed, RT_WIDTH / 2, RT_HEIGHT / 2, Qt::red));
        }
    }
}

void tst_CanvasRhiRendering::canvasRenderMipMap_data()
{
    rhiTestData();
}

void tst_CanvasRhiRendering::canvasRenderMipMap()
{
    QFETCH(QRhi::Implementation, impl);
    QFETCH(QRhiInitParams *, initParams);

    std::unique_ptr<QRhi> rhi(QRhi::create(impl, initParams, rhiCreateFlags));
    if (!rhi)
        QSKIP("Failed to create QRhi, skip");

    std::unique_ptr<QCanvasPainterFactory> factory(new QCanvasPainterFactory);
    QCanvasPainter *painter = factory->create(rhi.get());
    QVERIFY(painter);
    QCanvasRhiPaintDriver *pd = factory->paintDriver();
    QVERIFY(pd);

#ifdef FRAME_CAPTURE
    configureFrameCapture(m_cap.get(), rhi.get());
    startFrameCapture(m_cap.get(), rhi.get(), "canvasRenderMipMap_part1");
#endif

    QCanvasOffscreenCanvas canvas;
    QVERIFY(canvas.isNull());
    canvas = painter->createCanvas(QSize(RT_WIDTH, RT_HEIGHT), 1, QCanvasOffscreenCanvas::Flag::MipMaps);
    QVERIFY(!canvas.isNull());
    canvas.setFillColor(Qt::black);

    QRhiCommandBuffer *cb;
    rhi->beginOffscreenFrame(&cb);
    pd->resetForNewFrame();
    pd->beginPaint(canvas, cb);
    drawCircleInCenter(painter);
    pd->endPaint();
    rhi->endOffscreenFrame();

#ifdef FRAME_CAPTURE
    endFrameCapture(m_cap.get());
#endif

    QVERIFY(canvas.texture());
    QCOMPARE(canvas.texture()->pixelSize().width(), RT_WIDTH);
    QCOMPARE(canvas.texture()->pixelSize().height(), RT_HEIGHT);
    if (impl != QRhi::Null) {
        QImage image = imageFromReadback(rhi.get(), canvas.texture());
        QVERIFY(testColor(image, 1, 1, Qt::black));
        QVERIFY(testColor(image, RT_WIDTH / 2, RT_HEIGHT / 2, Qt::red));
    }

#ifdef FRAME_CAPTURE
    startFrameCapture(m_cap.get(), rhi.get(), "canvasRenderMipMap_part2");
#endif

    RenderTargetPtr rt = createRenderTarget(rhi.get());
    QVERIFY(rt);

    rhi->beginOffscreenFrame(&cb);
    pd->resetForNewFrame();
    pd->beginPaint(cb, rt->rt);
    QCanvasImage canvasImage;
    QVERIFY(canvasImage.isNull());
    // request addImage to generate the mimap sequence
    canvasImage = painter->addImage(canvas, QCanvasPainter::ImageFlag::Repeat | QCanvasPainter::ImageFlag::GenerateMipmaps);
    QVERIFY(!canvasImage.isNull());
    drawCircleInCenter(painter, canvasImage);
    pd->endPaint();
    rhi->endOffscreenFrame();

#ifdef FRAME_CAPTURE
    endFrameCapture(m_cap.get());
#endif

    // won't verify here that the linear mipmap filtering works, since the result is the same anyway
    if (impl != QRhi::Null) {
        QImage image = imageFromReadback(rhi.get(), rt->tex);
        int x = RT_WIDTH / 2;
        int y = RT_HEIGHT / 2;
        // the distorted circle in the middle
        QVERIFY(testColor(image, x, y, Qt::red));
        // black between columns and rows
        QVERIFY(testColor(image, x - 50, y, Qt::black));
        // the distorted circle to the left
        QVERIFY(testColor(image, x - 100, y, Qt::red));
    }
}

void tst_CanvasRhiRendering::canvasRenderHqStroking_data()
{
    rhiTestData();
}

void tst_CanvasRhiRendering::canvasRenderHqStroking()
{
    QFETCH(QRhi::Implementation, impl);
    QFETCH(QRhiInitParams *, initParams);

    std::unique_ptr<QRhi> rhi(QRhi::create(impl, initParams, rhiCreateFlags));
    if (!rhi)
        QSKIP("Failed to create QRhi, skip");

#ifdef FRAME_CAPTURE
    configureFrameCapture(m_cap.get(), rhi.get());
    startFrameCapture(m_cap.get(), rhi.get(), "canvasRenderHqStroking");
#endif

    std::unique_ptr<QCanvasPainterFactory> factory(new QCanvasPainterFactory);
    QCanvasPainter *painter = factory->create(rhi.get());
    QCanvasRhiPaintDriver *pd = factory->paintDriver();
    QVERIFY(pd && painter);

    QCanvasOffscreenCanvas canvas;
    canvas = painter->createCanvas(QSize(RT_WIDTH, RT_HEIGHT));
    QVERIFY(!canvas.isNull());
    canvas.setFillColor(Qt::black);

    // this triggers using the stencil buffer
    painter->setHighQualityStroking(true);

    QRhiCommandBuffer *cb;
    rhi->beginOffscreenFrame(&cb);
    pd->resetForNewFrame();
    pd->beginPaint(canvas, cb);
    drawCircleInCenter(painter);
    pd->endPaint();
    rhi->endOffscreenFrame();

    if (impl != QRhi::Null) {
        QImage image = imageFromReadback(rhi.get(), canvas.texture());
        QVERIFY(testColor(image, 1, 1, Qt::black));
        QVERIFY(testColor(image, RT_WIDTH / 2, RT_HEIGHT / 2, Qt::red));
        int greenCount = 0;
        for (int y = 0; y < image.height(); ++y) {
            for (int x = 0; x < image.width(); ++x) {
                if (qGreen(image.pixel(x, y)) > 250)
                    ++greenCount;
            }
        }
        // ca. 2068 green pixels, the rest is either black or red
        QCOMPARE_GT(greenCount, 2000);
    }

#ifdef FRAME_CAPTURE
    endFrameCapture(m_cap.get());
#endif
}

void tst_CanvasRhiRendering::canvasRenderPathGroups_data()
{
    rhiTestData();
}

static QCanvasPath makePathOne()
{
    QCanvasPath path(64, 128);
    path.reserve(128);
    path.reserve(64, 160);

    path.moveTo(10.f, 10.f);
    path.lineTo(100.f, 10.f);
    path.lineTo(100.f, 80.f);
    path.lineTo(10.f, 80.f);
    path.closePath();

    path.moveTo(QPointF(120.f, 10.f));
    path.lineTo(QPointF(200.f, 10.f));
    path.lineTo(QPointF(200.f, 80.f));
    path.closePath();

    path.moveTo(10.f, 120.f);
    path.bezierCurveTo(10.f, 90.f, 80.f, 90.f, 80.f, 120.f);

    path.moveTo(QPointF(100.f, 120.f));
    path.bezierCurveTo(QPointF(100.f, 90.f), QPointF(180.f, 90.f), QPointF(180.f, 120.f));

    path.moveTo(10.f, 160.f);
    path.quadraticCurveTo(55.f, 130.f, 100.f, 160.f);

    path.moveTo(QPointF(120.f, 160.f));
    path.quadraticCurveTo(QPointF(165.f, 130.f), QPointF(210.f, 160.f));

    path.moveTo(10.f, 200.f);
    path.arcTo(10.f, 250.f, 70.f, 250.f, 35.f);

    path.moveTo(QPointF(120.f, 200.f));
    path.arcTo(QPointF(120.f, 250.f), QPointF(180.f, 250.f), 35.f);

    path.moveTo(260.f, 225.f);
    path.arc(230.f, 225.f, 30.f, 0.f, float(M_PI));
    path.arc(330.f, 225.f, 30.f, 0.f, float(M_PI),
             QCanvasPainter::PathWinding::CounterClockWise,
             QCanvasPainter::PathConnection::NotConnected);
    path.arc(QPointF(430.f, 225.f), 30.f, 0.f, 2.f * float(M_PI),
             QCanvasPainter::PathWinding::ClockWise,
             QCanvasPainter::PathConnection::NotConnected);

    path.rect(10.f, 280.f, 80.f, 50.f);
    path.rect(QRectF(110.f, 280.f, 80.f, 50.f));
    path.roundRect(210.f, 280.f, 80.f, 50.f, 10.f);
    path.roundRect(QRectF(310.f, 280.f, 80.f, 50.f), 10.f);
    path.roundRect(10.f, 350.f, 80.f, 50.f, 5.f, 10.f, 15.f, 20.f);
    path.roundRect(QRectF(110.f, 350.f, 80.f, 50.f), 5.f, 10.f, 15.f, 20.f);
    path.ellipse(260.f, 375.f, 40.f, 22.f);
    path.ellipse(QRectF(310.f, 353.f, 80.f, 44.f));

    path.setPathWinding(QCanvasPainter::PathWinding::CounterClockWise);
    path.circle(80.f, 460.f, 50.f);
    path.beginHoleSubPath(); // ClockWise
    path.circle(80.f, 460.f, 30.f);
    path.beginSolidSubPath();  // CounterClockWise
    path.circle(80.f, 460.f, 12.f);

    return path;
}

static QCanvasPath makePathTwo()
{
    QCanvasPath path;
    path.moveTo(50.f, 40.f);
    path.lineTo(90.f, 20.f);
    path.lineTo(80.f, 38.f);
    path.lineTo(120.f, 38.f);
    path.lineTo(120.f, 42.f);
    path.lineTo(80.f, 42.f);
    path.lineTo(90.f, 60.f);
    path.closePath();

    path.moveTo(QPointF(160.f, 20.f));
    path.bezierCurveTo(QPointF(130.f, 20.f), QPointF(130.f, 60.f), QPointF(160.f, 60.f));
    path.bezierCurveTo(QPointF(190.f, 60.f), QPointF(190.f, 20.f), QPointF(220.f, 20.f));

    path.moveTo(240.f, 60.f);
    path.quadraticCurveTo(270.f, 10.f, 300.f, 60.f);

    path.moveTo(QPointF(320.f, 60.f));
    path.lineTo(QPointF(320.f, 25.f));
    path.arcTo(QPointF(320.f, 20.f), QPointF(325.f, 20.f), 5.f);
    path.lineTo(QPointF(375.f, 20.f));
    path.arcTo(QPointF(380.f, 20.f), QPointF(380.f, 25.f), 5.f);
    path.lineTo(QPointF(380.f, 60.f));

    path.arc(430.f, 40.f, 20.f, 0.f, 2.f * float(M_PI),
            QCanvasPainter::PathWinding::ClockWise,
            QCanvasPainter::PathConnection::NotConnected);

    path.moveTo(510.f, 40.f);
    path.arc(510.f, 40.f, 20.f, 0.4f, 2.f * float(M_PI) - 0.4f,
            QCanvasPainter::PathWinding::ClockWise,
            QCanvasPainter::PathConnection::Connected);
    path.closePath();

    path.setPathWinding(QCanvasPainter::PathWinding::CounterClockWise);
    path.arc(QPointF(570.f, 40.f), 22.f, 0.f, 2.f * float(M_PI),
            QCanvasPainter::PathWinding::CounterClockWise,
            QCanvasPainter::PathConnection::NotConnected);
    path.beginHoleSubPath();
    path.circle(QPointF(570.f, 40.f), 10.f);
    path.beginSolidSubPath();

    path.rect(10.f, 100.f, 60.f, 40.f);
    path.rect(QRectF(90.f, 100.f, 60.f, 40.f));

    path.roundRect(170.f, 100.f, 60.f, 40.f, 8.f);
    path.roundRect(QRectF(250.f, 100.f, 60.f, 40.f), 8.f);

    path.roundRect(330.f, 100.f, 60.f, 40.f, 0.f, 12.f, 0.f, 12.f);
    path.roundRect(QRectF(410.f, 100.f, 60.f, 40.f), 12.f, 0.f, 12.f, 0.f);

    path.ellipse(510.f, 120.f, 35.f, 18.f);
    path.ellipse(QRectF(555.f, 102.f, 50.f, 36.f));

    path.circle(640.f, 120.f, 18.f);
    path.circle(QPointF(680.f, 120.f), 18.f);

    // star
    {
        const float cx = 60.f, cy = 220.f, r1 = 40.f, r2 = 18.f;
        const int points = 5;
        for (int i = 0; i < points; ++i) {
            float outerAngle = float(i) * 2.f * float(M_PI) / points - float(M_PI_2);
            float innerAngle = outerAngle + float(M_PI) / points;
            QPointF outer(cx + r1 * std::cos(outerAngle), cy + r1 * std::sin(outerAngle));
            QPointF inner(cx + r2 * std::cos(innerAngle), cy + r2 * std::sin(innerAngle));
            if (i == 0)
                path.moveTo(outer);
            else
                path.lineTo(outer);
            path.lineTo(inner);
        }
        path.closePath();
    }

    // spiral
    {
        const float cx = 200.f, cy = 220.f;
        float r = 5.f;
        path.moveTo(cx + r, cy);
        for (int i = 0; i < 6; ++i) {
            float a0 = float(i) * float(M_PI_2);
            float a1 = a0 + float(M_PI_2);
            float r0 = r + float(i) * 6.f;
            float r1 = r + float(i + 1) * 6.f;
            float k = 0.5523f; // cubic bezier circle approximation constant
            path.bezierCurveTo(
                cx + r0 * std::cos(a0) - r0 * k * std::sin(a0),
                cy + r0 * std::sin(a0) + r0 * k * std::cos(a0),
                cx + r1 * std::cos(a1) + r1 * k * std::sin(a1),
                cy + r1 * std::sin(a1) - r1 * k * std::cos(a1),
                cx + r1 * std::cos(a1),
                cy + r1 * std::sin(a1));
        }
    }

    // heart
    {
        const float cx = 380.f, cy = 240.f, w = 35.f;
        path.moveTo(cx, cy + w * 0.25f);
        path.quadraticCurveTo(cx - w, cy - w * 0.5f, cx - w * 0.5f, cy - w);
        path.quadraticCurveTo(cx,      cy - w * 0.8f, cx,             cy - w * 0.3f);
        path.quadraticCurveTo(cx,      cy - w * 0.8f, cx + w * 0.5f, cy - w);
        path.quadraticCurveTo(cx + w,  cy - w * 0.5f, cx,             cy + w * 0.25f);
        path.closePath();
    }

    return path;
}

void tst_CanvasRhiRendering::canvasRenderPathGroups()
{
    QFETCH(QRhi::Implementation, impl);
    QFETCH(QRhiInitParams *, initParams);

    std::unique_ptr<QRhi> rhi(QRhi::create(impl, initParams, rhiCreateFlags));
    if (!rhi)
        QSKIP("Failed to create QRhi, skip");

#ifdef FRAME_CAPTURE
    configureFrameCapture(m_cap.get(), rhi.get());
    startFrameCapture(m_cap.get(), rhi.get(), "canvasRenderPathGroups");
#endif

    std::unique_ptr<QCanvasPainterFactory> factory(new QCanvasPainterFactory);
    QCanvasPainter *painter = factory->create(rhi.get());
    QCanvasRhiPaintDriver *pd = factory->paintDriver();
    QVERIFY(pd && painter);

    QCanvasOffscreenCanvas canvas;
    canvas = painter->createCanvas(QSize(RT_WIDTH, RT_HEIGHT));
    QVERIFY(!canvas.isNull());
    canvas.setFillColor(Qt::black);

    QRhiCommandBuffer *cb;
    rhi->beginOffscreenFrame(&cb);
    pd->resetForNewFrame();
    pd->beginPaint(canvas, cb);

    QCanvasPath pathLeft = makePathOne();
    QCanvasPath pathRight = makePathTwo();

    int group = 123;

    cb->debugMarkMsg("First frame: drawing path one and two with group 123");

    auto draw = [&](float lineWidth1, float lineWidth2, float aa1, float aa2) {
        painter->setAntialias(aa1);
        painter->setFillStyle(Qt::green);
        painter->fill(pathLeft, group);
        painter->setStrokeStyle(Qt::red);
        painter->setLineWidth(lineWidth1);
        painter->stroke(pathLeft, group);

        painter->translate(RT_WIDTH / 2 - 100, 0);
        painter->setAntialias(aa2);
        painter->fill(pathRight, group);
        painter->setLineWidth(lineWidth2);
        painter->stroke(pathRight, group);
    };

    draw(4, 4, 1, 1);

    pd->endPaint();
    rhi->endOffscreenFrame();

    int redCount = 0;
    int greenCount = 0;
    auto updateColorCounts = [&](const QImage &image) {
        redCount = 0;
        greenCount = 0;
        for (int y = 0; y < image.height(); ++y) {
            for (int x = 0; x < image.width(); ++x) {
                if (qGreen(image.pixel(x, y)) > 250)
                    ++greenCount;
                if (qRed(image.pixel(x, y)) > 250)
                    ++redCount;
            }
        }
    };

    if (impl != QRhi::Null) {
        QImage image = imageFromReadback(rhi.get(), canvas.texture());
        updateColorCounts(image);
        // 18910
        QVERIFY(redCount > 18000);
        QVERIFY(redCount < 20000);
        // 70314
        QVERIFY(greenCount > 70000);
        QVERIFY(greenCount < 71000);
    }

    // Another frame, use the same path group. This should trigger full reuse of the path group vertex/index buffers.
    rhi->beginOffscreenFrame(&cb);
    pd->resetForNewFrame();
    pd->beginPaint(canvas, cb);
    cb->debugMarkMsg("Second frame: drawing path one and two again with group 123");
    draw(4, 4, 1, 1);
    pd->endPaint();
    rhi->endOffscreenFrame();
    // Leave verification to the third frame

    rhi->beginOffscreenFrame(&cb);
    pd->resetForNewFrame();
    pd->beginPaint(canvas, cb);
    cb->debugMarkMsg("Third frame: drawing path one and two again with group 123");
    draw(4, 4, 1, 1);
    pd->endPaint();
    rhi->endOffscreenFrame();

    if (impl != QRhi::Null) {
        QImage image = imageFromReadback(rhi.get(), canvas.texture());
        updateColorCounts(image);
        // 18910
        QVERIFY(redCount > 18000);
        QVERIFY(redCount < 20000);
        // 70314
        QVERIFY(greenCount > 70000);
        QVERIFY(greenCount < 71000);
    }

    // Now we rendered three frames with path group 123 and no change in the QCanvasPath or relevant states.
    // Now change the stroke width for one of the two paths (but not for the other), which internally should
    // generate another version of that path with the different stroke width.
    rhi->beginOffscreenFrame(&cb);
    pd->resetForNewFrame();
    pd->beginPaint(canvas, cb);
    cb->debugMarkMsg("Fourth frame: drawing path one with larger stroke width, path two is same as before, group is still 123");
    draw(8, 4, 1, 1); // different stroke width for the left path!
    pd->endPaint();
    rhi->endOffscreenFrame();

    if (impl != QRhi::Null) {
        QImage image = imageFromReadback(rhi.get(), canvas.texture());
        updateColorCounts(image);
        // 34534
        QVERIFY(redCount > 34000);
        QVERIFY(redCount < 35000);
        // 63392
        QVERIFY(greenCount > 63000);
        QVERIFY(greenCount < 64000);
    }

    // Fifth frame: like frame 4, but disable antialiasing.
    rhi->beginOffscreenFrame(&cb);
    pd->resetForNewFrame();
    pd->beginPaint(canvas, cb);
    cb->debugMarkMsg("Fifth frame: drawing like in fourth, but with AA disabled");
    draw(8, 4, 0, 0);
    pd->endPaint();
    rhi->endOffscreenFrame();

    if (impl != QRhi::Null) {
        QImage image = imageFromReadback(rhi.get(), canvas.texture());
        updateColorCounts(image);
        // 45045
        QVERIFY(redCount > 44000);
        QVERIFY(redCount < 46000);
        // 68868
        QVERIFY(greenCount > 68000);
        QVERIFY(greenCount < 70000);
    }

    // Sixth frame: like frame 4, but higher AA for the right path.
    rhi->beginOffscreenFrame(&cb);
    pd->resetForNewFrame();
    pd->beginPaint(canvas, cb);
    cb->debugMarkMsg("Sixth frame: drawing like in fourth, but AA increased for right path");
    draw(8, 4, 1, 5);
    pd->endPaint();
    rhi->endOffscreenFrame();

    if (impl != QRhi::Null) {
        QImage image = imageFromReadback(rhi.get(), canvas.texture());
        updateColorCounts(image);
        // 25659
        QVERIFY(redCount > 25000);
        QVERIFY(redCount < 26000);
        // 54775
        QVERIFY(greenCount > 54000);
        QVERIFY(greenCount < 55000);
    }

    // Seventh frame: clear() one of the paths and add some new elements to it.
    pathRight.clear();
    pathRight.moveTo(20, 20);
    pathRight.lineTo(100, 180);
    pathRight.lineTo(180, 20);
    pathRight.closePath();
    pathRight.moveTo(100, 40);
    pathRight.lineTo(125, 90);
    pathRight.lineTo(75, 90);
    pathRight.closePath();

    rhi->beginOffscreenFrame(&cb);
    pd->resetForNewFrame();
    pd->beginPaint(canvas, cb);
    cb->debugMarkMsg("Seventh frame: drawing like in first, but the right path is now different");
    draw(4, 4, 1, 1);
    pd->endPaint();
    rhi->endOffscreenFrame();

    if (impl != QRhi::Null) {
        QImage image = imageFromReadback(rhi.get(), canvas.texture());
        updateColorCounts(image);
        // 11715
        QVERIFY(redCount > 11000);
        QVERIFY(redCount < 12000);
        // 54499
        QVERIFY(greenCount > 54000);
        QVERIFY(greenCount < 55000);
    }

    // Eighth frame: change the path group.
    group = 124;

    rhi->beginOffscreenFrame(&cb);
    pd->resetForNewFrame();
    pd->beginPaint(canvas, cb);
    cb->debugMarkMsg("Eighth frame: drawing like in seventh, but the path group is different");
    draw(4, 4, 1, 1);
    pd->endPaint();
    rhi->endOffscreenFrame();

    if (impl != QRhi::Null) {
        QImage image = imageFromReadback(rhi.get(), canvas.texture());
        updateColorCounts(image);
        // 11715
        QVERIFY(redCount > 11000);
        QVERIFY(redCount < 12000);
        // 54499
        QVERIFY(greenCount > 54000);
        QVERIFY(greenCount < 55000);
    }

    // Ninth frame: Make a copy, pass in the same local variable (as in, &p is
    // the same) for both paths to fill() and stroke() and see if it does not
    // get confused.
    rhi->beginOffscreenFrame(&cb);
    pd->resetForNewFrame();
    pd->beginPaint(canvas, cb);
    cb->debugMarkMsg("Ninth frame: like the previous, but paths are copied");
    QCanvasPath p = pathLeft;
    painter->setAntialias(1.0f);
    painter->setFillStyle(Qt::green);
    painter->fill(p, group);
    painter->setStrokeStyle(Qt::red);
    painter->setLineWidth(4.0f);
    painter->stroke(p, group);
    p = pathRight;
    painter->translate(RT_WIDTH / 2 - 100, 0);
    painter->fill(p, group);
    painter->stroke(p, group);
    pd->endPaint();
    rhi->endOffscreenFrame();

    if (impl != QRhi::Null) {
        QImage image = imageFromReadback(rhi.get(), canvas.texture());
        updateColorCounts(image);
        // 11715
        QVERIFY(redCount > 11000);
        QVERIFY(redCount < 12000);
        // 54499
        QVERIFY(greenCount > 54000);
        QVERIFY(greenCount < 55000);
    }

#ifdef FRAME_CAPTURE
    endFrameCapture(m_cap.get());
#endif
}

void tst_CanvasRhiRendering::canvasRenderGlyphEviction_data()
{
    rhiTestData();
}

void tst_CanvasRhiRendering::canvasRenderGlyphEviction()
{
    QFETCH(QRhi::Implementation, impl);
    QFETCH(QRhiInitParams *, initParams);

    std::unique_ptr<QRhi> rhi(QRhi::create(impl, initParams, rhiCreateFlags));
    if (!rhi)
        QSKIP("Failed to create QRhi, skip");

    std::unique_ptr<QCanvasPainterFactory> factory(new QCanvasPainterFactory);
    QCanvasPainter *painter = factory->create(rhi.get());
    QCanvasRhiPaintDriver *pd = factory->paintDriver();
    QVERIFY(painter && pd);

    RenderTargetPtr rt = createRenderTarget(rhi.get());
    QVERIFY(rt);

    // The distance-field glyph cache for a given font is a single fixed-size
    // atlas texture. Unused glyph eviction only kicks in once that atlas is
    // full: a glyph that was referenced in the previous frame but not in the
    // current one has its refcount dropped to zero, becomes "unused", and is
    // then evicted to make room for newly requested glyphs.
    //
    // To exercise this we draw a disjoint block of distinct glyphs per frame,
    // so the cumulative number of glyphs far exceeds the atlas capacity while
    // only a small working set is referenced in any single frame. With working
    // eviction every frame - including the last - renders its text. With broken
    // eviction the atlas fills after the first few frames and every subsequent
    // frame renders (almost) nothing.
    //
    // The test assumes an 1024x1024 atlas.

    QFont font;
    font.setPixelSize(22);

    // Collect code points that the active font can actually render, deduped by
    // glyph index, so the test does not depend on the glyph coverage of
    // whatever font happens to be the default on the test machine.
    const QRawFont rawFont = QRawFont::fromFont(font);
    QList<QChar> chars;
    QSet<quint32> seenGlyphs;
    const QList<std::pair<uint, uint>> ranges = {
        { 0x21, 0x7E },     // Basic Latin (printable)
        { 0xA1, 0x17F },    // Latin-1 Supplement + Latin Extended-A
        { 0x180, 0x24F },   // Latin Extended-B
        { 0x370, 0x3FF },   // Greek
        { 0x400, 0x4FF },   // Cyrillic
        { 0x4E00, 0x9FFF }, // CJK Unified Ideographs (only if the font has them)
    };
    for (const auto &range : ranges) {
        for (uint uc = range.first; uc <= range.second; ++uc) {
            if (!rawFont.supportsCharacter(uc))
                continue;
            const QChar ch = QChar(char16_t(uc));
            const QList<quint32> idx = rawFont.glyphIndexesForString(QString(ch));
            if (idx.size() != 1 || idx.first() == 0 || seenGlyphs.contains(idx.first()))
                continue;
            seenGlyphs.insert(idx.first());
            chars.append(ch);
        }
    }

    constexpr int requiredGlyphs = 600;
    if (chars.size() < requiredGlyphs)
        QSKIP("Active font does not provide enough distinct glyphs to overflow the atlas");

    auto drawBlock = [&](int first, int count) {
        painter->setFillStyle(Qt::white);
        painter->setFont(font);
        painter->setTextAlign(QCanvasPainter::TextAlign::Left);
        painter->setTextBaseline(QCanvasPainter::TextBaseline::Top);
        const int columns = 32;
        const int cellW = RT_WIDTH / columns;
        const int cellH = 26;
        for (int i = 0; i < count; ++i) {
            const int col = i % columns;
            const int row = i / columns;
            painter->fillText(QString(chars.at(first + i)),
                              float(col * cellW + 2), float(row * cellH + 2));
        }
    };

    auto countWhitePixels = [](const QImage &image) {
        int n = 0;
        for (int y = 0; y < image.height(); ++y) {
            for (int x = 0; x < image.width(); ++x) {
                const QRgb p = image.pixel(x, y);
                if (qRed(p) > 200 && qGreen(p) > 200 && qBlue(p) > 200)
                    ++n;
            }
        }
        return n;
    };

    const int blockSize = 50;
    const int blockCount = chars.size() / blockSize;
    QVERIFY(blockCount >= 4);

    int firstBlockPixels = 0;
    int lastBlockPixels = 0;
    for (int b = 0; b < blockCount; ++b) {
        QRhiCommandBuffer *cb;
        rhi->beginOffscreenFrame(&cb);
        pd->resetForNewFrame();
        pd->beginPaint(cb, rt->rt, Qt::black);
        drawBlock(b * blockSize, blockSize);
        pd->endPaint();
        rhi->endOffscreenFrame();

        if (impl != QRhi::Null && (b == 0 || b == blockCount - 1)) {
            QImage image = imageFromReadback(rhi.get(), rt->tex);
            const int n = countWhitePixels(image);
            if (b == 0)
                firstBlockPixels = n;
            else
                lastBlockPixels = n;
        }
    }

    if (impl != QRhi::Null) {
        // Sanity check: the first block always fits, so text rendering works at
        // all. If this fails the problem is not eviction.
        QCOMPARE_GT(firstBlockPixels, 500);

        // With broken eviction/reuse this count collapses to something much
        // smaller than 500.
        QCOMPARE_GT(lastBlockPixels, 500);
    }
}

void tst_CanvasRhiRendering::canvasRenderEmojiGlyphEviction_data()
{
    rhiTestData();
}

void tst_CanvasRhiRendering::canvasRenderEmojiGlyphEviction()
{
    QFETCH(QRhi::Implementation, impl);
    QFETCH(QRhiInitParams *, initParams);

    std::unique_ptr<QRhi> rhi(QRhi::create(impl, initParams, rhiCreateFlags));
    if (!rhi)
        QSKIP("Failed to create QRhi, skip");

    std::unique_ptr<QCanvasPainterFactory> factory(new QCanvasPainterFactory);
    QCanvasPainter *painter = factory->create(rhi.get());
    QCanvasRhiPaintDriver *pd = factory->paintDriver();
    QVERIFY(painter && pd);

    RenderTargetPtr rt = createRenderTarget(rhi.get());
    QVERIFY(rt);

    // Same idea as canvasRenderGlyphEviction(), but for color (emoji) glyphs,
    // which live in the separate RGBA atlas of QCRhiColorGlyphCache. That atlas
    // grows on demand up to 2048x2048; a large pixel size is used so it fills
    // after a couple hundred distinct glyphs rather than many thousands.

    QFont font;
    font.setPixelSize(90);

    // Resolve the color font the platform substitutes for emoji, so the set of
    // usable glyphs does not depend on the machine's emoji coverage.
    auto resolveEmojiFont = [&](char32_t probe) -> QRawFont {
        QTextLayout layout(QString::fromUcs4(&probe, 1), font);
        layout.beginLayout();
        layout.createLine();
        layout.endLayout();
        const QList<QGlyphRun> runs = layout.glyphRuns();
        return runs.isEmpty() ? QRawFont() : runs.first().rawFont();
    };

    const QRawFont emojiFont = resolveEmojiFont(U'\U0001F600');
    if (!emojiFont.isValid())
        QSKIP("No emoji font available on this platform");

    // Emoji-presentation code points (color without a VS16 selector), deduped
    // by glyph index in the resolved color font.
    QList<char32_t> emojis;
    QSet<quint32> seenGlyphs;
    const QList<std::pair<char32_t, char32_t>> ranges = {
        { 0x1F300, 0x1F5FF }, // Miscellaneous Symbols and Pictographs
        { 0x1F600, 0x1F64F }, // Emoticons
        { 0x1F680, 0x1F6FF }, // Transport and Map Symbols
        { 0x1F900, 0x1F9FF }, // Supplemental Symbols and Pictographs
        { 0x1FA70, 0x1FAFF }, // Symbols and Pictographs Extended-A
    };
    for (const auto &range : ranges) {
        for (char32_t cp = range.first; cp <= range.second; ++cp) {
            if (!emojiFont.supportsCharacter(cp))
                continue;
            const QList<quint32> idx = emojiFont.glyphIndexesForString(QString::fromUcs4(&cp, 1));
            if (idx.size() != 1 || idx.first() == 0 || seenGlyphs.contains(idx.first()))
                continue;
            seenGlyphs.insert(idx.first());
            emojis.append(cp);
        }
    }

    // At 90px the atlas holds on the order of ~400 glyphs, so this many is
    // enough to overflow it and force several frames' worth of eviction.
    constexpr int requiredGlyphs = 600;
    if (emojis.size() < requiredGlyphs)
        QSKIP("Emoji font does not provide enough distinct color glyphs to overflow the atlas");

    constexpr int cell = 100;
    const int columns = RT_WIDTH / cell;
    constexpr int blockSize = 40;

    auto drawBlock = [&](int first, int count) {
        painter->setFillStyle(Qt::white);
        painter->setFont(font);
        painter->setTextAlign(QCanvasPainter::TextAlign::Left);
        painter->setTextBaseline(QCanvasPainter::TextBaseline::Top);
        for (int i = 0; i < count; ++i) {
            const int col = i % columns;
            const int row = i / columns;
            const char32_t cp = emojis.at(first + i);
            painter->fillText(QString::fromUcs4(&cp, 1),
                              float(col * cell + 8), float(row * cell + 8));
        }
    };

    // Emoji carry saturated palette colors; the black background and any white
    // foreground/outline fallbacks are (near-)grey and excluded.
    auto countColorfulPixels = [](const QImage &image) {
        int n = 0;
        for (int y = 0; y < image.height(); ++y) {
            for (int x = 0; x < image.width(); ++x) {
                const QRgb p = image.pixel(x, y);
                const int mx = qMax(qRed(p), qMax(qGreen(p), qBlue(p)));
                const int mn = qMin(qRed(p), qMin(qGreen(p), qBlue(p)));
                if (mx > 60 && (mx - mn) > 40)
                    ++n;
            }
        }
        return n;
    };

    const int blockCount = emojis.size() / blockSize;
    QVERIFY(blockCount >= 4);

    int firstBlockPixels = 0;
    int lastBlockPixels = 0;
    for (int b = 0; b < blockCount; ++b) {
        QRhiCommandBuffer *cb;
        rhi->beginOffscreenFrame(&cb);
        pd->resetForNewFrame();
        pd->beginPaint(cb, rt->rt, Qt::black);
        drawBlock(b * blockSize, blockSize);
        pd->endPaint();
        rhi->endOffscreenFrame();

        if (impl != QRhi::Null && (b == 0 || b == blockCount - 1)) {
            QImage image = imageFromReadback(rhi.get(), rt->tex);
            const int n = countColorfulPixels(image);
            if (b == 0)
                firstBlockPixels = n;
            else
                lastBlockPixels = n;
        }
    }

    if (impl != QRhi::Null) {
        // If even the first block does not render in color, the platform is not
        // producing color emoji and there is nothing to test.
        if (firstBlockPixels < 500)
            QSKIP("Platform did not render color emoji; cannot test eviction");

        // With broken eviction/reuse this count collapses to something much
        // smaller than 500.
        QCOMPARE_GT(lastBlockPixels, 500);
    }
}

void tst_CanvasRhiRendering::customBrushRender_data()
{
    rhiTestData();
}

void tst_CanvasRhiRendering::customBrushRender()
{
    QFETCH(QRhi::Implementation, impl);
    QFETCH(QRhiInitParams *, initParams);

    std::unique_ptr<QRhi> rhi(QRhi::create(impl, initParams, rhiCreateFlags));
    if (!rhi)
        QSKIP("Failed to create QRhi, skip");

    RenderTargetPtr rt = createRenderTarget(rhi.get());
    QVERIFY(rt);

    std::unique_ptr<QCanvasPainterFactory> factory(new QCanvasPainterFactory);
    QCanvasPainter *painter = factory->create(rhi.get());
    QVERIFY(painter);
    QCanvasRhiPaintDriver *pd = factory->paintDriver();

    QImage greenImage(8, 8, QImage::Format_RGBA8888_Premultiplied);
    greenImage.fill(Qt::green);
    const QCanvasImage green = painter->addImage(greenImage);

    QCanvasCustomBrush brush(qsb(u":/rendertestbrush.frag.qsb"_s));
    QVERIFY(brush.isValid());
    QVERIFY(brush.setUniformValue("leftColor", QColor(Qt::red)));
    QVERIFY(brush.setTexture("rightTexture", green));

    QCanvasCustomBrush movingBrush(qsb(u":/rendertestbrush.frag.qsb"_s),
                                   qsb(u":/rendertestbrush.vert.qsb"_s));
    QVERIFY(movingBrush.isValid());
    QVERIFY(movingBrush.setUniformValue("leftColor", QColor(Qt::red)));
    QVERIFY(movingBrush.setUniformValue("offset", QPointF(0, 300)));
    QVERIFY(movingBrush.setTexture("rightTexture", green));

    // Non-convex path with a hole, drawn through a path group
    QCanvasPath pathWithHole;
    pathWithHole.rect(400, 100, 200, 200);
    pathWithHole.setPathWinding(QCanvasPainter::PathWinding::ClockWise);
    pathWithHole.circle(500, 200, 20);

    QRhiCommandBuffer *cb;
    rhi->beginOffscreenFrame(&cb);
    pd->resetForNewFrame();
    pd->beginPaint(cb, rt->rt);

    // Convex fill
    painter->setFillStyle(brush);
    painter->fillRect(100, 100, 200, 200);
    // Cached non-convex fill
    painter->fill(pathWithHole, 1);
    // Custom vertex shader
    painter->setFillStyle(movingBrush);
    painter->fillRect(700, 100, 200, 200);
    // Stroke, the bounds include half of the line width
    painter->setStrokeStyle(brush);
    painter->setLineWidth(20);
    painter->beginPath();
    painter->moveTo(100, 650);
    painter->lineTo(500, 650);
    painter->stroke();

    pd->endPaint(QCanvasRhiPaintDriver::EndPaintFlag::DoNotRecordRenderPass);
    cb->beginPass(rt->rt, Qt::black, { 1.0f, 0 });
    pd->renderPaint();
    cb->endPass();
    rhi->endOffscreenFrame();

    if (impl == QRhi::Null)
        return;

    const QImage image = imageFromReadback(rhi.get(), rt->tex);
    QVERIFY(testColor(image, 50, 50, Qt::black));
    // Uniform block, texture, and bounds of a convex fill
    QVERIFY(testColor(image, 150, 200, Qt::red));
    QVERIFY(testColor(image, 250, 200, Qt::green));
    // Cached fill using the stencil
    QVERIFY(testColor(image, 450, 200, Qt::red));
    QVERIFY(testColor(image, 550, 200, Qt::green));
    QVERIFY(testColor(image, 500, 200, Qt::black));
    // Moved by the vertex shader
    QVERIFY(testColor(image, 750, 200, Qt::black));
    QVERIFY(testColor(image, 750, 500, Qt::red));
    QVERIFY(testColor(image, 850, 500, Qt::green));
    // Stroke
    QVERIFY(testColor(image, 150, 650, Qt::red));
    QVERIFY(testColor(image, 450, 650, Qt::green));
}

void tst_CanvasRhiRendering::canvasBrushRender_data()
{
    rhiTestData();
}

// Brush made with qt_add_canvas_brush(): loose uniforms, default values, and
// the inputs of main().
void tst_CanvasRhiRendering::canvasBrushRender()
{
    QFETCH(QRhi::Implementation, impl);
    QFETCH(QRhiInitParams *, initParams);

    std::unique_ptr<QRhi> rhi(QRhi::create(impl, initParams, rhiCreateFlags));
    if (!rhi)
        QSKIP("Failed to create QRhi, skip");

    RenderTargetPtr rt = createRenderTarget(rhi.get());
    QVERIFY(rt);

    std::unique_ptr<QCanvasPainterFactory> factory(new QCanvasPainterFactory);
    QCanvasPainter *painter = factory->create(rhi.get());
    QVERIFY(painter);
    QCanvasRhiPaintDriver *pd = factory->paintDriver();

    QImage greenImage(8, 8, QImage::Format_RGBA8888_Premultiplied);
    greenImage.fill(Qt::green);
    const QCanvasImage green = painter->addImage(greenImage);

    // leftColor is red by default
    QCanvasCustomBrush brush(QStringLiteral(":/brushes/FunctionBrush.qcb"));
    QVERIFY(brush.isValid());
    QVERIFY(!brush.isAnimationRunning());
    QVERIFY(brush.setTexture("rightTexture", green));

    QCanvasCustomBrush movedBrush = brush;
    QVERIFY(movedBrush.setUniformValue("offset", QPointF(0, 300)));
    QVERIFY(movedBrush.setUniformValue("leftColor", QColor(Qt::blue)));
    // Mirrored horizontally, which flips the winding of the triangles
    QCanvasCustomBrush mirroredBrush = brush;
    QVERIFY(mirroredBrush.setUniformValue("scale", QPointF(-1, 1)));
    QVERIFY(mirroredBrush.setUniformValue("offset", QPointF(1100, 0)));

    // Items and widgets keep rendering while running animations are drawn
    auto &renderer = QCanvasPainterFactoryPrivate::get(factory.get())->renderer;
    renderer.resetDrawnRunningAnimation();

    QRhiCommandBuffer *cb;
    rhi->beginOffscreenFrame(&cb);
    pd->resetForNewFrame();
    pd->beginPaint(cb, rt->rt);
    painter->setFillStyle(brush);
    painter->fillRect(100, 100, 200, 200);
    QVERIFY(!renderer.hasDrawnRunningAnimation());
    movedBrush.setAnimationRunning(true);
    painter->setFillStyle(movedBrush);
    painter->fillRect(400, 100, 200, 200);
    QVERIFY(renderer.hasDrawnRunningAnimation());
    painter->setFillStyle(mirroredBrush);
    painter->fillRect(100, 400, 200, 200);
    // A stroke too, it is drawn without the stencil
    painter->setStrokeStyle(mirroredBrush);
    painter->setLineWidth(20);
    painter->beginPath();
    painter->moveTo(100, 700);
    painter->lineTo(300, 700);
    painter->stroke();
    pd->endPaint(QCanvasRhiPaintDriver::EndPaintFlag::DoNotRecordRenderPass);
    cb->beginPass(rt->rt, Qt::black, { 1.0f, 0 });
    pd->renderPaint();
    cb->endPass();
    rhi->endOffscreenFrame();

    if (impl == QRhi::Null)
        return;

    const QImage image = imageFromReadback(rhi.get(), rt->tex);
    QVERIFY(testColor(image, 150, 200, Qt::red));
    QVERIFY(testColor(image, 250, 200, Qt::green));
    // Moved by the vertex shader
    QVERIFY(testColor(image, 450, 200, Qt::black));
    QVERIFY(testColor(image, 450, 500, Qt::blue));
    QVERIFY(testColor(image, 550, 500, Qt::green));
    // Mirrored by the vertex shader, the left half of the shape is on the right
    QVERIFY(testColor(image, 950, 500, Qt::red));
    QVERIFY(testColor(image, 850, 500, Qt::green));
    QVERIFY(testColor(image, 950, 700, Qt::red));
    QVERIFY(testColor(image, 850, 700, Qt::green));
}

void tst_CanvasRhiRendering::strokeDistanceRender_data()
{
    rhiTestData();
}

// Custom brush using the position along the stroke
void tst_CanvasRhiRendering::strokeDistanceRender()
{
    QFETCH(QRhi::Implementation, impl);
    QFETCH(QRhiInitParams *, initParams);

    std::unique_ptr<QRhi> rhi(QRhi::create(impl, initParams, rhiCreateFlags));
    if (!rhi)
        QSKIP("Failed to create QRhi, skip");

    RenderTargetPtr rt = createRenderTarget(rhi.get());
    QVERIFY(rt);

    std::unique_ptr<QCanvasPainterFactory> factory(new QCanvasPainterFactory);
    QCanvasPainter *painter = factory->create(rhi.get());
    QVERIFY(painter);
    QCanvasRhiPaintDriver *pd = factory->paintDriver();

    QCanvasCustomBrush brush(QStringLiteral(":/brushes/SplitBrush.qcb"));
    QVERIFY(brush.isValid());

    // Polyline with a corner, 400 long, halfway at the corner
    QCanvasPath polyline;
    polyline.moveTo(100, 300);
    polyline.lineTo(300, 300);
    polyline.lineTo(300, 500);

    // Non-convex fill through a path group
    QCanvasPath pathWithHole;
    pathWithHole.rect(1000, 100, 200, 200);
    pathWithHole.setPathWinding(QCanvasPainter::PathWinding::ClockWise);
    pathWithHole.circle(1100, 200, 20);

    QRhiCommandBuffer *cb;
    rhi->beginOffscreenFrame(&cb);
    pd->resetForNewFrame();
    pd->beginPaint(cb, rt->rt);
    painter->setStrokeStyle(brush);
    painter->setFillStyle(brush);
    painter->setLineWidth(20);

    // Straight line
    painter->beginPath();
    painter->moveTo(100, 100);
    painter->lineTo(500, 100);
    painter->stroke();

    // Polyline, uncached and cached
    painter->beginPath();
    painter->addPath(polyline);
    painter->stroke();
    painter->translate(300, 0);
    // Cached first without the distances, which the brush then needs
    painter->setStrokeStyle(Qt::blue);
    painter->stroke(polyline, 1);
    painter->setStrokeStyle(brush);
    painter->stroke(polyline, 1);
    painter->resetTransform();

    // Closed path, 800 long, starting from the top-left corner
    painter->beginPath();
    painter->moveTo(700, 100);
    painter->lineTo(900, 100);
    painter->lineTo(900, 300);
    painter->lineTo(700, 300);
    painter->closePath();
    painter->stroke();

    // The same in the other direction, only one of them gets reversed by
    // the winding enforcement
    painter->beginPath();
    painter->moveTo(1000, 400);
    painter->lineTo(1000, 600);
    painter->lineTo(1200, 600);
    painter->lineTo(1200, 400);
    painter->closePath();
    painter->stroke();

    // High quality stroking uses the stencil
    painter->save();
    painter->setHighQualityStroking(true);
    painter->beginPath();
    painter->moveTo(500, 680);
    painter->lineTo(900, 680);
    painter->stroke();
    painter->restore();

    // Fills have no stroke distance
    painter->fillRect(100, 600, 100, 100);
    painter->fill(pathWithHole, 2);

    pd->endPaint(QCanvasRhiPaintDriver::EndPaintFlag::DoNotRecordRenderPass);
    cb->beginPass(rt->rt, Qt::black, { 1.0f, 0 });
    pd->renderPaint();
    cb->endPass();
    rhi->endOffscreenFrame();

    if (impl == QRhi::Null)
        return;

    const QImage image = imageFromReadback(rhi.get(), rt->tex);
    QVERIFY(testColor(image, 150, 100, Qt::red));
    QVERIFY(testColor(image, 450, 100, Qt::green));
    // Uncached polyline
    QVERIFY(testColor(image, 150, 300, Qt::red));
    QVERIFY(testColor(image, 280, 300, Qt::red));
    QVERIFY(testColor(image, 300, 450, Qt::green));
    // Cached polyline
    QVERIFY(testColor(image, 450, 300, Qt::red));
    QVERIFY(testColor(image, 600, 450, Qt::green));
    // Closed path
    QVERIFY(testColor(image, 800, 100, Qt::red));
    QVERIFY(testColor(image, 900, 200, Qt::red));
    QVERIFY(testColor(image, 800, 300, Qt::green));
    QVERIFY(testColor(image, 700, 200, Qt::green));
    QVERIFY(testColor(image, 1000, 500, Qt::red));
    QVERIFY(testColor(image, 1100, 600, Qt::red));
    QVERIFY(testColor(image, 1200, 500, Qt::green));
    QVERIFY(testColor(image, 1100, 400, Qt::green));
    // High quality stroke
    QVERIFY(testColor(image, 550, 680, Qt::red));
    QVERIFY(testColor(image, 850, 680, Qt::green));
    // Fills
    QVERIFY(testColor(image, 150, 650, Qt::green));
    QVERIFY(testColor(image, 1050, 200, Qt::green));
    QVERIFY(testColor(image, 1100, 200, Qt::black));
}

void tst_CanvasRhiRendering::strokeDataRebuiltInFrame_data()
{
    rhiTestData();
}

// A cached stroke is rebuilt with the stroke inputs when a later brush of
// the frame needs them. The earlier calls of the frame keep drawing their
// data, also with other paths in the group.
void tst_CanvasRhiRendering::strokeDataRebuiltInFrame()
{
    QFETCH(QRhi::Implementation, impl);
    QFETCH(QRhiInitParams *, initParams);

    std::unique_ptr<QRhi> rhi(QRhi::create(impl, initParams, rhiCreateFlags));
    if (!rhi)
        QSKIP("Failed to create QRhi, skip");

    RenderTargetPtr rt = createRenderTarget(rhi.get());
    QVERIFY(rt);

    QCanvasPath line;
    line.moveTo(100, 100);
    line.lineTo(500, 100);
    QCanvasPath polyline;
    polyline.moveTo(100, 300);
    polyline.lineTo(300, 300);
    polyline.lineTo(300, 500);

    // The distances only, and the whole frame
    for (const QString &file : { QStringLiteral(":/brushes/SplitBrush.qcb"),
                                 QStringLiteral(":/brushes/FrameBrush.qcb") }) {
        std::unique_ptr<QCanvasPainterFactory> factory(new QCanvasPainterFactory);
        QCanvasPainter *painter = factory->create(rhi.get());
        QVERIFY(painter);
        QCanvasRhiPaintDriver *pd = factory->paintDriver();
        QCanvasCustomBrush brush(file);
        QVERIFY(brush.isValid());

        QRhiCommandBuffer *cb;
        rhi->beginOffscreenFrame(&cb);
        pd->resetForNewFrame();
        pd->beginPaint(cb, rt->rt);
        painter->setLineWidth(20);
        painter->setStrokeStyle(Qt::green);
        painter->stroke(line, 1);
        painter->setStrokeStyle(Qt::blue);
        painter->stroke(polyline, 1);
        painter->translate(600, 0);
        painter->setStrokeStyle(brush);
        painter->stroke(polyline, 1);
        pd->endPaint(QCanvasRhiPaintDriver::EndPaintFlag::DoNotRecordRenderPass);
        cb->beginPass(rt->rt, Qt::black, { 1.0f, 0 });
        pd->renderPaint();
        cb->endPass();
        rhi->endOffscreenFrame();

        if (impl == QRhi::Null)
            continue;

        const QImage image = imageFromReadback(rhi.get(), rt->tex);
        QVERIFY(testColor(image, 300, 100, Qt::green));
        QVERIFY(testColor(image, 200, 300, Qt::blue));
        QVERIFY(testColor(image, 300, 400, Qt::blue));
        QVERIFY(testColor(image, 150, 200, Qt::black));
        // The brush stroke
        QVERIFY(!testColor(image, 800, 300, Qt::black, false));
        QVERIFY(!testColor(image, 900, 400, Qt::black, false));
    }
}

void tst_CanvasRhiRendering::strokeInputsInVertexShader_data()
{
    rhiTestData();
}

// A custom vertex shader can use the stroke inputs too
void tst_CanvasRhiRendering::strokeInputsInVertexShader()
{
    QFETCH(QRhi::Implementation, impl);
    QFETCH(QRhiInitParams *, initParams);

    std::unique_ptr<QRhi> rhi(QRhi::create(impl, initParams, rhiCreateFlags));
    if (!rhi)
        QSKIP("Failed to create QRhi, skip");

    RenderTargetPtr rt = createRenderTarget(rhi.get());
    QVERIFY(rt);

    std::unique_ptr<QCanvasPainterFactory> factory(new QCanvasPainterFactory);
    QCanvasPainter *painter = factory->create(rhi.get());
    QVERIFY(painter);
    QCanvasRhiPaintDriver *pd = factory->paintDriver();

    // Moves the stroke down by its length and widens it to 40
    QCanvasCustomBrush brush(QStringLiteral(":/brushes/StrokeInputsVertexBrush.qcb"));
    QVERIFY(brush.isValid());

    QCanvasPath line;
    line.moveTo(700, 100);
    line.lineTo(1100, 100);

    QRhiCommandBuffer *cb;
    rhi->beginOffscreenFrame(&cb);
    pd->resetForNewFrame();
    pd->beginPaint(cb, rt->rt);
    // Vertices without the stroke inputs before the strokes
    painter->setFillStyle(Qt::blue);
    painter->fillRect(1200, 600, 50, 50);
    painter->setLineWidth(20);
    painter->setStrokeStyle(brush);
    painter->beginPath();
    painter->moveTo(100, 100);
    painter->lineTo(500, 100);
    painter->stroke();
    painter->stroke(line, 1);
    pd->endPaint(QCanvasRhiPaintDriver::EndPaintFlag::DoNotRecordRenderPass);
    cb->beginPass(rt->rt, Qt::black, { 1.0f, 0 });
    pd->renderPaint();
    cb->endPass();
    rhi->endOffscreenFrame();

    if (impl == QRhi::Null)
        return;

    const QImage image = imageFromReadback(rhi.get(), rt->tex);
    QVERIFY(testColor(image, 1225, 625, Qt::blue));
    for (int x : { 100, 700 }) {
        QVERIFY(testColor(image, x + 100, 100, Qt::black));
        QVERIFY(testColor(image, x + 50, 515, Qt::red));
        QVERIFY(testColor(image, x + 50, 485, Qt::red));
        QVERIFY(testColor(image, x + 350, 515, Qt::green));
        QVERIFY(testColor(image, x + 350, 485, Qt::green));
    }
}

void tst_CanvasRhiRendering::movedFillStencil_data()
{
    rhiTestData();
}

// A custom vertex shader moving a part of a concave fill outside its bounds
// does not leave stencil bits behind for the next even-odd fill
void tst_CanvasRhiRendering::movedFillStencil()
{
    QFETCH(QRhi::Implementation, impl);
    QFETCH(QRhiInitParams *, initParams);

    std::unique_ptr<QRhi> rhi(QRhi::create(impl, initParams, rhiCreateFlags));
    if (!rhi)
        QSKIP("Failed to create QRhi, skip");

    RenderTargetPtr rt = createRenderTarget(rhi.get());
    QVERIFY(rt);

    std::unique_ptr<QCanvasPainterFactory> factory(new QCanvasPainterFactory);
    QCanvasPainter *painter = factory->create(rhi.get());
    QVERIFY(painter);
    QCanvasRhiPaintDriver *pd = factory->paintDriver();

    // Moves the notch vertex at y 150 down to y 550, below the bounds
    QCanvasCustomBrush brush(QStringLiteral(":/brushes/MoveBrush.qcb"));
    QVERIFY(brush.isValid());
    QVERIFY(brush.setUniformValue("offset", QPointF(0, 400)));
    QVERIFY(brush.setUniformValue("bandY", QPointF(140, 160)));

    QCanvasPath notched;
    notched.moveTo(100, 100);
    notched.lineTo(300, 100);
    notched.lineTo(300, 300);
    notched.lineTo(200, 150);
    notched.lineTo(100, 300);
    notched.closePath();

    // A frame with a hole over the moved part
    QCanvasPath frame;
    frame.rect(150, 400, 250, 200);
    frame.rect(190, 430, 40, 40);

    QRhiCommandBuffer *cb;
    rhi->beginOffscreenFrame(&cb);
    pd->resetForNewFrame();
    pd->beginPaint(cb, rt->rt);
    painter->setFillStyle(brush);
    painter->fill(notched);
    painter->setFillStyle(Qt::red);
    painter->fill(frame, QCanvasPainter::FillRule::EvenOdd);
    pd->endPaint(QCanvasRhiPaintDriver::EndPaintFlag::DoNotRecordRenderPass);
    cb->beginPass(rt->rt, Qt::black, { 1.0f, 0 });
    pd->renderPaint();
    cb->endPass();
    rhi->endOffscreenFrame();

    if (impl == QRhi::Null)
        return;

    const QImage image = imageFromReadback(rhi.get(), rt->tex);
    QVERIFY(testColor(image, 200, 120, Qt::green));
    // The moved part, seen through the hole
    QVERIFY(testColor(image, 210, 450, Qt::green));
    QVERIFY(testColor(image, 170, 550, Qt::red));
    QVERIFY(testColor(image, 350, 500, Qt::red));
}

void tst_CanvasRhiRendering::discardedFillStencil_data()
{
    rhiTestData();
}

// A custom brush discarding pixels of a concave fill does not leave stencil
// bits behind for the next even-odd fill
void tst_CanvasRhiRendering::discardedFillStencil()
{
    QFETCH(QRhi::Implementation, impl);
    QFETCH(QRhiInitParams *, initParams);

    std::unique_ptr<QRhi> rhi(QRhi::create(impl, initParams, rhiCreateFlags));
    if (!rhi)
        QSKIP("Failed to create QRhi, skip");

    RenderTargetPtr rt = createRenderTarget(rhi.get());
    QVERIFY(rt);

    std::unique_ptr<QCanvasPainterFactory> factory(new QCanvasPainterFactory);
    QCanvasPainter *painter = factory->create(rhi.get());
    QVERIFY(painter);
    QCanvasRhiPaintDriver *pd = factory->paintDriver();

    QCanvasPath notched;
    notched.moveTo(100, 100);
    notched.lineTo(300, 100);
    notched.lineTo(300, 300);
    notched.lineTo(200, 150);
    notched.lineTo(100, 300);
    notched.closePath();

    // A frame with a hole over the discarded part
    QCanvasPath frame;
    frame.rect(110, 150, 80, 80);
    frame.rect(130, 160, 30, 30);

    for (const QString &name : { u"DiscardBrush"_s, u"DiscardVertexBrush"_s }) {
        QCanvasCustomBrush brush(u":/brushes/"_s + name + u".qcb"_s);
        QVERIFY(brush.isValid());

        QRhiCommandBuffer *cb;
        rhi->beginOffscreenFrame(&cb);
        pd->resetForNewFrame();
        pd->beginPaint(cb, rt->rt);
        painter->setFillStyle(brush);
        painter->fill(notched);
        painter->setFillStyle(Qt::red);
        painter->fill(frame, QCanvasPainter::FillRule::EvenOdd);
        pd->endPaint(QCanvasRhiPaintDriver::EndPaintFlag::DoNotRecordRenderPass);
        cb->beginPass(rt->rt, Qt::black, { 1.0f, 0 });
        pd->renderPaint();
        cb->endPass();
        rhi->endOffscreenFrame();

        if (impl == QRhi::Null)
            return;

        const QImage image = imageFromReadback(rhi.get(), rt->tex);
        QVERIFY2(testColor(image, 145, 175, Qt::black), qPrintable(name));
        QVERIFY2(testColor(image, 115, 155, Qt::red), qPrintable(name));
        QVERIFY2(testColor(image, 250, 120, Qt::green), qPrintable(name));
    }
}

void tst_CanvasRhiRendering::overlappingCustomFill_data()
{
    rhiTestData();
}

// A translucent custom brush with a vertex shader, which draws the triangles of
// the shapes, blends the overlap of two contours only once
void tst_CanvasRhiRendering::overlappingCustomFill()
{
    QFETCH(QRhi::Implementation, impl);
    QFETCH(QRhiInitParams *, initParams);

    std::unique_ptr<QRhi> rhi(QRhi::create(impl, initParams, rhiCreateFlags));
    if (!rhi)
        QSKIP("Failed to create QRhi, skip");

    RenderTargetPtr rt = createRenderTarget(rhi.get());
    QVERIFY(rt);

    std::unique_ptr<QCanvasPainterFactory> factory(new QCanvasPainterFactory);
    QCanvasPainter *painter = factory->create(rhi.get());
    QVERIFY(painter);
    QCanvasRhiPaintDriver *pd = factory->paintDriver();

    QCanvasPath path;
    path.rect(100, 100, 200, 200);
    path.rect(200, 150, 200, 200);

    QCanvasCustomBrush brush(u":/brushes/MoveBrush.qcb"_s);
    QVERIFY(brush.isValid());
    QVERIFY(brush.setUniformValue("color", QColor(255, 255, 255, 128)));

    QRhiCommandBuffer *cb;
    rhi->beginOffscreenFrame(&cb);
    pd->resetForNewFrame();
    pd->beginPaint(cb, rt->rt);
    painter->setFillStyle(brush);
    painter->fill(path);
    pd->endPaint(QCanvasRhiPaintDriver::EndPaintFlag::DoNotRecordRenderPass);
    cb->beginPass(rt->rt, Qt::black, { 1.0f, 0 });
    pd->renderPaint();
    cb->endPass();
    rhi->endOffscreenFrame();

    if (impl == QRhi::Null)
        return;

    const QImage image = imageFromReadback(rhi.get(), rt->tex);
    const QColor single = image.pixelColor(150, 200);
    QVERIFY2(single.red() > 64 && single.red() < 192, qPrintable(single.name()));
    QVERIFY(testColor(image, 250, 200, single));
    QVERIFY(testColor(image, 350, 300, single));
}

void tst_CanvasRhiRendering::movedShapeClip_data()
{
    rhiTestData();
}

// The clipping applies to the shape moved by a custom vertex shader
void tst_CanvasRhiRendering::movedShapeClip()
{
    QFETCH(QRhi::Implementation, impl);
    QFETCH(QRhiInitParams *, initParams);

    std::unique_ptr<QRhi> rhi(QRhi::create(impl, initParams, rhiCreateFlags));
    if (!rhi)
        QSKIP("Failed to create QRhi, skip");

    RenderTargetPtr rt = createRenderTarget(rhi.get());
    QVERIFY(rt);

    std::unique_ptr<QCanvasPainterFactory> factory(new QCanvasPainterFactory);
    QCanvasPainter *painter = factory->create(rhi.get());
    QVERIFY(painter);
    QCanvasRhiPaintDriver *pd = factory->paintDriver();

    QCanvasCustomBrush brush(QStringLiteral(":/brushes/MoveBrush.qcb"));
    QVERIFY(brush.isValid());
    QVERIFY(brush.setUniformValue("offset", QPointF(500, -300)));

    QRhiCommandBuffer *cb;
    rhi->beginOffscreenFrame(&cb);
    pd->resetForNewFrame();
    pd->beginPaint(cb, rt->rt);
    painter->translate(650, 250);
    painter->rotate(0.3);
    painter->setClipRect(-60, -60, 120, 120);
    painter->resetTransform();
    painter->setFillStyle(brush);
    // Outside the clip, moved to 550, 150 - 750, 350
    painter->fillRect(50, 450, 200, 200);
    pd->endPaint(QCanvasRhiPaintDriver::EndPaintFlag::DoNotRecordRenderPass);
    cb->beginPass(rt->rt, Qt::black, { 1.0f, 0 });
    pd->renderPaint();
    cb->endPass();
    rhi->endOffscreenFrame();

    if (impl == QRhi::Null)
        return;

    const QImage image = imageFromReadback(rhi.get(), rt->tex);
    QVERIFY(testColor(image, 650, 250, Qt::green));
    QVERIFY(testColor(image, 560, 160, Qt::black));
    QVERIFY(testColor(image, 150, 550, Qt::black));
}

void tst_CanvasRhiRendering::clearRectWithCustomBrush_data()
{
    rhiTestData();
}

// clearRect clears also when the fill style is a custom brush
void tst_CanvasRhiRendering::clearRectWithCustomBrush()
{
    QFETCH(QRhi::Implementation, impl);
    QFETCH(QRhiInitParams *, initParams);

    std::unique_ptr<QRhi> rhi(QRhi::create(impl, initParams, rhiCreateFlags));
    if (!rhi)
        QSKIP("Failed to create QRhi, skip");

    RenderTargetPtr rt = createRenderTarget(rhi.get());
    QVERIFY(rt);

    std::unique_ptr<QCanvasPainterFactory> factory(new QCanvasPainterFactory);
    QCanvasPainter *painter = factory->create(rhi.get());
    QVERIFY(painter);
    QCanvasRhiPaintDriver *pd = factory->paintDriver();

    QCanvasCustomBrush brush(QStringLiteral(":/brushes/MoveBrush.qcb"));
    QVERIFY(brush.isValid());

    QRhiCommandBuffer *cb;
    rhi->beginOffscreenFrame(&cb);
    pd->resetForNewFrame();
    pd->beginPaint(cb, rt->rt);
    painter->setFillStyle(Qt::blue);
    painter->fillRect(0, 0, 1000, 400);
    painter->setFillStyle(QCanvasCustomBrush());
    painter->clearRect(100, 100, 100, 100);
    painter->setFillStyle(brush);
    painter->clearRect(500, 100, 100, 100);
    pd->endPaint(QCanvasRhiPaintDriver::EndPaintFlag::DoNotRecordRenderPass);
    cb->beginPass(rt->rt, Qt::black, { 1.0f, 0 });
    pd->renderPaint();
    cb->endPass();
    rhi->endOffscreenFrame();

    if (impl == QRhi::Null)
        return;

    const QImage image = imageFromReadback(rhi.get(), rt->tex);
    QVERIFY(testColor(image, 150, 150, Qt::transparent));
    QVERIFY(testColor(image, 550, 150, Qt::transparent));
    QVERIFY(testColor(image, 350, 150, Qt::blue));
}

void tst_CanvasRhiRendering::strokeDistanceAtJoins_data()
{
    rhiTestData();
}

// The distances interpolate evenly along the segments ending at a join
void tst_CanvasRhiRendering::strokeDistanceAtJoins()
{
    QFETCH(QRhi::Implementation, impl);
    QFETCH(QRhiInitParams *, initParams);

    std::unique_ptr<QRhi> rhi(QRhi::create(impl, initParams, rhiCreateFlags));
    if (!rhi)
        QSKIP("Failed to create QRhi, skip");

    RenderTargetPtr rt = createRenderTarget(rhi.get());
    QVERIFY(rt);

    std::unique_ptr<QCanvasPainterFactory> factory(new QCanvasPainterFactory);
    QCanvasPainter *painter = factory->create(rhi.get());
    QVERIFY(painter);
    QCanvasRhiPaintDriver *pd = factory->paintDriver();

    // Red until the distance 100, at the middle of the first segment
    QCanvasCustomBrush brush(QStringLiteral(":/brushes/SplitBrush.qcb"));
    QVERIFY(brush.isValid());
    QVERIFY(brush.setUniformValue("split", 0.25f));

    QCanvasPath corner;
    corner.moveTo(100, 100);
    corner.lineTo(300, 100);
    corner.lineTo(300, 300);

    const QCanvasPainter::LineJoin joins[] = { QCanvasPainter::LineJoin::Miter,
                                               QCanvasPainter::LineJoin::Bevel,
                                               QCanvasPainter::LineJoin::Round };
    QRhiCommandBuffer *cb;
    rhi->beginOffscreenFrame(&cb);
    pd->resetForNewFrame();
    pd->beginPaint(cb, rt->rt);
    painter->setStrokeStyle(brush);
    painter->setLineWidth(80);
    for (int i = 0; i < 3; ++i) {
        painter->setLineJoin(joins[i]);
        // Uncached and cached
        painter->translate(350 * i, 0);
        painter->beginPath();
        painter->addPath(corner);
        painter->stroke();
        painter->translate(0, 320);
        painter->stroke(corner, i + 1);
        painter->resetTransform();
    }
    pd->endPaint(QCanvasRhiPaintDriver::EndPaintFlag::DoNotRecordRenderPass);
    cb->beginPass(rt->rt, Qt::black, { 1.0f, 0 });
    pd->renderPaint();
    cb->endPass();
    rhi->endOffscreenFrame();

    if (impl == QRhi::Null)
        return;

    const QImage image = imageFromReadback(rhi.get(), rt->tex);
    for (int i = 0; i < 3; ++i) {
        for (int y : { 100, 420 }) {
            const int x = 350 * i;
            QVERIFY(testColor(image, x + 190, y, Qt::red));
            QVERIFY(testColor(image, x + 210, y, Qt::green));
            QVERIFY(testColor(image, x + 300, y + 100, Qt::green));
        }
    }
}

void tst_CanvasRhiRendering::strokeDistanceInDefines_data()
{
    rhiTestData();
}

// A brush using the stroke distance through the DEFINES or token pasting gets
// the distances
void tst_CanvasRhiRendering::strokeDistanceInDefines()
{
    QFETCH(QRhi::Implementation, impl);
    QFETCH(QRhiInitParams *, initParams);

    std::unique_ptr<QRhi> rhi(QRhi::create(impl, initParams, rhiCreateFlags));
    if (!rhi)
        QSKIP("Failed to create QRhi, skip");

    RenderTargetPtr rt = createRenderTarget(rhi.get());
    QVERIFY(rt);

    std::unique_ptr<QCanvasPainterFactory> factory(new QCanvasPainterFactory);
    QCanvasPainter *painter = factory->create(rhi.get());
    QVERIFY(painter);
    QCanvasRhiPaintDriver *pd = factory->paintDriver();

    QCanvasCustomBrush brush(QStringLiteral(":/brushes/DefineBrush.qcb"));
    QVERIFY(brush.isValid());
    QCanvasCustomBrush pasteBrush(QStringLiteral(":/brushes/PasteBrush.qcb"));
    QVERIFY(pasteBrush.isValid());

    QRhiCommandBuffer *cb;
    rhi->beginOffscreenFrame(&cb);
    pd->resetForNewFrame();
    pd->beginPaint(cb, rt->rt);
    painter->setStrokeStyle(brush);
    painter->setLineWidth(20);
    painter->beginPath();
    painter->moveTo(100, 100);
    painter->lineTo(500, 100);
    painter->stroke();
    painter->setStrokeStyle(pasteBrush);
    painter->beginPath();
    painter->moveTo(100, 200);
    painter->lineTo(500, 200);
    painter->stroke();
    pd->endPaint(QCanvasRhiPaintDriver::EndPaintFlag::DoNotRecordRenderPass);
    cb->beginPass(rt->rt, Qt::black, { 1.0f, 0 });
    pd->renderPaint();
    cb->endPass();
    rhi->endOffscreenFrame();

    if (impl == QRhi::Null)
        return;

    const QImage image = imageFromReadback(rhi.get(), rt->tex);
    QVERIFY(testColor(image, 190, 100, Qt::red));
    QVERIFY(testColor(image, 210, 100, Qt::green));
    QVERIFY(testColor(image, 190, 200, Qt::red));
    QVERIFY(testColor(image, 210, 200, Qt::green));
}

void tst_CanvasRhiRendering::strokeDistanceTransformed_data()
{
    rhiTestData();
}

// The distances are in the user space, also with non-uniform and tiny scales
void tst_CanvasRhiRendering::strokeDistanceTransformed()
{
    QFETCH(QRhi::Implementation, impl);
    QFETCH(QRhiInitParams *, initParams);

    std::unique_ptr<QRhi> rhi(QRhi::create(impl, initParams, rhiCreateFlags));
    if (!rhi)
        QSKIP("Failed to create QRhi, skip");

    RenderTargetPtr rt = createRenderTarget(rhi.get());
    QVERIFY(rt);

    std::unique_ptr<QCanvasPainterFactory> factory(new QCanvasPainterFactory);
    QCanvasPainter *painter = factory->create(rhi.get());
    QVERIFY(painter);
    QCanvasRhiPaintDriver *pd = factory->paintDriver();

    const QCanvasCustomBrush splitBrush(QStringLiteral(":/brushes/SplitBrush.qcb"));
    QVERIFY(splitBrush.isValid());
    const QCanvasCustomBrush defineBrush(QStringLiteral(":/brushes/DefineBrush.qcb"));
    QVERIFY(defineBrush.isValid());

    QCanvasPath diagonal;
    diagonal.moveTo(0, 0);
    diagonal.lineTo(200, 200);

    QRhiCommandBuffer *cb;
    rhi->beginOffscreenFrame(&cb);
    pd->resetForNewFrame();
    pd->beginPaint(cb, rt->rt);
    painter->setStrokeStyle(splitBrush);
    painter->setLineWidth(40);
    // Halfway at (100, 100), where the line x + y = 200 crosses it in the
    // user space, uncached and cached
    painter->translate(100, 100);
    painter->scale(2, 1);
    painter->beginPath();
    painter->addPath(diagonal);
    painter->stroke();
    painter->resetTransform();
    painter->translate(600, 100);
    painter->scale(2, 1);
    painter->stroke(diagonal, 1);
    painter->resetTransform();

    // Red for the first 100 user units, much less than a pixel
    const float tiny = 5.0e-7f;
    painter->setStrokeStyle(defineBrush);
    painter->translate(100, 500);
    painter->scale(tiny, tiny);
    painter->setLineWidth(20 / tiny);
    painter->beginPath();
    painter->moveTo(0, 0);
    painter->lineTo(400 / tiny, 0);
    painter->stroke();
    pd->endPaint(QCanvasRhiPaintDriver::EndPaintFlag::DoNotRecordRenderPass);
    cb->beginPass(rt->rt, Qt::black, { 1.0f, 0 });
    pd->renderPaint();
    cb->endPass();
    rhi->endOffscreenFrame();

    if (impl == QRhi::Null)
        return;

    const QImage image = imageFromReadback(rhi.get(), rt->tex);
    for (int x : { 100, 600 }) {
        // At the user space points (96, 109) and (104, 91)
        QVERIFY(testColor(image, x + 192, 100 + 109, Qt::green));
        QVERIFY(testColor(image, x + 208, 100 + 91, Qt::red));
    }
    QVERIFY(testColor(image, 150, 500, Qt::green));
}

void tst_CanvasRhiRendering::strokeTangentAtLargeScale_data()
{
    rhiTestData();
}

// The tangent keeps its direction also when the transform scales it to tiny
// lengths in the user space
void tst_CanvasRhiRendering::strokeTangentAtLargeScale()
{
    QFETCH(QRhi::Implementation, impl);
    QFETCH(QRhiInitParams *, initParams);

    std::unique_ptr<QRhi> rhi(QRhi::create(impl, initParams, rhiCreateFlags));
    if (!rhi)
        QSKIP("Failed to create QRhi, skip");

    RenderTargetPtr rt = createRenderTarget(rhi.get());
    QVERIFY(rt);

    std::unique_ptr<QCanvasPainterFactory> factory(new QCanvasPainterFactory);
    QCanvasPainter *painter = factory->create(rhi.get());
    QVERIFY(painter);
    QCanvasRhiPaintDriver *pd = factory->paintDriver();

    QCanvasCustomBrush brush(QStringLiteral(":/brushes/FrameBrush.qcb"));
    QVERIFY(brush.isValid());

    constexpr float scale = 2.0e6f;
    QRhiCommandBuffer *cb;
    rhi->beginOffscreenFrame(&cb);
    pd->resetForNewFrame();
    pd->beginPaint(cb, rt->rt);
    painter->setStrokeStyle(brush);
    painter->scale(scale);
    painter->setLineWidth(20 / scale);
    // Downwards, the tangent (0, 1)
    painter->beginPath();
    painter->moveTo(150 / scale, 100 / scale);
    painter->lineTo(150 / scale, 300 / scale);
    painter->stroke();
    pd->endPaint(QCanvasRhiPaintDriver::EndPaintFlag::DoNotRecordRenderPass);
    cb->beginPass(rt->rt, Qt::black, { 1.0f, 0 });
    pd->renderPaint();
    cb->endPass();
    rhi->endOffscreenFrame();

    if (impl == QRhi::Null)
        return;

    const QImage image = imageFromReadback(rhi.get(), rt->tex);
    const QRgb c = image.pixel(150, 200);
    QVERIFY2(qAbs(qRed(c) - 128) <= 3 && qGreen(c) >= 252,
             qPrintable(QColor(c).name()));
}

void tst_CanvasRhiRendering::strokeDistanceDashes_data()
{
    rhiTestData();
}

// With a dash pattern, the distance runs along the whole subpath, in the
// drawing order. The dash continuing over the first point of a closed
// subpath counts past the length.
void tst_CanvasRhiRendering::strokeDistanceDashes()
{
    QFETCH(QRhi::Implementation, impl);
    QFETCH(QRhiInitParams *, initParams);

    std::unique_ptr<QRhi> rhi(QRhi::create(impl, initParams, rhiCreateFlags));
    if (!rhi)
        QSKIP("Failed to create QRhi, skip");

    RenderTargetPtr rt = createRenderTarget(rhi.get());
    QVERIFY(rt);

    std::unique_ptr<QCanvasPainterFactory> factory(new QCanvasPainterFactory);
    QCanvasPainter *painter = factory->create(rhi.get());
    QVERIFY(painter);
    QCanvasRhiPaintDriver *pd = factory->paintDriver();

    // Red before the middle of the subpath, green after it
    QCanvasCustomBrush brush(QStringLiteral(":/brushes/SplitBrush.qcb"));
    QVERIFY(brush.isValid());

    // 400 long, dashes at 0-60, 100-160, 200-260 and 300-360
    QCanvasPath line;
    line.moveTo(100, 100);
    line.lineTo(500, 100);

    QRhiCommandBuffer *cb;
    rhi->beginOffscreenFrame(&cb);
    pd->resetForNewFrame();
    pd->beginPaint(cb, rt->rt);
    painter->setStrokeStyle(brush);
    painter->setLineWidth(20);

    // Uncached, cached, and scaled by 0.5 with the pattern in the user space
    painter->setLineDash({ 60, 40 });
    painter->stroke(line);
    painter->translate(0, 100);
    painter->stroke(line, 1);
    painter->resetTransform();
    painter->translate(100, 300);
    painter->scale(0.5);
    painter->translate(-100, -100);
    painter->stroke(line);
    painter->resetTransform();

    // Closed, 600 long, with dashes at 0-100, 200-400 and 500-600, the last
    // continuing over the first point to 700. In both directions, only one of
    // them is reversed for the winding.
    painter->setLineDash({ 200, 100 });
    painter->setLineDashOffset(100);
    painter->beginPath();
    painter->moveTo(700, 400);
    painter->lineTo(900, 400);
    painter->lineTo(900, 500);
    painter->lineTo(700, 500);
    painter->closePath();
    painter->stroke();
    painter->beginPath();
    painter->moveTo(1000, 400);
    painter->lineTo(1000, 500);
    painter->lineTo(1200, 500);
    painter->lineTo(1200, 400);
    painter->closePath();
    painter->stroke();

    pd->endPaint(QCanvasRhiPaintDriver::EndPaintFlag::DoNotRecordRenderPass);
    cb->beginPass(rt->rt, Qt::black, { 1.0f, 0 });
    pd->renderPaint();
    cb->endPass();
    rhi->endOffscreenFrame();

    if (impl == QRhi::Null)
        return;

    const QImage image = imageFromReadback(rhi.get(), rt->tex);
    // In the second half of each dash, which a distance starting from each
    // dash would make green
    for (const int y : { 100, 200 }) {
        QVERIFY(testColor(image, 150, y, Qt::red));
        QVERIFY(testColor(image, 250, y, Qt::red));
        QVERIFY(testColor(image, 350, y, Qt::green));
        QVERIFY(testColor(image, 450, y, Qt::green));
        QVERIFY(testColor(image, 180, y, Qt::black));
    }
    // Scaled: the line is from 100 to 300 at y 300
    QVERIFY(testColor(image, 125, 300, Qt::red));
    QVERIFY(testColor(image, 175, 300, Qt::red));
    QVERIFY(testColor(image, 225, 300, Qt::green));
    QVERIFY(testColor(image, 275, 300, Qt::green));
    QVERIFY(testColor(image, 140, 300, Qt::black));

    // Closed: the first dash continues the last one, past the length
    QVERIFY(testColor(image, 750, 400, Qt::green));
    QVERIFY(testColor(image, 850, 400, Qt::black));
    QVERIFY(testColor(image, 900, 450, Qt::red));
    QVERIFY(testColor(image, 850, 500, Qt::green));
    QVERIFY(testColor(image, 750, 500, Qt::black));
    QVERIFY(testColor(image, 700, 450, Qt::green));
    QVERIFY(testColor(image, 1000, 450, Qt::green));
    QVERIFY(testColor(image, 1050, 500, Qt::black));
    QVERIFY(testColor(image, 1150, 500, Qt::red));
    QVERIFY(testColor(image, 1200, 450, Qt::green));
    QVERIFY(testColor(image, 1150, 400, Qt::black));
    QVERIFY(testColor(image, 1050, 400, Qt::green));
}

void tst_CanvasRhiRendering::strokeFrameRender_data()
{
    rhiTestData();
}

// Compares the tangent and across written by framebrush.frag in mode 0,
// or the normal in mode 1 (with across 0).
static bool testFrame(const QImage &image, int x, int y, float tx, float ty, float across,
                      float tolerance = 0.05f)
{
    const QRgb c = image.pixel(x, y);
    const float gotTx = qRed(c) / 255.0f * 2.0f - 1.0f;
    const float gotTy = qGreen(c) / 255.0f * 2.0f - 1.0f;
    const float gotAcross = qBlue(c) / 255.0f * 2.0f - 1.0f;
    const bool result = qAbs(gotTx - tx) <= tolerance && qAbs(gotTy - ty) <= tolerance
            && qAbs(gotAcross - across) <= tolerance;
    if (!result) {
        qWarning() << "Frame mismatch at" << x << "," << y << ": got" << gotTx << gotTy << gotAcross
                   << "expected" << tx << ty << across;
    }
    return result;
}

// Compares the area of rect with the area moved by dx
static bool testSameArea(const QImage &image, const QRect &rect, int dx)
{
    const int maxFuzz = 3;
    for (int y = rect.top(); y <= rect.bottom(); y += 2) {
        for (int x = rect.left(); x <= rect.right(); x += 2) {
            const QRgb c1 = image.pixel(x, y);
            const QRgb c2 = image.pixel(x + dx, y);
            if (qAbs(qRed(c1) - qRed(c2)) > maxFuzz || qAbs(qGreen(c1) - qGreen(c2)) > maxFuzz
                || qAbs(qBlue(c1) - qBlue(c2)) > maxFuzz) {
                qWarning() << "Area mismatch at" << x << "," << y << ": got" << QColor(c2)
                           << "expected" << QColor(c1);
                return false;
            }
        }
    }
    return true;
}

// Custom brushes using the direction of the stroke and the position across it
void tst_CanvasRhiRendering::strokeFrameRender()
{
    QFETCH(QRhi::Implementation, impl);
    QFETCH(QRhiInitParams *, initParams);

    std::unique_ptr<QRhi> rhi(QRhi::create(impl, initParams, rhiCreateFlags));
    if (!rhi)
        QSKIP("Failed to create QRhi, skip");

    RenderTargetPtr rt = createRenderTarget(rhi.get());
    QVERIFY(rt);

    std::unique_ptr<QCanvasPainterFactory> factory(new QCanvasPainterFactory);
    QCanvasPainter *painter = factory->create(rhi.get());
    QVERIFY(painter);
    QCanvasRhiPaintDriver *pd = factory->paintDriver();

    QCanvasCustomBrush brush(QStringLiteral(":/brushes/FrameBrush.qcb"));
    QVERIFY(brush.isValid());
    QCanvasCustomBrush normalBrush(QStringLiteral(":/brushes/FrameBrush.qcb"));
    QVERIFY(normalBrush.setUniformValue("mode", 1));
    QCanvasCustomBrush tileBrush(QStringLiteral(":/brushes/FrameBrush.qcb"));
    QVERIFY(tileBrush.setUniformValue("mode", 2));
    QCanvasCustomBrush vertexBrush(QStringLiteral(":/brushes/FrameVertexBrush.qcb"));
    QVERIFY(vertexBrush.isValid());
    QCanvasCustomBrush acrossBrush(QStringLiteral(":/brushes/AcrossBrush.qcb"));
    QVERIFY(acrossBrush.isValid());

    // Closed rect drawn counter-clockwise on the screen, cached
    QCanvasPath rect2;
    rect2.moveTo(1000, 160);
    rect2.lineTo(1000, 300);
    rect2.lineTo(1200, 300);
    rect2.lineTo(1200, 160);
    rect2.closePath();

    QRhiCommandBuffer *cb;
    rhi->beginOffscreenFrame(&cb);
    pd->resetForNewFrame();
    pd->beginPaint(cb, rt->rt);
    painter->setLineWidth(40);
    painter->setStrokeStyle(brush);
    painter->setFillStyle(brush);

    // Straight lines
    painter->beginPath();
    painter->moveTo(100, 40);
    painter->lineTo(500, 40);
    painter->stroke();
    painter->setStrokeStyle(normalBrush);
    painter->beginPath();
    painter->moveTo(700, 40);
    painter->lineTo(1100, 40);
    painter->stroke();
    painter->setStrokeStyle(vertexBrush);
    painter->beginPath();
    painter->moveTo(100, 100);
    painter->lineTo(500, 100);
    painter->stroke();
    painter->setStrokeStyle(acrossBrush);
    painter->beginPath();
    painter->moveTo(700, 100);
    painter->lineTo(1100, 100);
    painter->stroke();
    painter->setStrokeStyle(brush);

    // Round and square caps
    painter->setLineCap(QCanvasPainter::LineCap::Round);
    painter->beginPath();
    painter->moveTo(100, 160);
    painter->lineTo(300, 160);
    painter->stroke();
    painter->setLineCap(QCanvasPainter::LineCap::Square);
    painter->beginPath();
    painter->moveTo(400, 160);
    painter->lineTo(600, 160);
    painter->stroke();
    painter->setLineCap(QCanvasPainter::LineCap::Butt);

    // Miter and round joins
    painter->setLineJoin(QCanvasPainter::LineJoin::Miter);
    painter->beginPath();
    painter->moveTo(100, 240);
    painter->lineTo(300, 240);
    painter->lineTo(300, 440);
    painter->stroke();
    painter->setLineJoin(QCanvasPainter::LineJoin::Round);
    painter->beginPath();
    painter->moveTo(400, 240);
    painter->lineTo(600, 240);
    painter->lineTo(600, 440);
    painter->stroke();
    painter->setLineJoin(QCanvasPainter::LineJoin::Miter);

    // Bezier, symmetric around x = 300
    painter->beginPath();
    painter->moveTo(100, 680);
    painter->bezierCurveTo(100, 480, 500, 480, 500, 680);
    painter->stroke();

    // Closed rects drawn in both directions, only one of them gets reversed
    // by the winding enforcement
    painter->beginPath();
    painter->moveTo(700, 160);
    painter->lineTo(900, 160);
    painter->lineTo(900, 300);
    painter->lineTo(700, 300);
    painter->closePath();
    painter->stroke();
    // Cached first without the frame, which the brush then needs
    painter->setStrokeStyle(Qt::blue);
    painter->stroke(rect2, 1);
    painter->setStrokeStyle(brush);
    painter->stroke(rect2, 1);

    // The same rounded rects with both windings, one of them gets reversed
    for (const auto winding : { QCanvasPainter::PathWinding::CounterClockWise,
                                QCanvasPainter::PathWinding::ClockWise }) {
        const int x = winding == QCanvasPainter::PathWinding::ClockWise ? 1000 : 700;
        painter->setStrokeStyle(brush);
        painter->beginPath();
        painter->roundRect(x, 360, 200, 140, 30);
        painter->setPathWinding(winding);
        painter->stroke();
        painter->setStrokeStyle(tileBrush);
        painter->beginPath();
        painter->roundRect(x, 540, 200, 140, 30);
        painter->setPathWinding(winding);
        painter->stroke();
    }

    // Fills have the default frame
    painter->fillRect(1220, 20, 50, 50);

    pd->endPaint(QCanvasRhiPaintDriver::EndPaintFlag::DoNotRecordRenderPass);
    cb->beginPass(rt->rt, Qt::black, { 1.0f, 0 });
    pd->renderPaint();
    cb->endPass();
    rhi->endOffscreenFrame();

    if (impl == QRhi::Null)
        return;

    const QImage image = imageFromReadback(rhi.get(), rt->tex);
    // Straight line, the left side is up
    QVERIFY(testFrame(image, 300, 40, 1, 0, 0));
    QVERIFY(testFrame(image, 300, 30, 1, 0, -0.5f));
    QVERIFY(testFrame(image, 300, 50, 1, 0, 0.5f));
    // The normal points to the right-hand side
    QVERIFY(testFrame(image, 900, 40, 0, 1, 0));
    // Forwarded by a custom vertex shader
    QVERIFY(testFrame(image, 300, 90, 1, 0, -0.5f));
    QVERIFY(testFrame(image, 300, 110, 1, 0, 0.5f));
    // Only across used, -0.475 and 0.525 at the centers of the pixels
    QVERIFY(qAbs(qRed(image.pixel(900, 90)) - 67) <= 2);
    QVERIFY(qAbs(qRed(image.pixel(900, 110)) - 194) <= 2);

    // Caps have the direction of the line and the position across it
    QVERIFY(testFrame(image, 90, 150, 1, 0, -0.5f));
    QVERIFY(testFrame(image, 310, 170, 1, 0, 0.5f));
    QVERIFY(testFrame(image, 390, 150, 1, 0, -0.5f));
    QVERIFY(testFrame(image, 610, 170, 1, 0, 0.5f));

    // Miter join, the segments keep their directions up to the corner
    QVERIFY(testFrame(image, 200, 240, 1, 0, 0));
    QVERIFY(testFrame(image, 290, 235, 1, 0, -0.25f));
    QVERIFY(testFrame(image, 310, 255, 0, 1, -0.5f));
    QVERIFY(testFrame(image, 300, 340, 0, 1, 0));
    QVERIFY(testFrame(image, 310, 340, 0, 1, -0.5f));
    // Round join, turning on the arc
    QVERIFY(testFrame(image, 500, 240, 1, 0, 0));
    QVERIFY(testFrame(image, 610, 229, 0.7071f, 0.7071f, -0.742f, 0.06f));
    QVERIFY(testFrame(image, 600, 340, 0, 1, 0));

    // Bezier, at t = 0.5 and t = 0.25
    QVERIFY(testFrame(image, 300, 530, 1, 0, 0));
    QVERIFY(testFrame(image, 300, 520, 1, 0, -0.5f));
    QVERIFY(testFrame(image, 300, 540, 1, 0, 0.5f));
    QVERIFY(testFrame(image, 162, 567, 0.832f, -0.555f, 0));

    // Closed rects, following the drawing direction
    QVERIFY(testFrame(image, 800, 160, 1, 0, 0));
    QVERIFY(testFrame(image, 800, 150, 1, 0, -0.5f));
    QVERIFY(testFrame(image, 690, 230, 0, -1, -0.5f));
    QVERIFY(testFrame(image, 1100, 160, -1, 0, 0));
    QVERIFY(testFrame(image, 1100, 150, -1, 0, 0.5f));
    QVERIFY(testFrame(image, 990, 230, 0, 1, 0.5f));

    // Rounded rects are the same with both windings, and the outside is on
    // the left of the drawing direction
    QVERIFY(testSameArea(image, QRect(678, 338, 244, 184), 300));
    QVERIFY(testSameArea(image, QRect(678, 518, 244, 184), 300));
    const QRgb top = image.pixel(800, 350);
    QVERIFY(qAbs(qRed(top) - 128) > 100);
    QVERIFY((qRed(top) > 128) == (qBlue(top) < 128));

    // Fills
    QVERIFY(testFrame(image, 1245, 45, 1, 0, 0));
}

void tst_CanvasRhiRendering::strokeFrameMirrored_data()
{
    rhiTestData();
}

// Under a mirroring transform, across is along the normal in the user space,
// also for the uncached paths, whose points are mirrored
void tst_CanvasRhiRendering::strokeFrameMirrored()
{
    QFETCH(QRhi::Implementation, impl);
    QFETCH(QRhiInitParams *, initParams);

    std::unique_ptr<QRhi> rhi(QRhi::create(impl, initParams, rhiCreateFlags));
    if (!rhi)
        QSKIP("Failed to create QRhi, skip");

    RenderTargetPtr rt = createRenderTarget(rhi.get());
    QVERIFY(rt);

    std::unique_ptr<QCanvasPainterFactory> factory(new QCanvasPainterFactory);
    QCanvasPainter *painter = factory->create(rhi.get());
    QVERIFY(painter);
    QCanvasRhiPaintDriver *pd = factory->paintDriver();

    QCanvasCustomBrush brush(QStringLiteral(":/brushes/FrameBrush.qcb"));
    QVERIFY(brush.isValid());
    QCanvasPath line;
    line.moveTo(0, 0);
    line.lineTo(400, 0);

    QRhiCommandBuffer *cb;
    rhi->beginOffscreenFrame(&cb);
    pd->resetForNewFrame();
    pd->beginPaint(cb, rt->rt);
    painter->setLineWidth(40);
    painter->setStrokeStyle(brush);
    // y up
    painter->translate(100, 200);
    painter->scale(1, -1);
    painter->beginPath();
    painter->addPath(line);
    painter->stroke();

    pd->endPaint(QCanvasRhiPaintDriver::EndPaintFlag::DoNotRecordRenderPass);
    cb->beginPass(rt->rt, Qt::black, { 1.0f, 0 });
    pd->renderPaint();
    cb->endPass();
    rhi->endOffscreenFrame();

    if (impl == QRhi::Null)
        return;

    const QImage image = imageFromReadback(rhi.get(), rt->tex);
    // The user space normal (0, 1) points up on the screen
    QVERIFY(testFrame(image, 300, 200, 1, 0, 0));
    QVERIFY(testFrame(image, 300, 190, 1, 0, 0.5f));
    QVERIFY(testFrame(image, 300, 210, 1, 0, -0.5f));
}

// Only the brushes using the stroke distance or frame get the second vertex
// stream: the distance and length at location 2, the tangent and across at 3.
// The fragment shaders get them at 3 and 4, after the clipping position at 2.
void tst_CanvasRhiRendering::strokeFrameStreams()
{
    QCOMPARE(sizeof(QCStrokeFrame), 5 * sizeof(float));
    QCOMPARE(offsetof(QCStrokeFrame, distance), size_t(0));
    QCOMPARE(offsetof(QCStrokeFrame, length), sizeof(float));
    QCOMPARE(offsetof(QCStrokeFrame, tx), 2 * sizeof(float));
    QCOMPARE(offsetof(QCStrokeFrame, ty), 3 * sizeof(float));
    QCOMPARE(offsetof(QCStrokeFrame, across), 4 * sizeof(float));

    auto usesStream = [](const QString &file) {
        const QCanvasCustomBrush brush(file);
        return brush.isValid() && QCanvasCustomBrushPrivate::get(brush)->program->usesStrokeDistance();
    };
    QVERIFY(usesStream(QStringLiteral(":/brushes/FrameBrush.qcb")));
    QVERIFY(usesStream(QStringLiteral(":/brushes/FrameVertexBrush.qcb")));
    QVERIFY(usesStream(QStringLiteral(":/brushes/AcrossBrush.qcb")));
    QVERIFY(usesStream(QStringLiteral(":/brushes/SplitBrush.qcb")));
    QVERIFY(!usesStream(QStringLiteral(":/brushes/FunctionBrush.qcb")));
    // Not scanned through token pasting, so it may use them
    QVERIFY(usesStream(QStringLiteral(":/brushes/PasteBrush.qcb")));

    // The brushes using only the distance do not need the frame
    auto usesFrame = [](const QString &file) {
        const QCanvasCustomBrush brush(file);
        return brush.isValid() && QCanvasCustomBrushPrivate::get(brush)->program->usesStrokeFrame();
    };
    QVERIFY(usesFrame(QStringLiteral(":/brushes/FrameBrush.qcb")));
    QVERIFY(usesFrame(QStringLiteral(":/brushes/FrameVertexBrush.qcb")));
    QVERIFY(usesFrame(QStringLiteral(":/brushes/AcrossBrush.qcb")));
    QVERIFY(!usesFrame(QStringLiteral(":/brushes/SplitBrush.qcb")));
    QVERIFY(!usesFrame(QStringLiteral(":/brushes/FunctionBrush.qcb")));

    auto locations = [](const QShader &shader) {
        QSet<int> result;
        for (const QShaderDescription::InOutVariable &input : shader.description().inputVariables())
            result.insert(input.location);
        return result;
    };
    // The vertex shader forwards both
    const QCanvasCustomBrush brush(QStringLiteral(":/brushes/FrameVertexBrush.qcb"));
    QCOMPARE(locations(brush.vertexShader()), (QSet<int> { 0, 1, 2, 3 }));
    QCOMPARE(locations(brush.fragmentShader()), (QSet<int> { 0, 1, 2, 3, 4 }));
    // Not in the brushes not using them
    const QCanvasCustomBrush functionBrush(QStringLiteral(":/brushes/FunctionBrush.qcb"));
    QVERIFY(!locations(functionBrush.vertexShader()).contains(2));
    QVERIFY(!locations(functionBrush.vertexShader()).contains(3));
    QCOMPARE(locations(functionBrush.fragmentShader()), (QSet<int> { 0, 1, 2 }));
    // Only the distance in the brushes using only it
    const QCanvasCustomBrush splitBrush(QStringLiteral(":/brushes/SplitBrush.qcb"));
    QCOMPARE(locations(splitBrush.fragmentShader()), (QSet<int> { 0, 1, 2, 3 }));

    // A vertex shader that does not forward the inputs the fragment shader
    // uses makes the brush invalid. These also declare different uniforms.
    QTest::ignoreMessage(QtWarningMsg, QRegularExpression("different uniform blocks"));
    QTest::ignoreMessage(QtWarningMsg, QRegularExpression("does not forward"));
    const QCanvasCustomBrush mixed(qsb(u":/brushes/SplitBrush.frag.qsb"_s),
                                   qsb(u":/brushes/FunctionBrush.vert.qsb"_s));
    QVERIFY(!mixed.isValid());
    // One forwarding both, with the same uniforms, is fine
    const QCanvasCustomBrush forwarding(qsb(u":/brushes/SplitBrush.frag.qsb"_s),
                                        qsb(u":/brushes/StrokeInputsVertexBrush.vert.qsb"_s));
    QVERIFY(forwarding.isValid());
}

void tst_CanvasRhiRendering::strokeFrameOverhead_data()
{
    rhiTestData();
}

// The stroke inputs add vertices at miter corners, for the outgoing segment.
// Strokes not using them must not get them. Cached strokes get them when a
// brush starts to use the inputs.
void tst_CanvasRhiRendering::strokeFrameOverhead()
{
    QFETCH(QRhi::Implementation, impl);
    QFETCH(QRhiInitParams *, initParams);

    std::unique_ptr<QRhi> rhi(QRhi::create(impl, initParams, rhiCreateFlags));
    if (!rhi)
        QSKIP("Failed to create QRhi, skip");

    RenderTargetPtr rt = createRenderTarget(rhi.get());
    QVERIFY(rt);

    std::unique_ptr<QCanvasPainterFactory> factory(new QCanvasPainterFactory);
    QCanvasPainter *painter = factory->create(rhi.get());
    QVERIFY(painter);
    QCanvasRhiPaintDriver *pd = factory->paintDriver();
    QCPainterEngine *engine = QCanvasPainterPrivate::get(painter)->m_renderer->engine();

    const QCanvasCustomBrush distanceBrush(QStringLiteral(":/brushes/SplitBrush.qcb"));
    QVERIFY(distanceBrush.isValid());
    const QCanvasCustomBrush frameBrush(QStringLiteral(":/brushes/FrameBrush.qcb"));
    QVERIFY(frameBrush.isValid());

    // A polyline with two miter corners
    QCanvasPath polyline;
    polyline.moveTo(100, 100);
    polyline.lineTo(300, 100);
    polyline.lineTo(300, 300);
    polyline.lineTo(500, 300);

    // Returns the number of stroke triangles. Without a brush, the stroke is white
    auto render = [&](const QCanvasCustomBrush *brush, bool cached) {
        QRhiCommandBuffer *cb;
        rhi->beginOffscreenFrame(&cb);
        pd->resetForNewFrame();
        pd->beginPaint(cb, rt->rt);
        painter->setLineWidth(20);
        painter->setLineJoin(QCanvasPainter::LineJoin::Miter);
        if (brush)
            painter->setStrokeStyle(*brush);
        else
            painter->setStrokeStyle(Qt::white);
        if (cached) {
            painter->stroke(polyline, 0);
        } else {
            painter->beginPath();
            painter->addPath(polyline);
            painter->stroke();
        }
        pd->endPaint(QCanvasRhiPaintDriver::EndPaintFlag::DoNotRecordRenderPass);
        cb->beginPass(rt->rt, Qt::black, { 1.0f, 0 });
        pd->renderPaint();
        cb->endPass();
        rhi->endOffscreenFrame();
        engine->syncDebugCounters();
        return engine->debugCounters().strokeTriangleCount;
    };

    const int plain = render(nullptr, false);
    QVERIFY(plain > 0);
    // Two degenerate triangles for each corner
    QCOMPARE(render(&distanceBrush, false), plain + 2 * 2);
    QCOMPARE(render(&frameBrush, false), plain + 2 * 2);

    // The cached stroke gets them when the brush needs them, and keeps them
    QCOMPARE(render(nullptr, true), plain);
    QCOMPARE(render(&distanceBrush, true), plain + 2 * 2);
    QCOMPARE(render(&frameBrush, true), plain + 2 * 2);
    QCOMPARE(render(nullptr, true), plain + 2 * 2);
}

void tst_CanvasRhiRendering::multiPathRender_data()
{
    rhiTestData();
}

// Strokes and fills of several paths are drawn as one triangle strip per
// pass. They must render the same as drawing each path separately.
void tst_CanvasRhiRendering::multiPathRender()
{
    QFETCH(QRhi::Implementation, impl);
    QFETCH(QRhiInitParams *, initParams);

    std::unique_ptr<QRhi> rhi(QRhi::create(impl, initParams, rhiCreateFlags));
    if (!rhi)
        QSKIP("Failed to create QRhi, skip");

    RenderTargetPtr rt = createRenderTarget(rhi.get());
    QVERIFY(rt);

    std::unique_ptr<QCanvasPainterFactory> factory(new QCanvasPainterFactory);
    QCanvasPainter *painter = factory->create(rhi.get());
    QVERIFY(painter);
    QCanvasRhiPaintDriver *pd = factory->paintDriver();
    QCPainterEngine *engine = QCanvasPainterPrivate::get(painter)->m_renderer->engine();

    // Subpaths with strips of different lengths: open, closed, round caps
    // and joins, curves. They don't overlap.
    auto addSubpath = [](QCanvasPath &path, int i) {
        const float x = 60 + (i % 4) * 300;
        const float y = 60 + (i / 4) * 220;
        switch (i % 4) {
        case 0:
            path.moveTo(x, y);
            path.lineTo(x + 200, y + 40);
            break;
        case 1:
            path.moveTo(x, y);
            path.lineTo(x + 100, y + 120);
            path.lineTo(x + 200, y);
            break;
        case 2:
            path.rect(x, y, 200, 120);
            break;
        case 3:
            path.circle(x + 80, y + 70, 60);
            break;
        }
    };
    // Only the closed subpaths are filled, as filling a line has
    // differences between convex and non-convex fills.
    auto isClosed = [](int i) { return i % 4 >= 2; };
    constexpr int subpathCount = 8;
    QCanvasPath merged;
    QCanvasPath mergedClosed;
    QList<QCanvasPath> separate(subpathCount);
    for (int i = 0; i < subpathCount; ++i) {
        addSubpath(merged, i);
        if (isClosed(i))
            addSubpath(mergedClosed, i);
        addSubpath(separate[i], i);
    }

    struct Result {
        QImage image;
        int fillDrawCalls = 0;
        int strokeDrawCalls = 0;
        int fillTriangles = 0;
        int strokeTriangles = 0;
    };
    auto render = [&](bool together, bool antialias, bool highQuality, bool cached) {
        QRhiCommandBuffer *cb;
        rhi->beginOffscreenFrame(&cb);
        pd->resetForNewFrame();
        pd->beginPaint(cb, rt->rt);
        painter->setAntialias(antialias ? 1.0 : 0.0);
        painter->setHighQualityStroking(highQuality);
        painter->setLineWidth(16);
        painter->setLineCap(QCanvasPainter::LineCap::Round);
        painter->setLineJoin(QCanvasPainter::LineJoin::Round);
        painter->setStrokeStyle(QColor(255, 255, 255, 160));
        painter->setFillStyle(QColor(0, 128, 255));
        auto fill = [&](const QCanvasPath &path, int group) {
            if (cached) {
                painter->fill(path, group);
            } else {
                painter->beginPath();
                painter->addPath(path);
                painter->fill();
            }
        };
        auto stroke = [&](const QCanvasPath &path, int group) {
            if (cached) {
                painter->stroke(path, group);
            } else {
                painter->beginPath();
                painter->addPath(path);
                painter->stroke();
            }
        };
        if (together) {
            fill(mergedClosed, 0);
            stroke(merged, 1);
        } else {
            for (int i = 0; i < subpathCount; ++i) {
                if (isClosed(i))
                    fill(separate[i], 2 + 2 * i);
                stroke(separate[i], 3 + 2 * i);
            }
        }
        pd->endPaint(QCanvasRhiPaintDriver::EndPaintFlag::DoNotRecordRenderPass);
        cb->beginPass(rt->rt, Qt::black, { 1.0f, 0 });
        pd->renderPaint();
        cb->endPass();
        rhi->endOffscreenFrame();
        engine->syncDebugCounters();
        Result result;
        if (impl != QRhi::Null)
            result.image = imageFromReadback(rhi.get(), rt->tex);
        result.fillDrawCalls = engine->debugCounters().fillDrawCallCount;
        result.strokeDrawCalls = engine->debugCounters().strokeDrawCallCount;
        result.fillTriangles = engine->debugCounters().fillTriangleCount;
        result.strokeTriangles = engine->debugCounters().strokeTriangleCount;
        return result;
    };

    // Without antialiasing, the fills have no strips
    for (bool antialias : { true, false }) {
        for (bool highQuality : { false, true }) {
            for (bool cached : { false, true }) {
                const Result together = render(true, antialias, highQuality, cached);
                const Result separately = render(false, antialias, highQuality, cached);

                // One draw for each stroke pass, instead of one for each subpath:
                // 1 without and 3 with high quality stroking, which has no
                // antialiasing pass without antialiasing
                const int strokePasses = highQuality ? (antialias ? 3 : 2) : 1;
                QCOMPARE(together.strokeDrawCalls, strokePasses);
                QCOMPARE(separately.strokeDrawCalls, subpathCount * strokePasses);
                // A fill with many subpaths has the stencil, antialiasing, and
                // cover passes. The separate fills are convex, with a draw for
                // the fill and for the antialiasing of each. Without
                // antialiasing, there are no antialiasing draws.
                QCOMPARE(together.fillDrawCalls, antialias ? 3 : 2);
                QCOMPARE(separately.fillDrawCalls, (subpathCount / 2) * (antialias ? 2 : 1));
                // The degenerate triangles joining the strips are not counted,
                // and the cover quad of the fill adds 2 triangles
                QCOMPARE(together.strokeTriangles, separately.strokeTriangles);
                QCOMPARE(together.fillTriangles, separately.fillTriangles + 2);

                if (impl == QRhi::Null)
                    continue;
                // The merged fill uses the non-convex fill path, while the
                // separate fills are convex, so their antialiased edges come
                // from different draws. Blending them under the translucent
                // strokes rounds differently between GPUs. Allow those small
                // differences; a missing subpath or a stray triangle between
                // strips differs much more, and over many pixels.
                constexpr int maxAllowedDiff = 16;
                constexpr int smallDiff = 4;
                constexpr int maxPixelsOverSmallDiff = RT_WIDTH * RT_HEIGHT / 1000;
                int maxDiff = 0;
                int pixelsOverSmallDiff = 0;
                for (int y = 0; y < RT_HEIGHT; ++y) {
                    const QRgb *a =
                            reinterpret_cast<const QRgb *>(together.image.constScanLine(y));
                    const QRgb *b =
                            reinterpret_cast<const QRgb *>(separately.image.constScanLine(y));
                    for (int x = 0; x < RT_WIDTH; ++x) {
                        const int diff = std::max({ qAbs(qRed(a[x]) - qRed(b[x])),
                                                    qAbs(qGreen(a[x]) - qGreen(b[x])),
                                                    qAbs(qBlue(a[x]) - qBlue(b[x])) });
                        maxDiff = std::max(maxDiff, diff);
                        if (diff > smallDiff)
                            ++pixelsOverSmallDiff;
                    }
                }
                const QString message =
                        QStringLiteral("antialias %1 highQuality %2 cached %3 maxDiff %4 "
                                       "pixelsOverSmallDiff %5")
                                .arg(antialias).arg(highQuality).arg(cached).arg(maxDiff)
                                .arg(pixelsOverSmallDiff);
                QVERIFY2(maxDiff <= maxAllowedDiff, qPrintable(message));
                QVERIFY2(pixelsOverSmallDiff <= maxPixelsOverSmallDiff, qPrintable(message));
                // The subpaths are there: the line stroke, the rect and circle fills
                QVERIFY(qGray(together.image.pixel(160, 80)) > 100);
                QVERIFY(qBlue(together.image.pixel(760, 120)) > 200);
                QVERIFY(qBlue(together.image.pixel(1040, 130)) > 200);
            }
        }
    }
}

void tst_CanvasRhiRendering::cachedPathVariantsUpdate_data()
{
    rhiTestData();
}

void tst_CanvasRhiRendering::cachedPathVariantsUpdate()
{
    QFETCH(QRhi::Implementation, impl);
    QFETCH(QRhiInitParams *, initParams);

    std::unique_ptr<QRhi> rhi(QRhi::create(impl, initParams, rhiCreateFlags));
    if (!rhi)
        QSKIP("Failed to create QRhi, skip");

    RenderTargetPtr rt = createRenderTarget(rhi.get());
    QVERIFY(rt);

    std::unique_ptr<QCanvasPainterFactory> factory(new QCanvasPainterFactory);
    QCanvasPainter *painter = factory->create(rhi.get());
    QCanvasRhiPaintDriver *pd = factory->paintDriver();

    // A path in a path group is cached for each set of properties that it is
    // drawn with, here two stroke widths and two antialiasing widths of a fill.
    // When the path changes, drawing it with the first properties updates their
    // data, and drawing it with the second properties must then update theirs
    // as well, not draw the data of the earlier path.
    QCanvasPath strokePath;
    strokePath.moveTo(50, 50);
    strokePath.lineTo(450, 50);
    QCanvasPath fillPath;
    fillPath.rect(50, 300, 150, 100);
    auto render = [&]() {
        QRhiCommandBuffer *cb;
        rhi->beginOffscreenFrame(&cb);
        pd->resetForNewFrame();
        pd->beginPaint(cb, rt->rt);
        painter->setStrokeStyle(Qt::white);
        painter->setFillStyle(Qt::white);
        for (int variant = 0; variant < 2; ++variant) {
            painter->resetTransform();
            painter->translate(variant * 600, 0);
            painter->setLineWidth(variant ? 20 : 4);
            painter->stroke(strokePath, 1);
            painter->setAntialias(variant ? 4 : 1);
            painter->fill(fillPath, 1);
        }
        painter->setAntialias(1);
        pd->endPaint(QCanvasRhiPaintDriver::EndPaintFlag::DoNotRecordRenderPass);
        cb->beginPass(rt->rt, Qt::black, { 1.0f, 0 });
        pd->renderPaint();
        cb->endPass();
        rhi->endOffscreenFrame();
        return impl != QRhi::Null ? imageFromReadback(rhi.get(), rt->tex) : QImage();
    };
    auto isOn = [](const QImage &image, int x, int y) { return qGray(image.pixel(x, y)) > 200; };

    QImage image = render();
    if (!image.isNull()) {
        for (int x : { 0, 600 }) {
            QVERIFY(isOn(image, x + 250, 50));
            QVERIFY(!isOn(image, x + 450, 120));
            QVERIFY(isOn(image, x + 125, 350));
            QVERIFY(!isOn(image, x + 375, 350));
        }
    }

    strokePath.lineTo(450, 150);
    fillPath.rect(300, 300, 150, 100);
    image = render();
    if (!image.isNull()) {
        for (int x : { 0, 600 }) {
            QVERIFY2(isOn(image, x + 250, 50), qPrintable(QString::number(x)));
            QVERIFY2(isOn(image, x + 450, 120), qPrintable(QString::number(x)));
            QVERIFY2(isOn(image, x + 125, 350), qPrintable(QString::number(x)));
            QVERIFY2(isOn(image, x + 375, 350), qPrintable(QString::number(x)));
        }
    }

    // The path changes again, with the same number of commands
    strokePath.clear();
    strokePath.moveTo(50, 50);
    strokePath.lineTo(450, 50);
    strokePath.lineTo(250, 150);
    fillPath.clear();
    fillPath.rect(50, 300, 150, 100);
    fillPath.rect(300, 300, 150, 50);
    image = render();
    if (!image.isNull()) {
        for (int x : { 0, 600 }) {
            QVERIFY2(!isOn(image, x + 450, 120), qPrintable(QString::number(x)));
            QVERIFY2(isOn(image, x + 350, 100), qPrintable(QString::number(x)));
            QVERIFY2(isOn(image, x + 375, 320), qPrintable(QString::number(x)));
            QVERIFY2(!isOn(image, x + 375, 380), qPrintable(QString::number(x)));
        }
    }
}

void tst_CanvasRhiRendering::customBrushTextureFiltering_data()
{
    rhiTestData();
}

// Brush textures are filtered by the image flags, like image patterns
void tst_CanvasRhiRendering::customBrushTextureFiltering()
{
    QFETCH(QRhi::Implementation, impl);
    QFETCH(QRhiInitParams *, initParams);

    std::unique_ptr<QRhi> rhi(QRhi::create(impl, initParams, rhiCreateFlags));
    if (!rhi)
        QSKIP("Failed to create QRhi, skip");

    RenderTargetPtr rt = createRenderTarget(rhi.get());
    QVERIFY(rt);

    std::unique_ptr<QCanvasPainterFactory> factory(new QCanvasPainterFactory);
    QCanvasPainter *painter = factory->create(rhi.get());
    QVERIFY(painter);
    QCanvasRhiPaintDriver *pd = factory->paintDriver();

    // A checker of single pixels, drawn 8 times smaller
    QImage checker(256, 256, QImage::Format_RGBA8888_Premultiplied);
    for (int y = 0; y < checker.height(); ++y) {
        for (int x = 0; x < checker.width(); ++x)
            checker.setPixel(x, y, (x + y) % 2 ? 0xffffffff : 0xff000000);
    }
    constexpr auto mipmaps = QCanvasPainter::ImageFlag::GenerateMipmaps;
    const QCanvasImage sharp = painter->addImage(checker);
    const QCanvasImage smooth = painter->addImage(checker, mipmaps);
    // Different flags give different textures, the same flags the same one
    QCOMPARE_NE(sharp.id(), smooth.id());
    QCOMPARE(painter->addImage(checker, mipmaps).id(), smooth.id());

    QCanvasCustomBrush sharpBrush(QStringLiteral(":/brushes/CenterBrush.qcb"));
    QVERIFY(sharpBrush.isValid());
    QVERIFY(sharpBrush.setTexture("source", sharp));
    QCanvasCustomBrush smoothBrush = sharpBrush;
    QVERIFY(smoothBrush.setTexture("source", smooth));

    QRhiCommandBuffer *cb;
    rhi->beginOffscreenFrame(&cb);
    pd->resetForNewFrame();
    pd->beginPaint(cb, rt->rt);
    painter->setFillStyle(sharpBrush);
    painter->fillRect(100, 100, 32, 32);
    painter->setFillStyle(smoothBrush);
    painter->fillRect(200, 100, 32, 32);
    pd->endPaint(QCanvasRhiPaintDriver::EndPaintFlag::DoNotRecordRenderPass);
    cb->beginPass(rt->rt, Qt::black, { 1.0f, 0 });
    pd->renderPaint();
    cb->endPass();
    rhi->endOffscreenFrame();

    if (impl == QRhi::Null)
        return;

    const QImage image = imageFromReadback(rhi.get(), rt->tex);
    // The largest difference from the average gray inside the rectangle
    auto maxDeviation = [&image](int left, int top) {
        int result = 0;
        for (int y = top + 2; y < top + 30; ++y) {
            for (int x = left + 2; x < left + 30; ++x)
                result = qMax(result, qAbs(qGreen(image.pixel(x, y)) - 128));
        }
        return result;
    };
    // Without mipmaps, the minified checker aliases to the sampled texels
    const int sharpDeviation = maxDeviation(100, 100);
    QVERIFY2(sharpDeviation > 100, qPrintable(QString::number(sharpDeviation)));
    // With mipmaps, it is smooth gray
    const int smoothDeviation = maxDeviation(200, 100);
    QVERIFY2(smoothDeviation <= 8, qPrintable(QString::number(smoothDeviation)));
}

void tst_CanvasRhiRendering::customBrushLocalSpace_data()
{
    rhiTestData();
}

// The positions, bounds, stroke distances and tangents of custom brushes are
// in the user space, the same with and without path groups
void tst_CanvasRhiRendering::customBrushLocalSpace()
{
    QFETCH(QRhi::Implementation, impl);
    QFETCH(QRhiInitParams *, initParams);

    std::unique_ptr<QRhi> rhi(QRhi::create(impl, initParams, rhiCreateFlags));
    if (!rhi)
        QSKIP("Failed to create QRhi, skip");

    RenderTargetPtr rt = createRenderTarget(rhi.get());
    QVERIFY(rt);

    std::unique_ptr<QCanvasPainterFactory> factory(new QCanvasPainterFactory);
    QCanvasPainter *painter = factory->create(rhi.get());
    QVERIFY(painter);
    QCanvasRhiPaintDriver *pd = factory->paintDriver();

    QCanvasCustomBrush brush(QStringLiteral(":/brushes/LocalSpaceBrush.qcb"));
    QVERIFY(brush.isValid());

    QCanvasPath rect;
    rect.rect(0, 0, 200, 100);
    QCanvasPath line;
    line.moveTo(0, 0);
    line.lineTo(200, 0);

    // Rotated by 90 degrees and scaled by 0.5: the local x axis goes down.
    // Left without a path group, right with one.
    QRhiCommandBuffer *cb;
    rhi->beginOffscreenFrame(&cb);
    pd->resetForNewFrame();
    pd->beginPaint(cb, rt->rt);
    painter->setFillStyle(brush);
    painter->setStrokeStyle(brush);
    painter->setLineWidth(10);
    for (int i = 0; i < 2; ++i) {
        painter->save();
        painter->translate(100 + i * 200, 20);
        painter->rotate(M_PI / 2);
        painter->scale(0.5);
        painter->fill(rect, i == 0 ? -1 : 1);
        painter->translate(0, 150);
        painter->stroke(line, i == 0 ? -1 : 2);
        painter->restore();
    }
    // A concave fill, translated, after a larger path: the bounds come from
    // the points of the fill alone
    painter->setFillStyle(Qt::white);
    painter->beginPath();
    painter->circle(400, 450, 140);
    painter->fill();
    painter->setFillStyle(brush);
    painter->save();
    painter->translate(600, 20);
    painter->beginPath();
    painter->moveTo(0, 0);
    painter->lineTo(100, 0);
    painter->lineTo(100, 50);
    painter->lineTo(50, 50);
    painter->lineTo(50, 100);
    painter->lineTo(0, 100);
    painter->closePath();
    painter->fill();
    painter->restore();
    pd->endPaint(QCanvasRhiPaintDriver::EndPaintFlag::DoNotRecordRenderPass);
    cb->beginPass(rt->rt, Qt::black, { 1.0f, 0 });
    pd->renderPaint();
    cb->endPass();
    rhi->endOffscreenFrame();

    if (impl == QRhi::Null)
        return;

    const QImage image = imageFromReadback(rhi.get(), rt->tex);
    auto near = [&image](int px, int py, float r, float g, float b) {
        const QColor c = image.pixelColor(px, py);
        const bool ok = qAbs(c.red() - r * 255) <= 4 && qAbs(c.green() - g * 255) <= 4
                && qAbs(c.blue() - b * 255) <= 4;
        if (!ok)
            qWarning() << px << py << c << "expected" << r * 255 << g * 255 << b * 255;
        return ok;
    };
    for (int i = 0; i < 2; ++i) {
        const int x = 100 + i * 200;
        // The rect covers x - 50 .. x and y 20 .. 120 on the canvas. The
        // local x grows downwards and the local y to the left.
        for (const QPoint p : { QPoint(x - 2, 22), QPoint(x - 2, 117), QPoint(x - 48, 70),
                                QPoint(x - 25, 40) }) {
            const float lx = (p.y() + 0.5f - 20) * 2;
            const float ly = (x - p.x() - 0.5f) * 2;
            QVERIFY(near(p.x(), p.y(), lx / 200, ly / 100, lx / 200));
        }
        // The line goes down from y 20 at x - 75. The distance is in the
        // user space, twice the distance on the canvas, and the tangent is
        // the local x axis.
        for (int y : { 40, 70, 100 })
            QVERIFY(near(x - 75, y, (y + 0.5f - 20) * 2 / 200, 1.0f, 0.0f));
    }
    // The concave fill covers 100 x 100 from (600, 20)
    for (const QPoint p : { QPoint(602, 22), QPoint(697, 22), QPoint(647, 97) }) {
        const float lx = p.x() + 0.5f - 600;
        const float ly = p.y() + 0.5f - 20;
        QVERIFY(near(p.x(), p.y(), lx / 100, ly / 100, lx / 200));
    }
}

void tst_CanvasRhiRendering::customBrushCanvasSpace_data()
{
    rhiTestData();
}

// The canvas position and size of custom brushes are in logical coordinates,
// regardless of the transform, the path groups, and the device pixel ratio
void tst_CanvasRhiRendering::customBrushCanvasSpace()
{
    QFETCH(QRhi::Implementation, impl);
    QFETCH(QRhiInitParams *, initParams);

    std::unique_ptr<QRhi> rhi(QRhi::create(impl, initParams, rhiCreateFlags));
    if (!rhi)
        QSKIP("Failed to create QRhi, skip");

    RenderTargetPtr rt = createRenderTarget(rhi.get());
    QVERIFY(rt);

    std::unique_ptr<QCanvasPainterFactory> factory(new QCanvasPainterFactory);
    QCanvasPainter *painter = factory->create(rhi.get());
    QVERIFY(painter);
    QCanvasRhiPaintDriver *pd = factory->paintDriver();

    QCanvasCustomBrush brush(QStringLiteral(":/brushes/CanvasSpaceBrush.qcb"));
    QVERIFY(brush.isValid());

    // Covers the logical canvas, half of it, when rotated by 90 degrees and
    // scaled by 2
    const QSize logicalSize(RT_WIDTH / 2, RT_HEIGHT / 2);
    QCanvasPath rect;
    rect.rect(0, -logicalSize.width() / 4.0, logicalSize.height() / 2.0, logicalSize.width() / 4.0);

    // Left half without a path group, right half with one
    QRhiCommandBuffer *cb;
    rhi->beginOffscreenFrame(&cb);
    pd->resetForNewFrame();
    pd->beginPaint(cb, rt->rt, Qt::black, logicalSize, 2.0);
    painter->setFillStyle(brush);
    for (int i = 0; i < 2; ++i) {
        painter->save();
        painter->translate(i * logicalSize.width() / 2.0, 0);
        painter->rotate(M_PI / 2);
        painter->scale(2);
        painter->fill(rect, i == 0 ? -1 : 1);
        painter->restore();
    }
    pd->endPaint(QCanvasRhiPaintDriver::EndPaintFlag::DoNotRecordRenderPass);
    cb->beginPass(rt->rt, Qt::black, { 1.0f, 0 });
    pd->renderPaint();
    cb->endPass();
    rhi->endOffscreenFrame();

    if (impl == QRhi::Null)
        return;

    const QImage image = imageFromReadback(rhi.get(), rt->tex);
    for (const QPoint p : { QPoint(2, 2), QPoint(RT_WIDTH / 2 - 3, RT_HEIGHT - 3),
                            QPoint(RT_WIDTH / 2 + 2, 2), QPoint(RT_WIDTH - 3, RT_HEIGHT - 3),
                            QPoint(RT_WIDTH / 3, RT_HEIGHT / 2) }) {
        const QColor c = image.pixelColor(p);
        const float r = (p.x() + 0.5f) / RT_WIDTH;
        const float g = (p.y() + 0.5f) / RT_HEIGHT;
        QVERIFY2(qAbs(c.red() - r * 255) <= 4 && qAbs(c.green() - g * 255) <= 4
                         && qAbs(c.blue() - 0.5f * 255) <= 4,
                 qPrintable(QString::asprintf("(%d, %d) is %d %d %d, expected %.0f %.0f %.0f",
                                              p.x(), p.y(), c.red(), c.green(), c.blue(),
                                              r * 255, g * 255, 0.5f * 255)));
    }
}

void tst_CanvasRhiRendering::customBrushMaxTextures_data()
{
    rhiTestData();
}

void tst_CanvasRhiRendering::customBrushMaxTextures()
{
    QFETCH(QRhi::Implementation, impl);
    QFETCH(QRhiInitParams *, initParams);

    std::unique_ptr<QRhi> rhi(QRhi::create(impl, initParams, rhiCreateFlags));
    if (!rhi)
        QSKIP("Failed to create QRhi, skip");

    RenderTargetPtr rt = createRenderTarget(rhi.get());
    QVERIFY(rt);

    std::unique_ptr<QCanvasPainterFactory> factory(new QCanvasPainterFactory);
    QCanvasPainter *painter = factory->create(rhi.get());
    QVERIFY(painter);
    QCanvasRhiPaintDriver *pd = factory->paintDriver();

    const QColor colors[4] = { QColor(255, 0, 0), QColor(0, 255, 0), QColor(0, 0, 255),
                               QColor(128, 64, 32) };
    QCanvasCustomBrush brush(QStringLiteral(":/brushes/MaxTexturesBrush.qcb"));
    QVERIFY(brush.isValid());
    QCOMPARE(brush.textureNames().size(), 4);
    QCOMPARE(QCanvasCustomBrushPrivate::get(brush)->program->textureMask(), 0xfu);
    for (int i = 0; i < 4; ++i) {
        QImage image(4, 4, QImage::Format_RGBA8888_Premultiplied);
        image.fill(colors[i]);
        QVERIFY(brush.setTexture("tex" + QByteArray::number(i), painter->addImage(image)));
    }

    QRhiCommandBuffer *cb;
    rhi->beginOffscreenFrame(&cb);
    pd->resetForNewFrame();
    pd->beginPaint(cb, rt->rt);
    painter->setFillStyle(brush);
    // A concave fill first: its stencil pass uses the default shaders, and
    // the textures must still be bound for the cover pass of the brush
    painter->beginPath();
    painter->moveTo(0, 300);
    painter->lineTo(800, 300);
    painter->lineTo(800, 400);
    painter->lineTo(420, 400);
    painter->lineTo(400, 360);
    painter->lineTo(380, 400);
    painter->lineTo(0, 400);
    painter->closePath();
    painter->fill();
    painter->fillRect(0, 100, 800, 100);
    pd->endPaint(QCanvasRhiPaintDriver::EndPaintFlag::DoNotRecordRenderPass);
    cb->beginPass(rt->rt, Qt::black, { 1.0f, 0 });
    pd->renderPaint();
    cb->endPass();
    rhi->endOffscreenFrame();

    if (impl == QRhi::Null)
        return;

    const QImage image = imageFromReadback(rhi.get(), rt->tex);
    for (int i = 0; i < 4; ++i) {
        QVERIFY2(testColor(image, 100 + i * 200, 150, colors[i]), qPrintable(QString::number(i)));
        QVERIFY2(testColor(image, 100 + i * 200, 330, colors[i]),
                 qPrintable(QStringLiteral("concave %1").arg(i)));
    }
}

void tst_CanvasRhiRendering::cachedStrokeScale_data()
{
    rhiTestData();
}

// The stroke of a cached path is expanded in the units of the path, and the
// vertex shader scales it. The width of the line and the antialiasing must
// still be what the stroke has without a path group under the same transform.
void tst_CanvasRhiRendering::cachedPathMirrored_data()
{
    rhiTestData();
}

// The triangles of cached paths are mirrored in the vertex shader, which
// must not cull them
void tst_CanvasRhiRendering::cachedPathMirrored()
{
    QFETCH(QRhi::Implementation, impl);
    QFETCH(QRhiInitParams *, initParams);

    std::unique_ptr<QRhi> rhi(QRhi::create(impl, initParams, rhiCreateFlags));
    if (!rhi)
        QSKIP("Failed to create QRhi, skip");

    RenderTargetPtr rt = createRenderTarget(rhi.get());
    QVERIFY(rt);

    std::unique_ptr<QCanvasPainterFactory> factory(new QCanvasPainterFactory);
    QCanvasPainter *painter = factory->create(rhi.get());
    QVERIFY(painter);
    QCanvasRhiPaintDriver *pd = factory->paintDriver();

    QCanvasPath convex;
    convex.roundRect(0, 0, 160, 100, 20);
    QCanvasPath star;
    for (int i = 0; i < 10; ++i) {
        const float a = float(M_PI) * i / 5;
        const float r = (i % 2) ? 25 : 70;
        if (i == 0)
            star.moveTo(80 + r * std::cos(a), 50 + r * std::sin(a));
        else
            star.lineTo(80 + r * std::cos(a), 50 + r * std::sin(a));
    }
    star.closePath();
    QCanvasPath line;
    line.moveTo(0, 50);
    line.lineTo(80, 10);
    line.lineTo(160, 50);

    // Each row draws the paths uncached on the left and cached on the right
    auto render = [&](qreal sx, qreal sy) {
        QRhiCommandBuffer *cb;
        rhi->beginOffscreenFrame(&cb);
        pd->resetForNewFrame();
        pd->beginPaint(cb, rt->rt);
        painter->setFillStyle(Qt::white);
        painter->setStrokeStyle(Qt::white);
        painter->setLineWidth(12);
        int row = 0;
        for (const QCanvasPath *path : { &convex, &star, &line }) {
            for (int cached = 0; cached < 2; ++cached) {
                painter->resetTransform();
                painter->translate(cached * 400 + 200, row * 200 + 100);
                painter->scale(sx, sy);
                painter->translate(-80, -50);
                if (path == &line) {
                    if (cached) {
                        painter->stroke(*path, 1);
                    } else {
                        painter->beginPath();
                        painter->addPath(*path);
                        painter->stroke();
                    }
                } else if (cached) {
                    painter->fill(*path, 1);
                } else {
                    painter->beginPath();
                    painter->addPath(*path);
                    painter->fill();
                }
            }
            ++row;
        }
        pd->endPaint(QCanvasRhiPaintDriver::EndPaintFlag::DoNotRecordRenderPass);
        cb->beginPass(rt->rt, Qt::black, { 1.0f, 0 });
        pd->renderPaint();
        cb->endPass();
        rhi->endOffscreenFrame();
        return impl != QRhi::Null ? imageFromReadback(rhi.get(), rt->tex) : QImage();
    };
    // The amount of ink in a rectangle, as the sum of the gray values
    auto ink = [](const QImage &image, const QRect &rect) {
        qreal sum = 0;
        for (int y = rect.top(); y <= rect.bottom(); ++y) {
            for (int x = rect.left(); x <= rect.right(); ++x)
                sum += qGray(image.pixel(x, y));
        }
        return sum / 255.0;
    };

    for (const QPointF &scale : { QPointF(1, 1), QPointF(1, -1), QPointF(-1, 1), QPointF(-1, -1) }) {
        const QImage image = render(scale.x(), scale.y());
        if (impl == QRhi::Null)
            continue;
        for (int row = 0; row < 3; ++row) {
            const qreal uncached = ink(image, QRect(100, row * 200, 200, 200));
            const qreal cached = ink(image, QRect(500, row * 200, 200, 200));
            const QString message = QStringLiteral("scale %1 %2 row %3: cached %4, uncached %5")
                                            .arg(scale.x()).arg(scale.y()).arg(row)
                                            .arg(cached).arg(uncached);
            QVERIFY2(uncached > 1000, qPrintable(message));
            QVERIFY2(qAbs(cached - uncached) <= 0.02 * uncached, qPrintable(message));
        }
    }
}

void tst_CanvasRhiRendering::cachedStrokeScale()
{
    QFETCH(QRhi::Implementation, impl);
    QFETCH(QRhiInitParams *, initParams);

    std::unique_ptr<QRhi> rhi(QRhi::create(impl, initParams, rhiCreateFlags));
    if (!rhi)
        QSKIP("Failed to create QRhi, skip");

    RenderTargetPtr rt = createRenderTarget(rhi.get());
    QVERIFY(rt);

    std::unique_ptr<QCanvasPainterFactory> factory(new QCanvasPainterFactory);
    QCanvasPainter *painter = factory->create(rhi.get());
    QVERIFY(painter);
    QCanvasRhiPaintDriver *pd = factory->paintDriver();
    QCPainterEngine *engine = QCanvasPainterPrivate::get(painter)->m_renderer->engine();

    QCanvasPath path;
    path.moveTo(10, 10);
    path.lineTo(70, 10);
    path.lineTo(70, 40);
    path.lineTo(10, 40);
    path.closePath();
    path.moveTo(10, 10);
    path.lineTo(70, 40);

    auto render = [&](qreal scale, qreal width, qreal antialias, bool cached) {
        QRhiCommandBuffer *cb;
        rhi->beginOffscreenFrame(&cb);
        pd->resetForNewFrame();
        pd->beginPaint(cb, rt->rt);
        painter->setAntialias(antialias);
        painter->resetTransform();
        painter->translate(20, 20);
        painter->scale(scale);
        painter->setLineWidth(width);
        painter->setLineCap(QCanvasPainter::LineCap::Butt);
        painter->setLineJoin(QCanvasPainter::LineJoin::Miter);
        painter->setStrokeStyle(Qt::white);
        if (cached) {
            painter->stroke(path, 0);
        } else {
            painter->beginPath();
            painter->addPath(path);
            painter->stroke();
        }
        pd->endPaint(QCanvasRhiPaintDriver::EndPaintFlag::DoNotRecordRenderPass);
        cb->beginPass(rt->rt, Qt::black, { 1.0f, 0 });
        pd->renderPaint();
        cb->endPass();
        rhi->endOffscreenFrame();
        engine->syncDebugCounters();
        return impl != QRhi::Null ? imageFromReadback(rhi.get(), rt->tex) : QImage();
    };
    // The amount of ink, as the sum of the gray values
    auto ink = [](const QImage &image) {
        qreal sum = 0;
        for (int y = 0; y < image.height(); ++y) {
            const QRgb *line = reinterpret_cast<const QRgb *>(image.constScanLine(y));
            for (int x = 0; x < image.width(); ++x)
                sum += qGray(line[x]);
        }
        return sum / 255.0;
    };

    // The cached geometry is made at the first scale and used at the others,
    // when it does not depend on the scale. With antialiasing it does, as the
    // antialiasing is sized in device pixels, so it is made for the scale
    // rounded to a power of two. 1.5 and 0.7 are in between, where the
    // antialiasing is off by up to sqrt(2) but the width of the line is right.
    for (qreal antialias : { 0.0, 1.0 }) {
        for (qreal scale : { 1.0, 2.0, 0.5, 4.0, 1.5, 0.7 }) {
            // A hairline (one device pixel without the transform) and a line
            // that is scaled with the transform
            for (qreal width : { 1.0 / scale, 3.0 }) {
                const QImage cached = render(scale, width, antialias, true);
                const QImage uncached = render(scale, width, antialias, false);
                if (impl == QRhi::Null)
                    continue;
                const qreal cachedInk = ink(cached);
                const qreal uncachedInk = ink(uncached);
                const QString message = QStringLiteral("antialias %1 scale %2 width %3: ink %4, "
                                                       "without the path group %5")
                                                .arg(antialias).arg(scale).arg(width)
                                                .arg(cachedInk).arg(uncachedInk);
                QVERIFY2(uncachedInk > 50, qPrintable(message));
                // Thin lines are sensitive to the rounding of the vertices, but a
                // wrong width is at least 30 % off. With antialiasing between the
                // powers of two the fringe is not the right width, which is most
                // of the ink of a hairline.
                const bool exact = antialias == 0.0
                                   || qFuzzyCompare(std::exp2(std::round(std::log2(scale))), scale);
                QVERIFY2(qAbs(cachedInk - uncachedInk) <= (exact ? 0.1 : 0.4) * uncachedInk,
                         qPrintable(message));
            }
        }
    }

    // The segments of round caps and joins are divided in device pixels, so
    // also without antialiasing their data is made for the scale. Otherwise
    // drawing at 0.25 and then at 16 would show at 16 the caps with the few
    // segments made for 0.25, and a path in small units drawn at a large scale
    // would have caps of two segments.
    auto renderRound = [&](qreal scale) {
        QRhiCommandBuffer *cb;
        rhi->beginOffscreenFrame(&cb);
        pd->resetForNewFrame();
        pd->beginPaint(cb, rt->rt);
        painter->setAntialias(0.0);
        painter->resetTransform();
        painter->scale(scale);
        painter->setLineWidth(20.0);
        painter->setLineCap(QCanvasPainter::LineCap::Round);
        painter->setLineJoin(QCanvasPainter::LineJoin::Round);
        painter->setStrokeStyle(Qt::white);
        painter->stroke(path, 0);
        pd->endPaint();
        rhi->endOffscreenFrame();
        engine->syncDebugCounters();
        return engine->debugCounters().cachedPathVertexDataSize;
    };
    painter->removePathGroup(0);
    const int sizeAtSmall = renderRound(0.25);
    painter->removePathGroup(0);
    const int sizeAtLarge = renderRound(16.0);
    QVERIFY(sizeAtSmall > 0);
    QCOMPARE_GT(sizeAtLarge, sizeAtSmall);
    painter->removePathGroup(0);
    renderRound(0.25);
    QCOMPARE(renderRound(16.0), sizeAtLarge);
    QCOMPARE(renderRound(0.25), sizeAtSmall);
    painter->removePathGroup(0);
    // Without round caps and joins the data is used at all scales, so drawing
    // at two scales in a frame makes only one
    auto renderSquare = [&](std::initializer_list<qreal> scales, const QList<qreal> &dash = {}) {
        QRhiCommandBuffer *cb;
        rhi->beginOffscreenFrame(&cb);
        pd->resetForNewFrame();
        pd->beginPaint(cb, rt->rt);
        painter->setAntialias(0.0);
        painter->setLineWidth(20.0);
        painter->setLineCap(QCanvasPainter::LineCap::Square);
        painter->setLineDash(dash);
        painter->setStrokeStyle(Qt::white);
        for (qreal scale : scales) {
            painter->resetTransform();
            painter->scale(scale);
            painter->stroke(path, 0);
        }
        pd->endPaint();
        rhi->endOffscreenFrame();
        engine->syncDebugCounters();
        return engine->debugCounters().cachedPathVertexDataSize;
    };
    const int squareSize = renderSquare({ 0.25 });
    QVERIFY(squareSize > 0);
    QCOMPARE(renderSquare({ 0.25, 16.0 }), squareSize);
    painter->removePathGroup(0);
    // The dashes of the data are in the units of the path too, so the data is
    // the same whatever scale it is first made at. The first dash ends 0.02
    // after the corner at (70, 10), which is within a device pixel tolerance
    // at 0.25 but not at 16.
    const QList<qreal> dash = { 60.02, 20.0 };
    const int dashedSize = renderSquare({ 0.25 }, dash);
    QVERIFY(dashedSize > 0);
    painter->removePathGroup(0);
    QCOMPARE(renderSquare({ 16.0 }, dash), dashedSize);
    painter->removePathGroup(0);

    // The data of other scales of a path is removed, so that zooming does not
    // grow the cache
    int firstSize = -1;
    for (qreal scale : { 1.0, 2.0, 0.5, 4.0, 1.5, 3.0 }) {
        render(scale, 2.0, 1.0, true);
        const int size = engine->debugCounters().cachedPathVertexDataSize;
        if (firstSize < 0)
            firstSize = size;
        QVERIFY(firstSize > 0);
        QCOMPARE(size, firstSize);
    }

    // The data of the scales that the earlier passes of the frame use is kept,
    // so drawing the path at two scales in the same frame doesn't make the data
    // again at every pass. A later frame that strokes the path at a new scale
    // removes the scales that it doesn't use.
    // Without the data of the widths above, which is not dependent on the scale.
    painter->removePathGroup(0);
    auto renderPasses = [&](std::initializer_list<qreal> scales) {
        QRhiCommandBuffer *cb;
        rhi->beginOffscreenFrame(&cb);
        pd->resetForNewFrame();
        for (qreal scale : scales) {
            pd->beginPaint(cb, rt->rt);
            painter->setAntialias(1.0);
            painter->resetTransform();
            painter->scale(scale);
            painter->setLineWidth(2.0);
            painter->setStrokeStyle(Qt::white);
            painter->stroke(path, 0);
            pd->endPaint();
        }
        rhi->endOffscreenFrame();
        engine->syncDebugCounters();
        return engine->debugCounters().cachedPathVertexDataSize;
    };
    const int sizeAt1 = renderPasses({ 1.0 });
    const int sizeAt4 = renderPasses({ 4.0 });
    QVERIFY(sizeAt1 > 0 && sizeAt4 > 0);
    QCOMPARE(renderPasses({ 1.0, 4.0 }), sizeAt1 + sizeAt4);
    QCOMPARE(renderPasses({ 1.0, 4.0 }), sizeAt1 + sizeAt4);
    QCOMPARE(renderPasses({ 2.0 }), sizeAt4);

    // A new scale removes only the data of the same style, so alternating
    // between two widths on successive frames keeps the data of both
    painter->removePathGroup(0);
    render(1.0, 2.0, 1.0, true);
    const int sizeOfWidth2 = engine->debugCounters().cachedPathVertexDataSize;
    render(1.0, 4.0, 1.0, true);
    const int sizeOfBoth = engine->debugCounters().cachedPathVertexDataSize;
    QVERIFY(sizeOfWidth2 > 0 && sizeOfBoth > sizeOfWidth2);
    for (qreal width : { 2.0, 4.0, 2.0 }) {
        render(1.0, width, 1.0, true);
        QCOMPARE(engine->debugCounters().cachedPathVertexDataSize, sizeOfBoth);
    }
    // A new scale of one of them replaces only its own data
    render(2.0, 2.0, 1.0, true);
    QCOMPARE(engine->debugCounters().cachedPathVertexDataSize, sizeOfBoth);
    render(2.0, 4.0, 1.0, true);
    QCOMPARE(engine->debugCounters().cachedPathVertexDataSize, sizeOfBoth);

    // When the path changes, the data of each scale is made again. Stroking it
    // at the first scale doesn't make the data of the other scale up to date.
    auto renderScales = [&]() {
        QRhiCommandBuffer *cb;
        rhi->beginOffscreenFrame(&cb);
        pd->resetForNewFrame();
        pd->beginPaint(cb, rt->rt);
        painter->setAntialias(1.0);
        painter->setLineWidth(3.0);
        painter->setStrokeStyle(Qt::white);
        for (qreal scale : { 1.0, 4.0 }) {
            painter->resetTransform();
            painter->translate(20, 20);
            painter->scale(scale);
            painter->stroke(path, 0);
        }
        pd->endPaint(QCanvasRhiPaintDriver::EndPaintFlag::DoNotRecordRenderPass);
        cb->beginPass(rt->rt, Qt::black, { 1.0f, 0 });
        pd->renderPaint();
        cb->endPass();
        rhi->endOffscreenFrame();
        return impl != QRhi::Null ? imageFromReadback(rhi.get(), rt->tex) : QImage();
    };
    auto isOn = [](const QImage &image, int x, int y) { return qGray(image.pixel(x, y)) > 200; };
    QImage image = renderScales();
    if (!image.isNull()) {
        QVERIFY(!isOn(image, 80, 120));
        QVERIFY(!isOn(image, 200, 420));
    }
    path.moveTo(10, 100);
    path.lineTo(70, 100);
    image = renderScales();
    if (!image.isNull()) {
        QVERIFY(isOn(image, 80, 120));
        QVERIFY(isOn(image, 200, 420));
    }
}

void tst_CanvasRhiRendering::cachedPathTransformedClip_data()
{
    rhiTestData();
}

// The points of cached paths are not transformed, and the clip that is made under a transform
// has to be in the coordinates of the points. The result must be what it is without a path group,
// also the antialiasing of the edges of the clip, which is in device pixels.
void tst_CanvasRhiRendering::cachedPathTransformedClip()
{
    QFETCH(QRhi::Implementation, impl);
    QFETCH(QRhiInitParams *, initParams);

    std::unique_ptr<QRhi> rhi(QRhi::create(impl, initParams, rhiCreateFlags));
    if (!rhi)
        QSKIP("Failed to create QRhi, skip");
    if (impl == QRhi::Null)
        QSKIP("Needs the rendered pixels");

    RenderTargetPtr rt = createRenderTarget(rhi.get());
    QVERIFY(rt);

    std::unique_ptr<QCanvasPainterFactory> factory(new QCanvasPainterFactory);
    QCanvasPainter *painter = factory->create(rhi.get());
    QVERIFY(painter);
    QCanvasRhiPaintDriver *pd = factory->paintDriver();

    // The stroke of the box is partly inside the clip. The fill of the larger
    // path covers the clip, so the only edges of the fill are those of the clip.
    QCanvasPath box;
    box.rect(0, 0, 180, 90);
    QCanvasPath cover;
    cover.rect(-50, -50, 400, 300);

    auto render = [&](qreal scale, int group, bool stroke) {
        QRhiCommandBuffer *cb;
        rhi->beginOffscreenFrame(&cb);
        pd->resetForNewFrame();
        pd->beginPaint(cb, rt->rt);
        painter->resetTransform();
        painter->translate(100, 80);
        painter->scale(scale);
        painter->rotate(0.3);
        painter->setClipRect(QRectF(10, 10, 200, 100));
        painter->setFillStyle(Qt::white);
        painter->setStrokeStyle(Qt::white);
        painter->setLineWidth(8);
        if (stroke)
            painter->stroke(box, group);
        else
            painter->fill(cover, group);
        pd->endPaint(QCanvasRhiPaintDriver::EndPaintFlag::DoNotRecordRenderPass);
        cb->beginPass(rt->rt, Qt::black, { 1.0f, 0 });
        pd->renderPaint();
        cb->endPass();
        rhi->endOffscreenFrame();
        return imageFromReadback(rhi.get(), rt->tex);
    };

    // At 4 the width of the antialiasing would be 4 pixels if it was scaled with the path
    for (qreal scale : { 1.5, 4.0 }) {
        for (bool stroke : { false, true }) {
            const QImage uncached = render(scale, -1, stroke);
            const QImage cached = render(scale, stroke ? 1 : 0, stroke);
            QCOMPARE(cached.size(), uncached.size());
            int inside = 0;
            int different = 0;
            for (int y = 0; y < cached.height(); ++y) {
                for (int x = 0; x < cached.width(); ++x) {
                    inside += cached.pixel(x, y) != qRgb(0, 0, 0);
                    different += qAbs(qGray(cached.pixel(x, y)) - qGray(uncached.pixel(x, y))) > 64;
                }
            }
            // Something is drawn, as the clip is where the path is, and it is the same
            const QString message = QStringLiteral("scale %1 stroke %2: %3 pixels, %4 differ")
                                            .arg(scale).arg(stroke).arg(inside).arg(different);
            QVERIFY2(inside > 500, qPrintable(message));
            QVERIFY2(different < 20, qPrintable(message));
        }
    }
}

void tst_CanvasRhiRendering::cachedFillScale_data()
{
    rhiTestData();
}

// The antialiasing fringe of a cached fill is made in the units of the path, and the vertex
// shader scales it. It must still be in device pixels, as it is without a path group.
void tst_CanvasRhiRendering::cachedFillScale()
{
    QFETCH(QRhi::Implementation, impl);
    QFETCH(QRhiInitParams *, initParams);

    std::unique_ptr<QRhi> rhi(QRhi::create(impl, initParams, rhiCreateFlags));
    if (!rhi)
        QSKIP("Failed to create QRhi, skip");

    RenderTargetPtr rt = createRenderTarget(rhi.get());
    QVERIFY(rt);

    std::unique_ptr<QCanvasPainterFactory> factory(new QCanvasPainterFactory);
    QCanvasPainter *painter = factory->create(rhi.get());
    QVERIFY(painter);
    QCanvasRhiPaintDriver *pd = factory->paintDriver();
    QCPainterEngine *engine = QCanvasPainterPrivate::get(painter)->m_renderer->engine();

    // A convex path, which has half of the fringe, and a concave one, which is
    // filled with the stencil and has all of it
    QCanvasPath convex;
    convex.rect(0, 0, 60, 30);
    QCanvasPath concave;
    concave.moveTo(0, 0);
    concave.lineTo(60, 0);
    concave.lineTo(30, 15);
    concave.lineTo(60, 30);
    concave.lineTo(0, 30);
    concave.closePath();

    auto render = [&](const QCanvasPath &path, qreal scale, qreal antialias, int group) {
        QRhiCommandBuffer *cb;
        rhi->beginOffscreenFrame(&cb);
        pd->resetForNewFrame();
        pd->beginPaint(cb, rt->rt);
        painter->setAntialias(antialias);
        painter->resetTransform();
        painter->translate(40, 30);
        painter->scale(scale);
        painter->rotate(0.3);
        painter->setFillStyle(Qt::white);
        painter->fill(path, group);
        pd->endPaint(QCanvasRhiPaintDriver::EndPaintFlag::DoNotRecordRenderPass);
        cb->beginPass(rt->rt, Qt::black, { 1.0f, 0 });
        pd->renderPaint();
        cb->endPass();
        rhi->endOffscreenFrame();
        engine->syncDebugCounters();
        return impl != QRhi::Null ? imageFromReadback(rhi.get(), rt->tex) : QImage();
    };

    // The cached geometry is made at the first scale and used at the others when
    // it does not depend on the scale, without antialiasing. With antialiasing it
    // is made for the scale rounded to a power of two. At 1.5 and 0.7 in between
    // the fringe is off by up to sqrt(2), but not by the scale.
    for (const QCanvasPath *path : { &convex, &concave }) {
        for (qreal antialias : { 0.0, 1.0 }) {
            for (qreal scale : { 1.0, 4.0, 0.5, 8.0, 1.5, 0.7 }) {
                const QImage cached = render(*path, scale, antialias, 0);
                const QImage uncached = render(*path, scale, antialias, -1);
                if (impl == QRhi::Null)
                    continue;
                int inside = 0;
                int different = 0;
                for (int y = 0; y < cached.height(); ++y) {
                    for (int x = 0; x < cached.width(); ++x) {
                        inside += cached.pixel(x, y) != qRgb(0, 0, 0);
                        different += qAbs(qGray(cached.pixel(x, y)) - qGray(uncached.pixel(x, y))) > 64;
                    }
                }
                const QString message = QStringLiteral("%1 antialias %2 scale %3: %4 pixels, %5 differ")
                                                .arg(path == &convex ? "convex" : "concave")
                                                .arg(antialias).arg(scale).arg(inside).arg(different);
                QVERIFY2(inside > 100, qPrintable(message));
                QVERIFY2(different < 20, qPrintable(message));
            }
        }
        painter->removePathGroup(0);
    }

    // The data of other scales of a path is removed, so that zooming does not
    // grow the cache
    int firstSize = -1;
    for (qreal scale : { 1.0, 2.0, 0.5, 4.0, 1.5, 3.0 }) {
        render(concave, scale, 1.0, 0);
        const int size = engine->debugCounters().cachedPathVertexDataSize;
        if (firstSize < 0)
            firstSize = size;
        QVERIFY(firstSize > 0);
        QCOMPARE(size, firstSize);
    }

    // A new scale removes only the data of the same antialiasing, so
    // alternating between two amounts on successive frames keeps the data of
    // both
    painter->removePathGroup(0);
    render(concave, 1.0, 1.0, 0);
    const int sizeOfOne = engine->debugCounters().cachedPathVertexDataSize;
    render(concave, 1.0, 2.0, 0);
    const int sizeOfBoth = engine->debugCounters().cachedPathVertexDataSize;
    QVERIFY(sizeOfOne > 0 && sizeOfBoth > sizeOfOne);
    for (qreal antialias : { 1.0, 2.0, 1.0 }) {
        render(concave, 1.0, antialias, 0);
        QCOMPARE(engine->debugCounters().cachedPathVertexDataSize, sizeOfBoth);
    }
    render(concave, 2.0, 1.0, 0);
    QCOMPARE(engine->debugCounters().cachedPathVertexDataSize, sizeOfBoth);
}

void tst_CanvasRhiRendering::cachedCurveScale_data()
{
    rhiTestData();
}

// The curves of a cached path are flattened in the units of the path. When the
// data is made for a scale, they must be flattened for it, as without a path
// group, or the segments next to a sharp corner differ, and so does its join.
void tst_CanvasRhiRendering::cachedCurveScale()
{
    QFETCH(QRhi::Implementation, impl);
    QFETCH(QRhiInitParams *, initParams);

    std::unique_ptr<QRhi> rhi(QRhi::create(impl, initParams, rhiCreateFlags));
    if (!rhi)
        QSKIP("Failed to create QRhi, skip");

    RenderTargetPtr rt = createRenderTarget(rhi.get());
    QVERIFY(rt);

    std::unique_ptr<QCanvasPainterFactory> factory(new QCanvasPainterFactory);
    QCanvasPainter *painter = factory->create(rhi.get());
    QVERIFY(painter);
    QCanvasRhiPaintDriver *pd = factory->paintDriver();

    // Curves that meet a line at sharp corners
    QCanvasPath path;
    for (int i = 0; i < 4; ++i) {
        const float x = i * 220.0f;
        path.moveTo(x, 60);
        path.quadraticCurveTo(x + 90, 0, x + 180, 60);
        path.closePath();
        path.moveTo(x, 160);
        path.bezierCurveTo(x, 100, x + 140 + i * 10, 100, x + 140 + i * 10, 160);
        path.closePath();
    }

    auto render = [&](qreal scale, bool stroke, int group) {
        QRhiCommandBuffer *cb;
        rhi->beginOffscreenFrame(&cb);
        pd->resetForNewFrame();
        pd->beginPaint(cb, rt->rt);
        painter->resetTransform();
        painter->translate(10, 10);
        painter->scale(scale);
        if (stroke) {
            painter->setStrokeStyle(Qt::white);
            painter->setLineWidth(3);
            painter->stroke(path, group);
        } else {
            painter->setFillStyle(Qt::white);
            painter->fill(path, group);
        }
        pd->endPaint(QCanvasRhiPaintDriver::EndPaintFlag::DoNotRecordRenderPass);
        cb->beginPass(rt->rt, Qt::black, { 1.0f, 0 });
        pd->renderPaint();
        cb->endPass();
        rhi->endOffscreenFrame();
        return impl != QRhi::Null ? imageFromReadback(rhi.get(), rt->tex) : QImage();
    };

    for (bool stroke : { false, true }) {
        for (qreal scale : { 1.0, 0.5, 0.25, 2.0 }) {
            const QImage cached = render(scale, stroke, 0);
            const QImage uncached = render(scale, stroke, -1);
            painter->removePathGroup(0);
            if (impl == QRhi::Null)
                continue;
            int inside = 0;
            int different = 0;
            for (int y = 0; y < cached.height(); ++y) {
                for (int x = 0; x < cached.width(); ++x) {
                    inside += cached.pixel(x, y) != qRgb(0, 0, 0);
                    different += qAbs(qGray(cached.pixel(x, y)) - qGray(uncached.pixel(x, y))) > 64;
                }
            }
            const QString message = QStringLiteral("%1 scale %2: %3 pixels, %4 differ")
                                            .arg(stroke ? "stroke" : "fill")
                                            .arg(scale).arg(inside).arg(different);
            qInfo("%s", qPrintable(message));
            QVERIFY2(inside > 100, qPrintable(message));
            QVERIFY2(different < 3, qPrintable(message));
        }
    }
}

void tst_CanvasRhiRendering::cachedPathDevicePixelRatio_data()
{
    rhiTestData();
}

// The curves are flattened with a tolerance in device pixels also when the data
// is used at all scales, without antialiasing. So the data made at one device
// pixel ratio is not used at another, where the curves would be too coarse.
void tst_CanvasRhiRendering::cachedPathDevicePixelRatio()
{
    QFETCH(QRhi::Implementation, impl);
    QFETCH(QRhiInitParams *, initParams);

    std::unique_ptr<QRhi> rhi(QRhi::create(impl, initParams, rhiCreateFlags));
    if (!rhi)
        QSKIP("Failed to create QRhi, skip");

    RenderTargetPtr rt = createRenderTarget(rhi.get());
    QVERIFY(rt);

    std::unique_ptr<QCanvasPainterFactory> factory(new QCanvasPainterFactory);
    QCanvasPainter *painter = factory->create(rhi.get());
    QVERIFY(painter);
    QCanvasRhiPaintDriver *pd = factory->paintDriver();
    QCPainterEngine *engine = QCanvasPainterPrivate::get(painter)->m_renderer->engine();

    QCanvasPath path;
    path.circle(30, 30, 25);

    auto render = [&](float dpr, bool stroke, float antialias = 0.0f) {
        QRhiCommandBuffer *cb;
        rhi->beginOffscreenFrame(&cb);
        pd->resetForNewFrame();
        pd->beginPaint(cb, rt->rt, Qt::black, rt->rt->pixelSize() / dpr, dpr);
        painter->setAntialias(antialias);
        if (stroke) {
            painter->setStrokeStyle(Qt::white);
            painter->setLineWidth(3);
            painter->stroke(path, 0);
        } else {
            painter->setFillStyle(Qt::white);
            painter->fill(path, 0);
        }
        pd->endPaint();
        rhi->endOffscreenFrame();
        engine->syncDebugCounters();
        return engine->debugCounters().cachedPathVertexDataSize;
    };

    for (bool stroke : { false, true }) {
        painter->removePathGroup(0);
        const int sizeAt1 = render(1.0f, stroke);
        painter->removePathGroup(0);
        const int sizeAt4 = render(4.0f, stroke);
        QVERIFY(sizeAt1 > 0);
        QCOMPARE_GT(sizeAt4, sizeAt1);
        // Both are kept, so switching between them makes nothing again
        painter->removePathGroup(0);
        render(1.0f, stroke);
        QCOMPARE(render(4.0f, stroke), sizeAt1 + sizeAt4);
        QCOMPARE(render(1.0f, stroke), sizeAt1 + sizeAt4);
    }

    // With antialiasing the data is for one scale, and the data made at
    // another device pixel ratio is replaced
    for (bool stroke : { false, true }) {
        painter->removePathGroup(0);
        const int sizeAt4 = render(4.0f, stroke, 1.0f);
        QVERIFY(sizeAt4 > 0);
        painter->removePathGroup(0);
        render(1.0f, stroke, 1.0f);
        QCOMPARE(render(4.0f, stroke, 1.0f), sizeAt4);
    }
}

// Only affine transforms are supported. The perspective part of a transform is
// ignored, so that it does not apply to some of the drawing and not the rest.
void tst_CanvasRhiRendering::perspectiveTransformIgnored()
{
    QRhiNullInitParams params;
    std::unique_ptr<QRhi> rhi(QRhi::create(QRhi::Null, &params));
    QVERIFY(rhi);
    std::unique_ptr<QCanvasPainterFactory> factory(new QCanvasPainterFactory);
    QCanvasPainter *painter = factory->create(rhi.get());
    QVERIFY(painter);

    const QTransform perspective(1, 0.5, 0.002,
                                 -0.5, 1, 0.001,
                                 20, 30, 1.5);
    const QTransform affine(1, 0.5, -0.5, 1, 20, 30);

    painter->setTransform(perspective);
    QCOMPARE(painter->getTransform(), affine);

    painter->resetTransform();
    painter->translate(10, 0);
    painter->transform(perspective);
    QCOMPARE(painter->getTransform(), affine * QTransform::fromTranslate(10, 0));

    // Affine transforms are used as they are
    const QTransform scaled = QTransform(affine).scale(2, 3);
    painter->setTransform(scaled);
    QCOMPARE(painter->getTransform(), scaled);
}

void tst_CanvasRhiRendering::restoreClip_data()
{
    rhiTestData();
}

// restore() restores the clip, also whether there is one and of which kind.
void tst_CanvasRhiRendering::restoreClip()
{
    QFETCH(QRhi::Implementation, impl);
    QFETCH(QRhiInitParams *, initParams);

    std::unique_ptr<QRhi> rhi(QRhi::create(impl, initParams, rhiCreateFlags));
    if (!rhi)
        QSKIP("Failed to create QRhi, skip");

    RenderTargetPtr rt = createRenderTarget(rhi.get());
    QVERIFY(rt);

    std::unique_ptr<QCanvasPainterFactory> factory(new QCanvasPainterFactory);
    QCanvasPainter *painter = factory->create(rhi.get());
    QVERIFY(painter);
    QCanvasRhiPaintDriver *pd = factory->paintDriver();

    const QRectF all(0, 0, RT_WIDTH, RT_HEIGHT);
    const QRectF corner(0, 0, 20, 20);
    // Each sets up the clip and returns whether the center is clipped
    const std::function<bool()> clips[] = {
        // The clip set after save() is removed
        [&] {
            painter->save();
            painter->setClipRect(corner);
            painter->restore();
            return false;
        },
        [&] {
            painter->save();
            painter->rotate(0.1);
            painter->setClipRect(corner);
            painter->restore();
            return false;
        },
        // The clip removed after save() is back
        [&] {
            painter->setClipRect(corner);
            painter->save();
            painter->resetClipping();
            painter->restore();
            return true;
        },
        [&] {
            painter->rotate(0.1);
            painter->setClipRect(corner);
            painter->resetTransform();
            painter->save();
            painter->resetClipping();
            painter->restore();
            return true;
        },
        // The clip changed to the other kind after save() is back
        [&] {
            painter->setClipRect(corner);
            painter->save();
            painter->rotate(0.1);
            painter->setClipRect(all);
            painter->restore();
            return true;
        },
        [&] {
            painter->rotate(0.1);
            painter->setClipRect(corner);
            painter->resetTransform();
            painter->save();
            painter->setClipRect(all);
            painter->restore();
            return true;
        },
    };

    for (const auto &clip : clips) {
        QRhiCommandBuffer *cb;
        rhi->beginOffscreenFrame(&cb);
        pd->resetForNewFrame();
        pd->beginPaint(cb, rt->rt);
        const bool centerClipped = clip();
        painter->setFillStyle(Qt::white);
        painter->fillRect(all);
        pd->endPaint(QCanvasRhiPaintDriver::EndPaintFlag::DoNotRecordRenderPass);
        cb->beginPass(rt->rt, Qt::black, { 1.0f, 0 });
        pd->renderPaint();
        cb->endPass();
        rhi->endOffscreenFrame();
        if (impl == QRhi::Null)
            continue;
        const QImage image = imageFromReadback(rhi.get(), rt->tex);
        QVERIFY(testColor(image, 5, 5, Qt::white));
        QVERIFY(testColor(image, RT_WIDTH / 2, RT_HEIGHT / 2,
                          centerClipped ? Qt::black : Qt::white));
    }
}

void tst_CanvasRhiRendering::textLineBreaks_data()
{
    rhiTestData();
}

// Line breaks in the text start a new line in all wrap modes. The text is laid
// out the same as when it is wrapped by the width at the line break.
void tst_CanvasRhiRendering::textLineBreaks()
{
    QFETCH(QRhi::Implementation, impl);
    QFETCH(QRhiInitParams *, initParams);

    std::unique_ptr<QRhi> rhi(QRhi::create(impl, initParams, rhiCreateFlags));
    if (!rhi)
        QSKIP("Failed to create QRhi, skip");

    RenderTargetPtr rt = createRenderTarget(rhi.get());
    QVERIFY(rt);

    std::unique_ptr<QCanvasPainterFactory> factory(new QCanvasPainterFactory);
    QCanvasPainter *painter = factory->create(rhi.get());
    QVERIFY(painter);
    QCanvasRhiPaintDriver *pd = factory->paintDriver();

    // The painter state is reset for each frame
    QFont font;
    font.setPixelSize(24);
    QRhiCommandBuffer *cb = nullptr;
    auto beginFrame = [&]() {
        rhi->beginOffscreenFrame(&cb);
        pd->resetForNewFrame();
        pd->beginPaint(cb, rt->rt);
        painter->setFont(font);
        painter->setFillStyle(Qt::white);
    };
    auto endFrame = [&]() {
        pd->endPaint(QCanvasRhiPaintDriver::EndPaintFlag::DoNotRecordRenderPass);
        cb->beginPass(rt->rt, Qt::black, { 1.0f, 0 });
        pd->renderPaint();
        cb->endPass();
        rhi->endOffscreenFrame();
        if (impl == QRhi::Null)
            return QImage();
        return imageFromReadback(rhi.get(), rt->tex);
    };

    // Measure in a frame, compare after it
    beginFrame();
    // A width where "Hello" fits but "Hello world" does not
    const qreal helloWidth = painter->textBoundingBox(u"Hello"_s, 0, 0).width();
    const qreal helloWorldWidth = painter->textBoundingBox(u"Hello world"_s, 0, 0).width();
    painter->setTextBaseline(QCanvasPainter::TextBaseline::Top);
    const qreal oneLine = painter->textBoundingBox(u"Hello"_s, 0, 0).height();
    const qreal twoLines = painter->textBoundingBox(u"Hello\nworld"_s, 0, 0).height();
    const qreal emptyLine = painter->textBoundingBox(u"Hello\n\nworld"_s, 0, 0).height();
    const qreal trailing = painter->textBoundingBox(u"Hello\n"_s, 0, 0).height();
    const qreal lone = painter->textBoundingBox(u"Hello\rworld"_s, 0, 0).height();
    endFrame();
    QCOMPARE_GT(helloWorldWidth, helloWidth);
    const qreal width = (helloWidth + helloWorldWidth) / 2;
    QCOMPARE_GT(twoLines, 1.5 * oneLine);
    // Consecutive and trailing line breaks add empty lines. Their height can
    // differ a bit from that of the text when the text uses a fallback font.
    const qreal lineStep = twoLines - oneLine;
    QCOMPARE_LT(qAbs(emptyLine - (twoLines + lineStep)), 0.25 * lineStep);
    QCOMPARE_LT(qAbs(trailing - twoLines), 0.25 * lineStep);
    // A lone '\r' is not a line break
    QCOMPARE(lone, oneLine);

    // The text drawn with each text align and baseline
    const QCanvasPainter::TextAlign aligns[] = { QCanvasPainter::TextAlign::Left,
                                                 QCanvasPainter::TextAlign::Center,
                                                 QCanvasPainter::TextAlign::Right };
    const QCanvasPainter::TextBaseline baselines[] = { QCanvasPainter::TextBaseline::Top,
                                                       QCanvasPainter::TextBaseline::Hanging,
                                                       QCanvasPainter::TextBaseline::Middle,
                                                       QCanvasPainter::TextBaseline::Alphabetic,
                                                       QCanvasPainter::TextBaseline::Bottom };
    auto renderText = [&](QCanvasPainter::WrapMode wrapMode, const QString &text, qreal maxWidth,
                          QList<QRectF> *boundingBoxes) {
        beginFrame();
        painter->setTextWrapMode(wrapMode);
        for (int a = 0; a < 3; ++a) {
            for (int b = 0; b < 5; ++b) {
                painter->setTextAlign(aligns[a]);
                painter->setTextBaseline(baselines[b]);
                const QPointF pos(200 + a * 400, 70 + b * 140);
                painter->fillText(text, pos, maxWidth);
                boundingBoxes->append(painter->textBoundingBox(text, pos, maxWidth));
            }
        }
        return endFrame();
    };

    const struct {
        QCanvasPainter::WrapMode wrapMode;
        QString text;
        qreal maxWidth;
    } variants[] = {
        { QCanvasPainter::WrapMode::NoWrap, u"Hello\nworld"_s, 0 },
        { QCanvasPainter::WrapMode::NoWrap, u"Hello\r\nworld"_s, 0 },
        { QCanvasPainter::WrapMode::NoWrap, u"Hello"_s + QChar(QChar::LineSeparator) + u"world"_s, 0 },
        { QCanvasPainter::WrapMode::WordWrap, u"Hello\nworld"_s, 0 },
        { QCanvasPainter::WrapMode::WordWrap, u"Hello\nworld"_s, 1000 },
        { QCanvasPainter::WrapMode::Wrap, u"Hello\nworld"_s, 1000 },
        { QCanvasPainter::WrapMode::WrapAnywhere, u"Hello\nworld"_s, 1000 },
    };
    QList<QRectF> expectedBoxes;
    renderText(QCanvasPainter::WrapMode::WordWrap, u"Hello world"_s, width, &expectedBoxes);
    QCOMPARE(expectedBoxes.first().height(), twoLines);

    for (const auto &variant : variants) {
        QList<QRectF> boxes;
        const QImage image = renderText(variant.wrapMode, variant.text, variant.maxWidth, &boxes);
        // With center align, aligning a line in the maxWidth may round the
        // position differently by a fraction of a pixel
        QCOMPARE(boxes.size(), expectedBoxes.size());
        for (qsizetype i = 0; i < boxes.size(); ++i) {
            const QRectF &box = boxes.at(i);
            const QRectF &expectedBox = expectedBoxes.at(i);
            QCOMPARE_LT(qAbs(box.x() - expectedBox.x()), 0.02);
            QCOMPARE_LT(qAbs(box.right() - expectedBox.right()), 0.02);
            QCOMPARE(box.y(), expectedBox.y());
            QCOMPARE(box.height(), expectedBox.height());
        }
        if (impl == QRhi::Null)
            continue;
        // Something got drawn in the cell of each align and baseline
        for (const QRectF &box : std::as_const(boxes)) {
            const QRect r = box.toAlignedRect();
            bool found = false;
            for (int y = r.top(); y <= r.bottom() && !found; ++y) {
                for (int x = r.left(); x <= r.right() && !found; ++x)
                    found = qGray(image.pixel(x, y)) > 128;
            }
            QVERIFY(found);
        }
    }
}

void tst_CanvasRhiRendering::pathWindingNotKept_data()
{
    rhiTestData();
}

// The winding set with setPathWinding() is for the subpaths of that path. The
// next path starts with the default winding, also when save() and restore()
// are called around filling the earlier path.
void tst_CanvasRhiRendering::pathWindingNotKept()
{
    QFETCH(QRhi::Implementation, impl);
    QFETCH(QRhiInitParams *, initParams);

    std::unique_ptr<QRhi> rhi(QRhi::create(impl, initParams, rhiCreateFlags));
    if (!rhi)
        QSKIP("Failed to create QRhi, skip");

    RenderTargetPtr rt = createRenderTarget(rhi.get());
    QVERIFY(rt);

    std::unique_ptr<QCanvasPainterFactory> factory(new QCanvasPainterFactory);
    QCanvasPainter *painter = factory->create(rhi.get());
    QVERIFY(painter);
    QCanvasRhiPaintDriver *pd = factory->paintDriver();

    for (bool saveAroundFill : { false, true }) {
        QRhiCommandBuffer *cb;
        rhi->beginOffscreenFrame(&cb);
        pd->resetForNewFrame();
        pd->beginPaint(cb, rt->rt);
        painter->setFillStyle(Qt::white);
        // A path that ends with a hole
        painter->beginPath();
        painter->rect(0, 0, 40, 40);
        painter->setPathWinding(QCanvasPainter::PathWinding::ClockWise);
        painter->rect(10, 10, 20, 20);
        if (saveAroundFill)
            painter->save();
        painter->fill();
        if (saveAroundFill)
            painter->restore();
        // A rect with a hole in the center
        painter->beginPath();
        painter->rect(0, 0, RT_WIDTH, RT_HEIGHT);
        painter->setPathWinding(QCanvasPainter::PathWinding::ClockWise);
        painter->rect(RT_WIDTH / 2 - 50, RT_HEIGHT / 2 - 50, 100, 100);
        painter->fill();
        pd->endPaint(QCanvasRhiPaintDriver::EndPaintFlag::DoNotRecordRenderPass);
        cb->beginPass(rt->rt, Qt::black, { 1.0f, 0 });
        pd->renderPaint();
        cb->endPass();
        rhi->endOffscreenFrame();
        if (impl == QRhi::Null)
            continue;
        const QImage image = imageFromReadback(rhi.get(), rt->tex);
        QVERIFY(testColor(image, RT_WIDTH / 2 - 100, RT_HEIGHT / 2, Qt::white));
        QVERIFY(testColor(image, RT_WIDTH / 2, RT_HEIGHT / 2, Qt::black));
    }
}

void tst_CanvasRhiRendering::clockwiseFillWithoutWindingEnforce_data()
{
    rhiTestData();
}

// Without the winding enforcement the paths keep their direction. A fill that
// goes clockwise must still have its antialiasing fringe outside its edges,
// and a convex one must still be drawn without the stencil, like the same fill
// going counterclockwise. A hole going the other way gets the fringe inside it.
void tst_CanvasRhiRendering::clockwiseFillWithoutWindingEnforce()
{
    QFETCH(QRhi::Implementation, impl);
    QFETCH(QRhiInitParams *, initParams);

    std::unique_ptr<QRhi> rhi(QRhi::create(impl, initParams, rhiCreateFlags));
    if (!rhi)
        QSKIP("Failed to create QRhi, skip");

    RenderTargetPtr rt = createRenderTarget(rhi.get());
    QVERIFY(rt);

    std::unique_ptr<QCanvasPainterFactory> factory(new QCanvasPainterFactory);
    QCanvasPainter *painter = factory->create(rhi.get());
    QVERIFY(painter);
    QCanvasRhiPaintDriver *pd = factory->paintDriver();
    QCPainterEngine *engine = QCanvasPainterPrivate::get(painter)->m_renderer->engine();

    // A rect going counterclockwise on the screen, or clockwise when reversed
    auto addRect = [](QCanvasPath *path, const QRectF &r, bool reversed) {
        QList<QPointF> points { r.topLeft(), r.bottomLeft(), r.bottomRight(), r.topRight() };
        if (reversed)
            std::reverse(points.begin(), points.end());
        path->moveTo(points.at(0));
        for (int i = 1; i < points.size(); ++i)
            path->lineTo(points.at(i));
        path->closePath();
    };
    auto makePath = [&](bool withHole, bool clockwise) {
        QCanvasPath path;
        addRect(&path, QRectF(20.3, 20.3, 120.4, 80.4), clockwise);
        if (withHole)
            addRect(&path, QRectF(60.5, 40.5, 40, 40), !clockwise);
        return path;
    };

    struct Result {
        QImage image;
        int fillTriangles;
    };
    auto render = [&](const QCanvasPath &path, int group) {
        QRhiCommandBuffer *cb;
        rhi->beginOffscreenFrame(&cb);
        pd->resetForNewFrame();
        pd->beginPaint(cb, rt->rt);
        painter->setWindingEnforce(false);
        painter->setFillStyle(Qt::white);
        painter->fill(path, group);
        pd->endPaint(QCanvasRhiPaintDriver::EndPaintFlag::DoNotRecordRenderPass);
        cb->beginPass(rt->rt, Qt::black, { 1.0f, 0 });
        pd->renderPaint();
        cb->endPass();
        rhi->endOffscreenFrame();
        engine->syncDebugCounters();
        return Result { impl != QRhi::Null ? imageFromReadback(rhi.get(), rt->tex) : QImage(),
                        engine->debugCounters().fillTriangleCount };
    };

    for (bool withHole : { false, true }) {
        for (int group : { -1, 0 }) {
            const QCanvasPath ccwPath = makePath(withHole, false);
            const QCanvasPath cwPath = makePath(withHole, true);
            const Result ccw = render(ccwPath, group);
            const Result cw = render(cwPath, group);
            const QString message = QStringLiteral("hole %1 group %2").arg(withHole).arg(group);
            if (impl != QRhi::Null) {
                int different = 0;
                for (int y = 0; y < ccw.image.height(); ++y) {
                    for (int x = 0; x < ccw.image.width(); ++x) {
                        different += qAbs(qGray(cw.image.pixel(x, y))
                                          - qGray(ccw.image.pixel(x, y))) > 8;
                    }
                }
                QVERIFY2(different == 0, qPrintable(message + QStringLiteral(": %1 pixels differ")
                                                              .arg(different)));
                // The edge is antialiased, most of the pixel at 20 is covered
                const int edge = qGray(cw.image.pixel(20, 60));
                QVERIFY2(edge > 64 && edge < 230, qPrintable(message + QStringLiteral(": edge %1")
                                                                          .arg(edge)));
            }
            // Without the stencil the convex fill has fewer triangles
            QVERIFY2(cw.fillTriangles == ccw.fillTriangles, qPrintable(message));
        }
        painter->removePathGroup(0);
    }
}

void tst_CanvasRhiRendering::shapeDirection_data()
{
    rhiTestData();
}

// Like in the HTML canvas, rect(), roundRect(), ellipse() and circle() start
// at the top-left corner or at the angle 0 and go clockwise. Without the
// winding enforcement and with the nonzero fill rule, a subpath going
// counterclockwise inside them is a hole. The antialiasing fringe must still be
// outside the edges of the shape and inside the hole, without a gap.
void tst_CanvasRhiRendering::shapeDirection()
{
    QFETCH(QRhi::Implementation, impl);
    QFETCH(QRhiInitParams *, initParams);

    std::unique_ptr<QRhi> rhi(QRhi::create(impl, initParams, rhiCreateFlags));
    if (!rhi)
        QSKIP("Failed to create QRhi, skip");

    RenderTargetPtr rt = createRenderTarget(rhi.get());
    QVERIFY(rt);

    std::unique_ptr<QCanvasPainterFactory> factory(new QCanvasPainterFactory);
    QCanvasPainter *painter = factory->create(rhi.get());
    QVERIFY(painter);
    QCanvasRhiPaintDriver *pd = factory->paintDriver();

    const qreal cx = RT_WIDTH / 2;
    const qreal cy = RT_HEIGHT / 2;
    // Adds the shape and returns its start point
    const auto addShape = [&](auto *target, int shape) -> QPointF {
        switch (shape) {
        case 0:
            target->rect(cx - 200, cy - 200, 400, 400);
            return { cx - 200, cy - 200 };
        case 1:
            target->roundRect(cx - 200, cy - 200, 400, 400, 40);
            return { cx - 160, cy - 200 };
        case 2:
            target->roundRect(cx - 200, cy - 200, 400, 400, 40, 30, 20, 10);
            return { cx - 160, cy - 200 };
        case 3:
            target->ellipse(cx, cy, 250, 200);
            return { cx + 250, cy };
        default:
            target->circle(cx, cy, 200);
            return { cx + 200, cy };
        }
    };
    // A square going counterclockwise on the screen
    const auto addHole = [&](auto *target) {
        target->moveTo(cx - 50, cy - 50);
        target->lineTo(cx - 50, cy + 50);
        target->lineTo(cx + 50, cy + 50);
        target->lineTo(cx + 50, cy - 50);
        target->closePath();
    };

    for (int shape = 0; shape < 5; ++shape) {
        // Painter path, QCanvasPath, and QCanvasPath in a path group
        for (int mode = 0; mode < 3; ++mode) {
            QRhiCommandBuffer *cb;
            rhi->beginOffscreenFrame(&cb);
            pd->resetForNewFrame();
            pd->beginPaint(cb, rt->rt);
            painter->setWindingEnforce(false);
            painter->setFillStyle(Qt::white);
            if (mode == 0) {
                painter->beginPath();
                addShape(painter, shape);
                addHole(painter);
                painter->fill();
            } else {
                QCanvasPath path;
                const QPointF start = addShape(&path, shape);
                QCOMPARE(path.positionAt(0), start);
                addHole(&path);
                painter->fill(path, mode == 2 ? 0 : -1);
            }
            pd->endPaint(QCanvasRhiPaintDriver::EndPaintFlag::DoNotRecordRenderPass);
            cb->beginPass(rt->rt, Qt::black, { 1.0f, 0 });
            pd->renderPaint();
            cb->endPass();
            rhi->endOffscreenFrame();
            if (impl == QRhi::Null)
                continue;
            const QImage image = imageFromReadback(rhi.get(), rt->tex);
            const QString message = QString("shape %1, mode %2").arg(shape).arg(mode);
            QVERIFY2(testColor(image, cx - 120, cy, Qt::white), qPrintable(message));
            QVERIFY2(testColor(image, cx, cy, Qt::black), qPrintable(message));
            // The left edges of the shape and the hole are on the pixel
            // boundaries. The pixels next to them on the filled side are
            // covered, and those on the other side are not, so that the fringe
            // is not drawn apart from the edge.
            const int left = shape == 3 ? cx - 250 : cx - 200;
            const int hole = int(cx) - 50;
            for (int x : { left - 2, left - 1, left, left + 1,
                           hole - 2, hole - 1, hole, hole + 1 }) {
                const bool filled = (x >= left && x < hole);
                const int gray = qGray(image.pixel(x, cy));
                QVERIFY2(filled ? gray > 200 : gray < 32,
                         qPrintable(message + QString(": x %1 is %2").arg(x).arg(gray)));
            }
        }
    }
}

void tst_CanvasRhiRendering::tessellationLevelLimit_data()
{
    rhiTestData();
}

// A curve that is not flat enough at the deepest level of subdividing it is
// still drawn, with the segments of that level. The triangles are counted, as
// the pixels of such a huge shape were not reliable with all the drivers.
void tst_CanvasRhiRendering::tessellationLevelLimit()
{
    QFETCH(QRhi::Implementation, impl);
    QFETCH(QRhiInitParams *, initParams);

    std::unique_ptr<QRhi> rhi(QRhi::create(impl, initParams, rhiCreateFlags));
    if (!rhi)
        QSKIP("Failed to create QRhi, skip");

    RenderTargetPtr rt = createRenderTarget(rhi.get());
    QVERIFY(rt);

    std::unique_ptr<QCanvasPainterFactory> factory(new QCanvasPainterFactory);
    QCanvasPainter *painter = factory->create(rhi.get());
    QVERIFY(painter);
    QCanvasRhiPaintDriver *pd = factory->paintDriver();
    QCPainterEngine *engine = QCanvasPainterPrivate::get(painter)->m_renderer->engine();

    // A circle so large that its curves need more segments than the deepest
    // level gives
    const float radius = 1.0e7f;
    QCanvasPath path;
    path.circle(RT_WIDTH / 2, RT_HEIGHT / 2 + radius, radius);

    for (int group : { -1, 0 }) {
        QRhiCommandBuffer *cb;
        rhi->beginOffscreenFrame(&cb);
        pd->resetForNewFrame();
        pd->beginPaint(cb, rt->rt);
        painter->setFillStyle(Qt::white);
        painter->fill(path, group);
        pd->endPaint(QCanvasRhiPaintDriver::EndPaintFlag::DoNotRecordRenderPass);
        cb->beginPass(rt->rt, Qt::black, { 1.0f, 0 });
        pd->renderPaint();
        cb->endPass();
        rhi->endOffscreenFrame();
        engine->syncDebugCounters();
        // The 4 curves have the 2048 segments of the deepest level each, which
        // makes thousands of triangles. Without them, there were under 1000.
        const int triangles = engine->debugCounters().fillTriangleCount;
        QVERIFY2(triangles >= 4 * 1024, qPrintable(QString::number(triangles)));
    }
}

void tst_CanvasRhiRendering::zeroSizeCurves_data()
{
    rhiTestData();
}

// A curve of zero size, like those of a circle with the radius 0, ends at its
// start. It is not subdivided, and adds no point, so that it does not make a
// segment of zero length, which would change the joins of a stroke.
void tst_CanvasRhiRendering::zeroSizeCurves()
{
    QFETCH(QRhi::Implementation, impl);
    QFETCH(QRhiInitParams *, initParams);

    std::unique_ptr<QRhi> rhi(QRhi::create(impl, initParams, rhiCreateFlags));
    if (!rhi)
        QSKIP("Failed to create QRhi, skip");

    RenderTargetPtr rt = createRenderTarget(rhi.get());
    QVERIFY(rt);

    std::unique_ptr<QCanvasPainterFactory> factory(new QCanvasPainterFactory);
    QCanvasPainter *painter = factory->create(rhi.get());
    QVERIFY(painter);
    QCanvasRhiPaintDriver *pd = factory->paintDriver();
    QCPainterEngine *engine = QCanvasPainterPrivate::get(painter)->m_renderer->engine();

    // The circle is a point and four curves of zero size
    QCanvasPath circle;
    circle.circle(100, 100, 0);
    QCanvasPath point;
    point.moveTo(100, 100);

    // A corner with a curve of zero size, like that of a rounded rectangle
    // with the radius 0 at the corner
    QCanvasPath cornerWithCurve;
    cornerWithCurve.moveTo(0, 0);
    cornerWithCurve.lineTo(100, 0);
    cornerWithCurve.bezierCurveTo(100, 0, 100, 0, 100, 0);
    cornerWithCurve.lineTo(100, 100);
    QCanvasPath corner;
    corner.moveTo(0, 0);
    corner.lineTo(100, 0);
    corner.lineTo(100, 100);

    auto cachedSize = [&](const QCanvasPath &path, bool stroke) {
        QRhiCommandBuffer *cb;
        rhi->beginOffscreenFrame(&cb);
        pd->resetForNewFrame();
        pd->beginPaint(cb, rt->rt);
        painter->setLineWidth(10);
        painter->setLineJoin(QCanvasPainter::LineJoin::Round);
        if (stroke)
            painter->stroke(path, 0);
        else
            painter->fill(path, 0);
        pd->endPaint(QCanvasRhiPaintDriver::EndPaintFlag::DoNotRecordRenderPass);
        cb->beginPass(rt->rt, Qt::black, { 1.0f, 0 });
        pd->renderPaint();
        cb->endPass();
        rhi->endOffscreenFrame();
        engine->syncDebugCounters();
        const int size = engine->debugCounters().cachedPathVertexDataSize;
        painter->removePathGroup(0);
        return size;
    };

    for (bool stroke : { false, true }) {
        QCOMPARE(cachedSize(circle, stroke), cachedSize(point, stroke));
        QCOMPARE(cachedSize(cornerWithCurve, stroke), cachedSize(corner, stroke));
    }
}

void tst_CanvasRhiRendering::lineDashRender_data()
{
    rhiTestData();
}

void tst_CanvasRhiRendering::lineDashRender()
{
    QFETCH(QRhi::Implementation, impl);
    QFETCH(QRhiInitParams *, initParams);

    std::unique_ptr<QRhi> rhi(QRhi::create(impl, initParams, rhiCreateFlags));
    if (!rhi)
        QSKIP("Failed to create QRhi, skip");

    RenderTargetPtr rt = createRenderTarget(rhi.get());
    QVERIFY(rt);

    std::unique_ptr<QCanvasPainterFactory> factory(new QCanvasPainterFactory);
    QCanvasPainter *painter = factory->create(rhi.get());
    QVERIFY(painter);
    QCanvasRhiPaintDriver *pd = factory->paintDriver();
    QCPainterEngine *engine = QCanvasPainterPrivate::get(painter)->m_renderer->engine();

    auto line = [painter](float y, float x0 = 100, float x1 = 500) {
        painter->beginPath();
        painter->moveTo(x0, y);
        painter->lineTo(x1, y);
        painter->stroke();
    };

    // Like in the HTML canvas, the shapes start at the top-left corner, or at
    // the angle 0, and go clockwise, so only the start has the dash. They are
    // drawn with the painter, or with a QCanvasPath, which has its own code.
    auto drawShapes = [painter](bool withPath) {
        painter->setLineDash({ 50, 1000 });
        QCanvasPath path;
        auto shape = [&](auto addShape) {
            if (withPath) {
                path.clear();
                addShape(path);
                painter->stroke(path);
            } else {
                painter->beginPath();
                addShape(*painter);
                painter->stroke();
            }
        };
        shape([](auto &t) { t.rect(700, 200, 200, 100); });
        shape([](auto &t) { t.circle(1100, 250, 50); });
        shape([](auto &t) { t.roundRect(1000, 40, 200, 100, 20); });
        shape([](auto &t) { t.roundRect(1000, 340, 200, 100, 10, 20, 30, 40); });
        shape([](auto &t) { t.ellipse(1100, 520, 80, 40); });
    };
    auto checkShapes = [](const QImage &image) {
        auto on = [&image](int x, int y) { return qGray(image.pixel(x, y)) > 200; };
        auto off = [&image](int x, int y) { return qGray(image.pixel(x, y)) < 30; };
        // rect(), from the top-left corner to the right
        QVERIFY(on(720, 200));
        QVERIFY(on(745, 200));
        QVERIFY(off(760, 200));
        QVERIFY(off(700, 230));
        QVERIFY(off(800, 300));
        // circle(), from the angle 0 down
        QVERIFY(on(1144, 274));
        QVERIFY(off(1144, 226));
        // roundRect(), from the end of the top-left corner to the right
        QVERIFY(on(1040, 40));
        QVERIFY(on(1065, 40));
        QVERIFY(off(1080, 40));
        QVERIFY(off(1000, 80));
        QVERIFY(on(1030, 340));
        QVERIFY(on(1055, 340));
        QVERIFY(off(1070, 340));
        QVERIFY(off(1000, 400));
        // ellipse(), from the angle 0 down
        QVERIFY(on(1170, 539));
        QVERIFY(off(1170, 501));
        QVERIFY(off(1100, 560));
    };

    QRhiCommandBuffer *cb;
    rhi->beginOffscreenFrame(&cb);
    pd->resetForNewFrame();
    pd->beginPaint(cb, rt->rt);

    // Like in the HTML canvas, invalid patterns and offsets are ignored, odd
    // patterns are repeated, and save(), restore() and reset() include the
    // dash state
    QVERIFY(painter->lineDash().isEmpty());
    QCOMPARE(painter->lineDashOffset(), 0.0);
    painter->setLineDash({ 40, 20 });
    painter->setLineDash({ 10, -5 });
    painter->setLineDash({ 10, qQNaN() });
    painter->setLineDash({ qInf(), 10 });
    QCOMPARE(painter->lineDash(), QList<qreal>({ 40, 20 }));
    painter->setLineDashOffset(7);
    painter->setLineDashOffset(qInf());
    painter->setLineDashOffset(qQNaN());
    QCOMPARE(painter->lineDashOffset(), 7.0);
    painter->save();
    const qreal odd[] = { 5, 10, 15 };
    painter->setLineDash(odd);
    painter->setLineDashOffset(-3);
    QCOMPARE(painter->lineDash(), QList<qreal>({ 5, 10, 15, 5, 10, 15 }));
    QCOMPARE(painter->lineDashOffset(), -3.0);
    painter->restore();
    QCOMPARE(painter->lineDash(), QList<qreal>({ 40, 20 }));
    QCOMPARE(painter->lineDashOffset(), 7.0);
    painter->reset();
    QVERIFY(painter->lineDash().isEmpty());
    QCOMPARE(painter->lineDashOffset(), 0.0);

    painter->setStrokeStyle(Qt::white);
    painter->setLineWidth(10);

    // Dashes and gaps, then shifted by the offset
    painter->setLineDash({ 40, 20 });
    line(40);
    painter->setLineDashOffset(10);
    line(80);
    painter->setLineDashOffset(0);

    // An odd pattern is repeated: 10 on, 20 off, 30 on, 10 off, 20 on, 30 off.
    // Other contiguous containers than QList work too.
    const qreal oddPattern[] = { 10, 20, 30 };
    painter->setLineDash(oddPattern);
    line(120);

    // Zero lengths draw solid, a non-finite offset is ignored
    painter->setLineDash({ 0, 0 });
    line(160);
    painter->setLineDash({ 40, 20 });
    painter->setLineDashOffset(qInf());
    line(200);
    painter->setLineDashOffset(0);

    // Zero-length dashes are dots with round caps and nothing with butt caps
    painter->setLineDash({ 0, 30 });
    painter->setLineCap(QCanvasPainter::LineCap::Round);
    line(240, 100, 400);
    painter->setLineCap(QCanvasPainter::LineCap::Butt);
    line(280, 100, 400);

    // On a closed subpath starting from the top-left corner, the dash crossing
    // the start point is one dash, with a miter join at the corner
    painter->setLineJoin(QCanvasPainter::LineJoin::Miter);
    painter->setLineDash({ 60, 20 });
    painter->setLineDashOffset(10);
    painter->beginPath();
    painter->rect(700, 40, 200, 100);
    painter->stroke();
    painter->setLineDashOffset(0);

    // The dash lengths are scaled like the line width
    painter->save();
    painter->translate(100, 320);
    painter->scale(2, 2);
    painter->setLineWidth(5);
    painter->setLineDash(std::array<qreal, 2>{ 20, 10 });
    line(0, 0, 200);
    painter->restore();

    // A cached path with two offsets in the same pass
    QCanvasPath path;
    path.moveTo(100, 0);
    path.lineTo(500, 0);
    painter->setLineDash(std::vector<qreal>{ 40, 20 });
    painter->translate(0, 380);
    painter->stroke(path, 1);
    painter->setLineDashOffset(30);
    painter->translate(0, 40);
    painter->stroke(path, 1);
    painter->resetTransform();
    painter->setLineDashOffset(0);

    drawShapes(false);
    // An open path that the winding enforcement reverses starts at its first
    // point
    painter->beginPath();
    painter->moveTo(700, 400);
    painter->lineTo(900, 400);
    painter->lineTo(900, 500);
    painter->stroke();

    // With a non-uniform scale, the lengths are measured before the
    // transform, so horizontal dashes are twice as long as vertical ones
    painter->save();
    painter->translate(100, 520);
    painter->scale(2, 1);
    painter->setLineWidth(5);
    painter->setLineDash({ 20, 10 });
    line(0, 0, 150);
    painter->beginPath();
    painter->moveTo(250, 0);
    painter->lineTo(250, 150);
    painter->stroke();
    painter->restore();

    // Like in the HTML canvas, a dash that covers the whole closed subpath is
    // not joined at the start point, but has caps there
    painter->setLineDash({ 10000, 10 });
    painter->beginPath();
    painter->rect(700, 560, 100, 60);
    painter->stroke();

    // A huge offset keeps its precision: 1e9 + 10 is 50 into the pattern
    painter->setLineDash({ 40, 20 });
    painter->setLineDashOffset(1.0e9 + 10);
    line(600, 100, 300);
    painter->setLineDashOffset(0);

    pd->endPaint(QCanvasRhiPaintDriver::EndPaintFlag::DoNotRecordRenderPass);
    cb->beginPass(rt->rt, Qt::black, { 1.0f, 0 });
    pd->renderPaint();
    cb->endPass();
    rhi->endOffscreenFrame();

    if (impl != QRhi::Null) {
        const QImage image = imageFromReadback(rhi.get(), rt->tex);
        auto on = [&image](int x, int y) { return qGray(image.pixel(x, y)) > 200; };
        auto off = [&image](int x, int y) { return qGray(image.pixel(x, y)) < 30; };

        QVERIFY(on(120, 40));
        QVERIFY(off(150, 40));
        QVERIFY(on(180, 40));
        QVERIFY(off(450, 40));

        QVERIFY(on(120, 80));
        QVERIFY(off(140, 80));
        QVERIFY(on(170, 80));

        QVERIFY(on(105, 120));
        QVERIFY(off(120, 120));
        QVERIFY(on(145, 120));
        QVERIFY(off(165, 120));
        QVERIFY(on(180, 120));
        QVERIFY(off(200, 120));

        QVERIFY(on(125, 160));
        QVERIFY(on(150, 160));

        QVERIFY(on(120, 200));
        QVERIFY(off(150, 200));

        QVERIFY(on(130, 240));
        QVERIFY(off(145, 240));
        QVERIFY(on(160, 240));
        QVERIFY(off(130, 280));
        QVERIFY(off(160, 280));

        // The outer corner of the miter join
        QVERIFY(on(696, 36));
        QVERIFY(on(710, 40));
        QVERIFY(on(700, 50));

        QVERIFY(on(120, 320));
        QVERIFY(off(150, 320));
        QVERIFY(on(170, 320));

        QVERIFY(on(120, 380));
        QVERIFY(off(150, 380));
        QVERIFY(off(120, 420));
        QVERIFY(on(150, 420));

        checkShapes(image);
        if (QTest::currentTestFailed())
            return;

        QVERIFY(on(720, 400));
        QVERIFY(off(800, 400));
        QVERIFY(off(900, 480));

        QVERIFY(on(120, 520));
        QVERIFY(off(150, 520));
        QVERIFY(on(170, 520));
        QVERIFY(on(600, 530));
        QVERIFY(off(600, 545));
        QVERIFY(on(600, 555));

        QVERIFY(off(697, 557));
        QVERIFY(on(703, 557));
        QVERIFY(on(697, 563));
        QVERIFY(on(802, 558));

        QVERIFY(off(104, 600));
        QVERIFY(on(115, 600));
        QVERIFY(off(155, 600));
    }

    // A dashed stroke is one draw
    rhi->beginOffscreenFrame(&cb);
    pd->resetForNewFrame();
    pd->beginPaint(cb, rt->rt);
    painter->setStrokeStyle(Qt::white);
    painter->setLineDash({ 10, 10 });
    line(40);
    pd->endPaint(QCanvasRhiPaintDriver::EndPaintFlag::DoNotRecordRenderPass);
    cb->beginPass(rt->rt, Qt::black, { 1.0f, 0 });
    pd->renderPaint();
    cb->endPass();
    rhi->endOffscreenFrame();
    engine->syncDebugCounters();
    QCOMPARE(engine->debugCounters().strokeDrawCallCount, 1);

    // The shapes of QCanvasPath start and go like those of the painter
    rhi->beginOffscreenFrame(&cb);
    pd->resetForNewFrame();
    pd->beginPaint(cb, rt->rt);
    painter->setStrokeStyle(Qt::white);
    painter->setLineWidth(10);
    drawShapes(true);
    pd->endPaint(QCanvasRhiPaintDriver::EndPaintFlag::DoNotRecordRenderPass);
    cb->beginPass(rt->rt, Qt::black, { 1.0f, 0 });
    pd->renderPaint();
    cb->endPass();
    rhi->endOffscreenFrame();
    if (impl != QRhi::Null) {
        checkShapes(imageFromReadback(rhi.get(), rt->tex));
        if (QTest::currentTestFailed())
            return;
    }

    // Without the winding enforcement the paths that go clockwise are reversed
    // for the fill, but the dashes still start and go the same way
    for (bool withPath : { false, true }) {
        rhi->beginOffscreenFrame(&cb);
        pd->resetForNewFrame();
        pd->beginPaint(cb, rt->rt);
        painter->setWindingEnforce(false);
        painter->setStrokeStyle(Qt::white);
        painter->setLineWidth(10);
        drawShapes(withPath);
        painter->beginPath();
        painter->moveTo(700, 400);
        painter->lineTo(900, 400);
        painter->lineTo(900, 500);
        painter->stroke();
        painter->setWindingEnforce(true);
        pd->endPaint(QCanvasRhiPaintDriver::EndPaintFlag::DoNotRecordRenderPass);
        cb->beginPass(rt->rt, Qt::black, { 1.0f, 0 });
        pd->renderPaint();
        cb->endPass();
        rhi->endOffscreenFrame();
        if (impl != QRhi::Null) {
            const QImage image = imageFromReadback(rhi.get(), rt->tex);
            checkShapes(image);
            if (QTest::currentTestFailed())
                return;
            QVERIFY(qGray(image.pixel(720, 400)) > 200);
            QVERIFY(qGray(image.pixel(800, 400)) < 30);
            QVERIFY(qGray(image.pixel(900, 480)) < 30);
        }
    }

    // Animating the offset of a cached path doesn't keep adding cached data,
    // the data of the offsets that the frame doesn't use is removed. Without
    // antialiasing, the data doesn't depend on the scale, which would remove
    // it anyway.
    QCanvasPath cachedPath;
    cachedPath.roundRect(100, 100, 300, 200, 30);
    QList<int> vertexDataSizes;
    for (int frame = 0; frame < 10; ++frame) {
        rhi->beginOffscreenFrame(&cb);
        pd->resetForNewFrame();
        pd->beginPaint(cb, rt->rt);
        painter->setAntialias(0);
        painter->setLineDash({ 20, 10 });
        painter->setLineDashOffset(frame * 3);
        painter->stroke(cachedPath, 2);
        pd->endPaint(QCanvasRhiPaintDriver::EndPaintFlag::DoNotRecordRenderPass);
        cb->beginPass(rt->rt, Qt::black, { 1.0f, 0 });
        pd->renderPaint();
        cb->endPass();
        rhi->endOffscreenFrame();
        engine->syncDebugCounters();
        vertexDataSizes.append(engine->debugCounters().cachedPathVertexDataSize);
    }
    QVERIFY(vertexDataSizes.first() > 0);
    QVERIFY2(vertexDataSizes.last() < 2 * vertexDataSizes.first(),
             qPrintable(QString::number(vertexDataSizes.first()) + QLatin1String(" -> ")
                        + QString::number(vertexDataSizes.last())));
}

void tst_CanvasRhiRendering::cachedPathGroupUploads_data()
{
    rhiTestData();
}

// A path group drawn by many passes of a frame, as with many items sharing a
// painter: a new entry uploads only its own data, without making the buffers
// again, and the draws of the earlier passes keep their data
void tst_CanvasRhiRendering::cachedPathGroupUploads()
{
    QFETCH(QRhi::Implementation, impl);
    QFETCH(QRhiInitParams *, initParams);

    std::unique_ptr<QRhi> rhi(QRhi::create(impl, initParams, rhiCreateFlags));
    if (!rhi)
        QSKIP("Failed to create QRhi, skip");

    constexpr int passCount = 6;
    std::vector<RenderTargetPtr> rts;
    for (int i = 0; i < passCount; ++i) {
        rts.push_back(createRenderTarget(rhi.get()));
        QVERIFY(rts.back());
    }
    std::unique_ptr<QCanvasPainterFactory> factory(new QCanvasPainterFactory);
    QCanvasPainter *painter = factory->create(rhi.get());
    QVERIFY(painter);
    QCanvasRhiPaintDriver *pd = factory->paintDriver();
    QCPainterEngine *engine = QCanvasPainterPrivate::get(painter)->m_renderer->engine();

    // L shapes, not convex, so that the fills use indices. Each of another
    // size, so that a draw using the data of another entry shows.
    auto halfSize = [](int i) { return 12 + 8 * i; };
    QList<QCanvasPath> paths(passCount);
    for (int i = 0; i < passCount; ++i) {
        const float h = halfSize(i);
        paths[i].moveTo(-h, -h);
        paths[i].lineTo(h, -h);
        paths[i].lineTo(h, 0);
        paths[i].lineTo(0, 0);
        paths[i].lineTo(0, h);
        paths[i].lineTo(-h, h);
        paths[i].closePath();
    }
    auto scaleAt = [](int frame, int i) { return i == frame % passCount ? 2 : 1; };

    for (int frame = 0; frame < 8; ++frame) {
        QRhiCommandBuffer *cb;
        rhi->beginOffscreenFrame(&cb);
        pd->resetForNewFrame();
        for (int i = 0; i < passCount; ++i) {
            pd->beginPaint(cb, rts[i]->rt);
            painter->setAntialias(1.0);
            painter->resetTransform();
            painter->translate(200 + 100 * i, 200);
            // One path at a time is drawn at twice the scale, and the one before
            // it back at 1, which makes new data and removes the old scales
            painter->scale(scaleAt(frame, i));
            painter->setFillStyle(Qt::white);
            painter->fill(paths[i], 0);
            painter->setStrokeStyle(Qt::red);
            painter->setLineWidth(4.0);
            painter->stroke(paths[i], 0);
            pd->endPaint();
        }
        rhi->endOffscreenFrame();
        engine->syncDebugCounters();
        const QCDebugCounters &dc(engine->debugCounters());
        const QString message = QStringLiteral("frame %1: uploaded %2 bytes, %3 rebuilds, %4 bytes cached")
                                        .arg(frame).arg(dc.pathGroupUploadSize)
                                        .arg(dc.pathGroupBufferRebuildCount)
                                        .arg(dc.cachedPathVertexDataSize);
        if (frame >= 2) {
            // Only the data of the path at a new scale, not the whole group
            QVERIFY2(dc.pathGroupBufferRebuildCount == 0, qPrintable(message));
            QVERIFY2(dc.pathGroupUploadSize > 0, qPrintable(message));
            QVERIFY2(dc.pathGroupUploadSize < dc.cachedPathVertexDataSize / 2, qPrintable(message));
        }
        if (impl == QRhi::Null)
            continue;
        for (int i = 0; i < passCount; ++i) {
            const QImage image = imageFromReadback(rhi.get(), rts[i]->tex);
            const QString pass = message + QStringLiteral(", pass %1").arg(i);
            const int x = 200 + 100 * i;
            const int y = 200;
            // The left edge, where the size and the scale show
            const int edge = x - halfSize(i) * scaleAt(frame, i);
            QVERIFY2(testColor(image, edge + 8, y - 6, Qt::white), qPrintable(pass));
            QVERIFY2(testColor(image, edge, y - 6, Qt::red), qPrintable(pass));
            QVERIFY2(testColor(image, edge - 8, y - 6, Qt::black), qPrintable(pass));
            // Outside the L, inside its bounds
            const int notch = halfSize(i) * scaleAt(frame, i) / 2;
            QVERIFY2(testColor(image, x + notch, y + notch, Qt::black), qPrintable(pass));
        }
    }
}

#include <tst_qcrhiplumbing.moc>
QTEST_MAIN(tst_CanvasRhiRendering)
