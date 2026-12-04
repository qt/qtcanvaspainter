// Copyright (C) 2025 The Qt Company Ltd.
// Copyright (C) 2013 Mikko Mononen memon@inside.org
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only
// Qt-Security score:significant reason:default


#include "engine/qcpainterengineutils_p.h"
#ifndef QCPAINTER_DISABLE_TEXT_SUPPORT
#include "qcdistancefieldglyphcache_p.h"
#include <private/qrawfont_p.h>
#endif
#include "qcpainterengine_p.h"
#include "qcpainterrhirenderer_p.h"
#include "qcanvaspainter_p.h"
#include "qcanvascustombrush.h"
#include "qcanvascustombrush_p.h"
#include "qcanvasshaderprogram_p.h"
#include "qcanvaspath_p.h"
#include "qcanvasoffscreencanvas_p.h"

#include <math.h>
#include <mutex>
#include <numeric>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <QFile>
#include <QtGui/private/qvectorpath_p.h>
#include <rhi/qrhi.h>

QT_BEGIN_NAMESPACE

using namespace Qt::Literals::StringLiterals;

// TODO: Measure optimal values for these
#ifndef QCPAINTER_INITIAL_TOTAL_CALLS_SIZE
#define QCPAINTER_INITIAL_TOTAL_CALLS_SIZE 128
#endif
#ifndef QCPAINTER_INITIAL_TOTAL_VERTICES_SIZE
#define QCPAINTER_INITIAL_TOTAL_VERTICES_SIZE 16384
#endif
#ifndef QCPAINTER_INITIAL_TOTAL_INDICES_SIZE
#define QCPAINTER_INITIAL_TOTAL_INDICES_SIZE 16384
#endif
#ifndef QCPAINTER_INITIAL_TOTAL_COMMON_UNIFORMS_SIZE
// Note: Not the amount of uniforms, but uniform chars
#define QCPAINTER_INITIAL_TOTAL_COMMON_UNIFORMS_SIZE 16384
#endif
#ifndef QCPAINTER_INITIAL_TOTAL_VERT_UNIFORMS_SIZE
#define QCPAINTER_INITIAL_TOTAL_VERT_UNIFORMS_SIZE 16
#endif
#ifndef QCPAINTER_INITIAL_TOTAL_TEXTURES_SIZE
#define QCPAINTER_INITIAL_TOTAL_TEXTURES_SIZE 16
#endif

// must match vertUBuf in qcpainter.vert and qcCustomVertexV1 in customvert.glsl
constexpr int VERT_UNIFORM_BUFFER_COMMON_REGION_SIZE = 96;

constexpr int FILL_QUAD_VERTEX_COUNT = 4;
// The frames after which unused custom shader programs are released
constexpr quint64 QC_PROGRAM_IDLE_FRAMES = 60;

// Note: Values need to match with the 'type' in shader code.
enum QCRHIShaderType {
    ShaderColor = 0,
    ShaderLinearGradient = 1,
    ShaderTexturedLinearGradient = 2,
    ShaderRadialGradient = 3,
    ShaderTexturedRadialGradient = 4,
    ShaderConicalGradient = 5,
    ShaderTexturedConicalGradient = 6,
    ShaderBoxGradient = 7,
    ShaderTexturedBoxGradient = 8,
    ShaderBoxShadow = 9,
    ShaderImage = 10,
    ShaderStencilFill = 11,
    ShaderGridPattern = 12,
    ShaderRadialGradientExtended = 13,
    ShaderTexturedRadialGradientExtended = 14,
    ShaderColorGlyph = 15,
};

enum QCRHICallType {
    CallFill,
    CallConvexFill,
    CallStroke,
    CallText, // This call and all below do not use paths
    CallStencilClip,
    CallClearStencil,
};

struct QCRHIBlend
{
    bool enable;
    QRhiGraphicsPipeline::BlendFactor srcRGB;
    QRhiGraphicsPipeline::BlendFactor dstRGB;
    QRhiGraphicsPipeline::BlendFactor srcAlpha;
    QRhiGraphicsPipeline::BlendFactor dstAlpha;
};

// Fields with non-zero default values need to be specified, the rest are zeroed
// implicitly (due to value-initialization to {} in allocCall() f.ex.).
struct QCRHICall {
    QCRHICallType type;
    int image;
    int font;
    int indexOffset;
    int indexCount;
    int triangleOffset;
    int triangleCount;
    // The strips of all the paths as one triangle strip, see copyStrips()
    int stripOffset;
    int stripCount;
    int stripTriangleCount; // the real triangles, without the joining degenerate ones
    int commonUniformBufferOffset;
    int vertUniformBufferOffset;
    QCPainterRhiRenderer::RenderFlags renderFlags;
    QRhiScissor scissor;
    QCRHIBlend blendFunc;
    QRhiShaderResourceBindings *srb[2];
    QRhiGraphicsPipeline *ps[4];
    // Custom brush, and the index of its textures and user uniforms in
    // QCRHIContext::customCalls + 1 (0 = none). Those are not stored here, as
    // allocCall() resets the whole call.
    std::shared_ptr<const QCanvasShaderProgram> program;
    int customPlusOne;
    // Uncached strokes using the stroke inputs: their first vertex in
    // QCRHIContext::strokeDistances, see strokeInputBases()
    int distanceOffset;
    quint64 pathGroupEntryId;
    int pathGroup = -1; // non-zero default
    QCanvasPainter::FillRule fillRule;
    quint8 stencilRef;
    uint simplePathFill : 1;
    uint textTriangleOffsetBakedInToIndices : 1;
    // A cached path under a mirroring transform, see QCRHIPipelineState
    uint mirrored : 1;
};

// The data of a call with a custom brush
struct QCRHICustomCall {
    int userUniformBufferOffset = 0;
    int userTextures[QCanvasShaderProgram::MaxUserTextures] = {};
};

struct QCRHIPath {
    int fillOffset;
    int fillCount;
};

struct QCRHIVertUniforms {
    // Total size 256 bytes.
    // This is often the minimum uniform buffer offset alignment.
    float vertMat[12]; // matrices are actually 3 vec4s
    float unused[52];
};

struct QCRHICommonUniforms {
    // Total size 112 + 112 = 224 bytes.
    // Built-in variables size is 112 bytes
    float scissorMat[12]; // matrices are actually 3 vec4s
    float scissorExt[2];
    float scissorScale[2];
    float alphaMult;
    float strokeThr;
    float fontAlphaMin;
    float fontAlphaMax;
    float colorEffects[4];
    int texType;
    int type;
    float globalAlpha;
    // Take this into use when needed
    int unusedInt;
    // Custom input size is 112 bytes.
    float paintMat[12];
    QCColor innerCol;
    QCColor outerCol;
    float extent[2];
    float radius;
    float feather;
    // Take these into use when needed
    float unused2[4];
};

struct QCRHISamplerDesc
{
    QRhiSampler::Filter minFilter;
    QRhiSampler::Filter magFilter;
    QRhiSampler::Filter mipmap;
    QRhiSampler::AddressMode hTiling;
    QRhiSampler::AddressMode vTiling;
    QRhiSampler::AddressMode zTiling;
};

inline bool operator==(const QCRHISamplerDesc &a, const QCRHISamplerDesc &b) noexcept
{
    return a.hTiling == b.hTiling && a.vTiling == b.vTiling && a.zTiling == b.zTiling
           && a.minFilter == b.minFilter && a.magFilter == b.magFilter
           && a.mipmap == b.mipmap;
}

// The x and y axes and the origin of an affine transform
static void transformToAxes(const QTransform &t, float *axes, float *origin) noexcept
{
    axes[0] = t.m11();
    axes[1] = t.m12();
    axes[2] = t.m21();
    axes[3] = t.m22();
    origin[0] = t.dx();
    origin[1] = t.dy();
}

static void transformToMat3x4(const QTransform &t, float* m3) noexcept
{
    m3[0] = t.m11();
    m3[1] = t.m12();
    m3[2] = 0.0f;
    m3[3] = 0.0f;
    m3[4] = t.m21();
    m3[5] = t.m22();
    m3[6] = 0.0f;
    m3[7] = 0.0f;
    m3[8] = t.m31();
    m3[9] = t.m32();
    m3[10] = 1.0f;
    m3[11] = 0.0f;
}

struct QCRHIPipelineState
{
    QCPainterRhiRenderer::RenderFlags renderFlags = {};
    QRhiGraphicsPipeline::Topology topology = QRhiGraphicsPipeline::Triangles;
    QRhiGraphicsPipeline::CullMode cullMode = QRhiGraphicsPipeline::Back;

    bool stencilTestEnable = false;
    bool usesStencilRef = false;
    QRhiGraphicsPipeline::StencilOpState stencilFront;
    QRhiGraphicsPipeline::StencilOpState stencilBack;
    quint32 stencilReadMask = 0xFFFFFFFF;
    quint32 stencilWriteMask = 0xFFFFFFFF;

    QRhiGraphicsPipeline::TargetBlend targetBlend;

    int sampleCount = 1;
    quint32 customProgramId = 0;
    // The vertices of cached paths are transformed in the vertex shader, so a
    // mirroring transform flips the winding of their triangles
    bool mirrored = false;
    // Fills and texts with custom brushes using the stroke inputs read the
    // same zeros for all the vertices
    bool constantStrokeInputs = false;
};

inline bool operator==(const QCRHIPipelineState &a, const QCRHIPipelineState &b) noexcept
{
    return a.renderFlags == b.renderFlags
           && a.topology == b.topology
           && a.cullMode == b.cullMode
           && a.stencilTestEnable == b.stencilTestEnable
           && a.usesStencilRef == b.usesStencilRef
           && a.stencilFront.failOp == b.stencilFront.failOp
           && a.stencilFront.depthFailOp == b.stencilFront.depthFailOp
           && a.stencilFront.passOp == b.stencilFront.passOp
           && a.stencilFront.compareOp == b.stencilFront.compareOp
           && a.stencilBack.failOp == b.stencilBack.failOp
           && a.stencilBack.depthFailOp == b.stencilBack.depthFailOp
           && a.stencilBack.passOp == b.stencilBack.passOp
           && a.stencilBack.compareOp == b.stencilBack.compareOp
           && a.stencilReadMask == b.stencilReadMask
           && a.stencilWriteMask == b.stencilWriteMask
           && a.customProgramId == b.customProgramId
           && a.mirrored == b.mirrored
           && a.constantStrokeInputs == b.constantStrokeInputs
           // NB! not memcmp
           && a.targetBlend.colorWrite == b.targetBlend.colorWrite
           && a.targetBlend.enable == b.targetBlend.enable
           && a.targetBlend.srcColor == b.targetBlend.srcColor
           && a.targetBlend.dstColor == b.targetBlend.dstColor
           && a.targetBlend.opColor == b.targetBlend.opColor
           && a.targetBlend.srcAlpha == b.targetBlend.srcAlpha
           && a.targetBlend.dstAlpha == b.targetBlend.dstAlpha
           && a.targetBlend.opAlpha == b.targetBlend.opAlpha
           && a.sampleCount == b.sampleCount;
}

inline bool operator!=(const QCRHIPipelineState &a, const QCRHIPipelineState &b) noexcept
{
    return !(a == b);
}

inline size_t qHash(const QCRHIPipelineState &s, size_t seed) noexcept
{
    // do not bother with all fields
    return qHash(s.renderFlags, seed)
           ^ qHash(s.sampleCount)
           ^ qHash(s.targetBlend.dstColor)
           ^ qHash(s.cullMode)
           ^ qHashBits(&s.stencilFront, sizeof(QRhiGraphicsPipeline::StencilOpState))
           ^ (s.stencilTestEnable << 3)
           ^ (s.usesStencilRef << 4)
           ^ (s.targetBlend.enable << 5)
           ^ (s.mirrored << 6)
           ^ (s.constantStrokeInputs << 7)
           ^ qHash(s.customProgramId);
}

struct QCRHIPipelineStateKey
{
    QCRHIPipelineState state;
    // QVector is implicitly shared which is exactly what is wanted here (cheap copying)
    QVector<quint32> renderTargetDescription;
    QVector<quint32> srbLayoutDescription;
    struct {
        size_t renderTargetDescriptionHash;
        size_t srbLayoutDescriptionHash;
    } extra;
    static QCRHIPipelineStateKey create(const QCRHIPipelineState &state,
                                         const QRhiRenderPassDescriptor *rpDesc,
                                         const QRhiShaderResourceBindings *srb)
    {
        const QVector<quint32> rtDesc = rpDesc->serializedFormat();
        const QVector<quint32> srbDesc = srb->serializedLayoutDescription();
        return { state, rtDesc, srbDesc, { qHash(rtDesc), qHash(srbDesc) } };
    }
    // Returns a copy of this key with a different pipeline state, assuming
    // rpDesc and srb would be the same as before.
    QCRHIPipelineStateKey withState(const QCRHIPipelineState &newState) const
    {
        return { newState, renderTargetDescription, srbLayoutDescription, extra };
    }
};

inline bool operator==(const QCRHIPipelineStateKey &a, const QCRHIPipelineStateKey &b) noexcept
{
    return a.state == b.state
           && a.renderTargetDescription == b.renderTargetDescription
           && a.srbLayoutDescription == b.srbLayoutDescription;
}

inline bool operator!=(const QCRHIPipelineStateKey &a, const QCRHIPipelineStateKey &b) noexcept
{
    return !(a == b);
}

inline size_t qHash(const QCRHIPipelineStateKey &k, size_t seed) noexcept
{
    return qHash(k.state, seed)
    ^ k.extra.renderTargetDescriptionHash
        ^ k.extra.srbLayoutDescriptionHash;
}

// The uniform buffers are the same for every draw call (the dynamic
// uniform buffers use dynamic offsets), only the QRhiTexture and Sampler
// can be different. The image flags (which defines the QRhiSampler) are
// static once an image id is created, so a simple general + font
// image id pair -> srb mapping is possible.
// Custom brushes add their own uniform block and textures, so those are
// keyed also by the program and the brush texture ids.
struct QCRHISrbKey {
    int passId;
    int imageId;
    int fontId;
    quint32 programId = 0;
    int userTextures[QCanvasShaderProgram::MaxUserTextures] = {};

    bool usesTexture(int id) const noexcept
    {
        if (imageId == id || fontId == id)
            return true;
        for (int t : userTextures) {
            if (t == id)
                return true;
        }
        return false;
    }
};

inline size_t qHash(const QCRHISrbKey &k, size_t seed) noexcept
{
    QtPrivate::QHashCombineWithSeed hash(seed);
    seed = hash(seed, k.passId);
    seed = hash(seed, k.imageId);
    seed = hash(seed, k.fontId);
    // The calls without a custom brush don't pay for its textures
    if (k.programId) {
        seed = hash(seed, k.programId);
        for (int t : k.userTextures)
            seed = hash(seed, t);
    }
    return seed;
}

inline bool operator==(const QCRHISrbKey &lhs, const QCRHISrbKey &rhs) noexcept
{
    return lhs.passId == rhs.passId
           && lhs.imageId == rhs.imageId
           && lhs.fontId == rhs.fontId
           && lhs.programId == rhs.programId
           && (!lhs.programId
               || std::equal(std::begin(lhs.userTextures), std::end(lhs.userTextures),
                             std::begin(rhs.userTextures)));
}

inline bool operator!=(const QCRHISrbKey &lhs, const QCRHISrbKey &rhs) noexcept
{
    return !(lhs == rhs);
}

static QShader getShader(const QString &name)
{
    QFile f(name);
    return f.open(QIODevice::ReadOnly) ? QShader::fromSerialized(f.readAll()) : QShader();
}

struct QCRHIShaders
{
    QCRHIShaders() {
        vs = getShader(QLatin1String(":/qcshaders/qcpainter.vert.qsb"));
        vsCustomMat = getShader(QLatin1String(":/qcshaders/qcpainter_custommat.vert.qsb"));
        fs = getShader(QLatin1String(":/qcshaders/qcpainter.frag.qsb"));
        stencilFs = getShader(QLatin1String(":/qcshaders/qcstencil.frag.qsb"));
        fsTA = getShader(QLatin1String(":/qcshaders/qcpainter_t.frag.qsb"));
        fsSC = getShader(QLatin1String(":/qcshaders/qcpainter_sc.frag.qsb"));
        fsSCT= getShader(QLatin1String(":/qcshaders/qcpainter_sct.frag.qsb"));
        fsAA = getShader(QLatin1String(":/qcshaders/qcpainter_aa.frag.qsb"));
        fsAAT = getShader(QLatin1String(":/qcshaders/qcpainter_aat.frag.qsb"));
        fsAASS = getShader(QLatin1String(":/qcshaders/qcpainter_aa_ss.frag.qsb"));
        fsAASST = getShader(QLatin1String(":/qcshaders/qcpainter_aa_sst.frag.qsb"));
        fsAASC = getShader(QLatin1String(":/qcshaders/qcpainter_aa_sc.frag.qsb"));
        fsAASCT = getShader(QLatin1String(":/qcshaders/qcpainter_aa_sct.frag.qsb"));
        fsAASSSC = getShader(QLatin1String(":/qcshaders/qcpainter_aa_ss_sc.frag.qsb"));
        fsAASSSCT = getShader(QLatin1String(":/qcshaders/qcpainter_aa_ss_sct.frag.qsb"));

        if (!vs.isValid() || !vsCustomMat.isValid() ||
            !fsTA.isValid()  || !fs.isValid() || !fsAA.isValid() || !fsAAT.isValid() || !fsSC.isValid() ||
            !fsSCT.isValid() || !fsAASS.isValid() || !fsAASST.isValid() || !fsAASC.isValid() || !fsAASCT.isValid() ||
            !fsAASSSC.isValid() || !fsAASSSCT.isValid() || !stencilFs.isValid()) {
            qFatal("Failed to load shaders!");
        }

        vertexInputLayout.setBindings({
            { 4 * sizeof(float) }
        });
        vertexInputLayout.setAttributes({
            { 0, 0, QRhiVertexInputAttribute::Float2, 0 },
            { 0, 1, QRhiVertexInputAttribute::Float2, 2 * sizeof(float) }
        });

        // The stroke distances and frames of custom brushes, see QCStrokeFrame
        strokeDistanceInputLayout.setBindings({
            { 4 * sizeof(float) },
            { sizeof(QCStrokeFrame) }
        });
        strokeDistanceInputLayout.setAttributes({
            { 0, 0, QRhiVertexInputAttribute::Float2, 0 },
            { 0, 1, QRhiVertexInputAttribute::Float2, 2 * sizeof(float) },
            { 1, 2, QRhiVertexInputAttribute::Float2, offsetof(QCStrokeFrame, distance) },
            { 1, 3, QRhiVertexInputAttribute::Float3, offsetof(QCStrokeFrame, tx) }
        });
        constantStrokeInputLayout = strokeDistanceInputLayout;
        constantStrokeInputLayout.setBindings({
            { 4 * sizeof(float) },
            { sizeof(QCStrokeFrame), QRhiVertexInputBinding::PerInstance }
        });
    }

    QShader vs;
    QShader vsCustomMat;
    // The vertex shaders of custom brushes without one, forwarding the
    // clipping position and optionally the stroke distance and frame to the
    // custom fragment shaders. Loaded when first needed, as most applications
    // don't need them.
    const QShader &customBrushVs(bool strokeDistance, bool customMatrix)
    {
        std::call_once(customBrushOnce, [this] {
            vsCustomBrush[0][0] = getShader(QLatin1String(":/qcshaders/qcpainter_custombrush.vert.qsb"));
            vsCustomBrush[0][1] = getShader(QLatin1String(":/qcshaders/qcpainter_custombrush_custommat.vert.qsb"));
            vsCustomBrush[1][0] = getShader(QLatin1String(":/qcshaders/qcpainter_strokedist.vert.qsb"));
            vsCustomBrush[1][1] = getShader(QLatin1String(":/qcshaders/qcpainter_strokedist_custommat.vert.qsb"));
            for (const auto &variants : vsCustomBrush) {
                for (const QShader &shader : variants) {
                    if (!shader.isValid())
                        qFatal("Failed to load shaders!");
                }
            }
        });
        return vsCustomBrush[strokeDistance][customMatrix];
    }
    std::once_flag customBrushOnce;
    QShader vsCustomBrush[2][2]; // [stroke distance][custom matrix]
    QShader fs;
    QShader stencilFs; // The stencil-only passes of custom brushes
    QShader fsTA; // For APIs where the text glyph texture is generated using single Alpha insteand of single red
    QShader fsAA; // EDGE_AA enabled
    QShader fsAAT; // EDGE_AA with R8 text enabled
    QShader fsSC; // SCISSORING enabled
    QShader fsSCT; // SCISSORING with R8 enabled
    QShader fsAASS; // EDGE_AA and STENCIL_STROKES enabled
    QShader fsAASST; // EDGE_AA, STENCIL_STROKES and R8 text enabled
    QShader fsAASC; // EDGE_AA and SCISSORING enabled
    QShader fsAASCT; // EDGE_AA, SCISSORING and R8 text enabled
    QShader fsAASSSC; // EDGE_AA, STENCIL_STROKES and SCISSORING enabled
    QShader fsAASSSCT; // EDGE_AA, STENCIL_STROKES,SCISSORING and R8 text enabled
    QRhiVertexInputLayout vertexInputLayout;
    QRhiVertexInputLayout strokeDistanceInputLayout;
    QRhiVertexInputLayout constantStrokeInputLayout; // the stroke inputs of one instance
};

Q_GLOBAL_STATIC(QCRHIShaders, QCPAINTER_RHI_SHADERS)

// The version of the path that the cached data of a fill or a stroke is made
// from. A path is cached for each set of properties, and changing the path
// updates only the data of the properties that it is drawn with, so the data of
// the other properties is up to date only when its version is the current one.
struct QCRhiCachedPathVersion
{
    int pathIterations = -1;
    qsizetype commandsCount = 0;

    static QCRhiCachedPathVersion of(const QCanvasPathPrivate *pathd) noexcept
    {
        return { pathd->pathIterations, pathd->commandsCount };
    }
    friend bool operator==(const QCRhiCachedPathVersion &a, const QCRhiCachedPathVersion &b) noexcept
    {
        return a.pathIterations == b.pathIterations && a.commandsCount == b.commandsCount;
    }
};

struct QCRhiCachedPathFillData
{
    QCRhiCachedPathVersion version;
    QVector<QCVertex> verts; // might also contain stroke vertices
    QVector<QCRHIPath> paths;
    int stripOffset = 0; // the antialiasing strips of the paths
    int stripCount = 0;
    int stripTriangleCount = 0;
    quint64 lastUsedFrame = 0; // see QCRHIContext::frameCount
    QRectF bounds; // for custom brushes
    quint64 entryId = 0; // in QCRhiCachedPathGroup::fillEntries
    int indexCount = 0;
    bool isConvex = false;
};

struct QCRhiCachedPathStrokeData
{
    QCRhiCachedPathVersion version;
    QVector<QCVertex> verts;
    int subpathCount = 0;
    QVector<QCStrokeFrame> distances; // indexed like verts, empty when not needed
    QCStrokeData strokeData = QCStrokeData::None; // what distances contains
    int stripCount = 0; // the strips of the paths, at the start of verts
    int stripTriangleCount = 0;
    quint64 lastUsedFrame = 0; // see QCRHIContext::frameCount
    QRectF bounds; // for custom brushes
    quint64 entryId = 0; // in QCRhiCachedPathGroup::strokeEntries
};

struct QCRhiCachedPath
{
    QHash<QCCachedPathFillProperties, QCRhiCachedPathFillData> fill;
    QHash<QCCachedPathStrokeProperties, QCRhiCachedPathStrokeData> stroke;
};

// The space of a buffer of a path group. The data of an entry keeps its place
// until the entry is removed, so that a new entry uploads only its own data,
// and the draws recorded in the earlier passes of the frame stay valid. The
// offsets and sizes are in elements of the buffer.
struct QCRhiGroupBuffer
{
    struct Range {
        quint32 offset;
        quint32 size;
    };
    QRhiBuffer *buf = nullptr;
    quint32 capacity = 0;
    quint32 top = 0; // the end of the used space
    QList<Range> free; // below top, sorted, not adjacent to each other

    // Returns the offset of the space for size elements, or -1 when it doesn't fit
    qint64 alloc(quint32 size)
    {
        if (size == 0)
            return 0;
        for (qsizetype i = 0; i < free.size(); ++i) {
            Range &r = free[i];
            if (r.size >= size) {
                const quint32 offset = r.offset;
                r.offset += size;
                r.size -= size;
                if (r.size == 0)
                    free.removeAt(i);
                return offset;
            }
        }
        if (capacity - top < size)
            return -1;
        top += size;
        return top - size;
    }

    void release(quint32 offset, quint32 size)
    {
        if (size == 0)
            return;
        auto it = std::lower_bound(free.begin(), free.end(), offset,
                                   [](const Range &r, quint32 o) { return r.offset < o; });
        qsizetype i = it - free.begin();
        free.insert(i, { offset, size });
        if (i + 1 < free.size() && free[i].offset + free[i].size == free[i + 1].offset) {
            free[i].size += free[i + 1].size;
            free.removeAt(i + 1);
        }
        if (i > 0 && free[i - 1].offset + free[i - 1].size == free[i].offset) {
            free[i - 1].size += free[i].size;
            free.removeAt(i);
            --i;
        }
        if (free[i].offset + free[i].size == top) {
            top = free[i].offset;
            free.removeAt(i);
        }
    }

    // Takes the empty newBuf in place of buf. The old buffer is released at
    // the end of the frame, as the earlier passes of the frame may draw from it.
    void replace(QRhiBuffer *newBuf, quint32 newCapacity)
    {
        if (buf)
            buf->deleteLater();
        buf = newBuf;
        capacity = newCapacity;
        top = 0;
        free.clear();
    }
};

// The data of a cached fill in the buffers. The vectors share the data of
// QCRhiCachedPathFillData, and keep it when the entry is replaced or removed,
// until the data is no longer drawn.
struct QCRhiGroupFillEntry
{
    QVector<QCVertex> verts;
    QVector<QCRHIPath> paths; // for the indices
    quint32 indexCount = 0;
    qint64 vertexOffset = -1; // -1 until placed in the buffers
    qint64 indexOffset = -1;
    quint64 removedFrame = 0; // 0 while in use
};

struct QCRhiGroupStrokeEntry
{
    QVector<QCVertex> verts;
    QVector<QCStrokeFrame> distances;
    qint64 vertexOffset = -1;
    qint64 distanceOffset = -1; // placed only while the group has a distance buffer
    quint64 removedFrame = 0;
};

struct QCRhiCachedPathGroup
{
    QHash<uint, QCRhiCachedPath> cachedPaths;
    qsizetype totalSubpathCount = 0;
    qsizetype cachedVertexDataBytes = 0;

    QHash<quint64, QCRhiGroupFillEntry> fillEntries;
    QHash<quint64, QCRhiGroupStrokeEntry> strokeEntries;
    QList<quint64> pendingFills; // not placed yet
    QList<quint64> pendingStrokes;
    QList<quint64> removedFills; // see reclaim()
    QList<quint64> removedStrokes;
    QCRhiGroupBuffer fillVertices;
    QCRhiGroupBuffer fillIndices;
    QCRhiGroupBuffer strokeVertices;
    // Created when a custom brush using the stroke distance draws the group.
    // Holds only the entries with distances.
    QCRhiGroupBuffer strokeDistances;
    bool usesStrokeDistances = false; // in the current frame
    quint64 idGen = 1; // 0 is no entry

    quint64 addFill(const QCRhiCachedPathFillData &d)
    {
        const quint64 id = idGen++;
        fillEntries.insert(id, { d.verts, d.paths, quint32(d.indexCount) });
        pendingFills.append(id);
        return id;
    }
    quint64 addStroke(const QCRhiCachedPathStrokeData &d)
    {
        const quint64 id = idGen++;
        strokeEntries.insert(id, { d.verts, d.distances });
        pendingStrokes.append(id);
        return id;
    }
    // The data stays in the buffers until reclaim(), as the earlier draws of
    // the frame may use it
    void remove(const QCRhiCachedPathFillData &d, quint64 frame)
    {
        auto it = fillEntries.find(d.entryId);
        if (it != fillEntries.end() && !it->removedFrame) {
            it->removedFrame = frame;
            removedFills.append(d.entryId);
        }
    }
    void remove(const QCRhiCachedPathStrokeData &d, quint64 frame)
    {
        auto it = strokeEntries.find(d.entryId);
        if (it != strokeEntries.end() && !it->removedFrame) {
            it->removedFrame = frame;
            removedStrokes.append(d.entryId);
        }
    }
    // Frees the space of the entries removed before frame lastFrameToKeep.
    // The lists are in the order of removal, so only their start is checked.
    void reclaim(quint64 lastFrameToKeep)
    {
        qsizetype n = 0;
        for (; n < removedFills.size(); ++n) {
            auto it = fillEntries.find(removedFills.at(n));
            if (it->removedFrame >= lastFrameToKeep)
                break;
            if (it->vertexOffset >= 0) {
                fillVertices.release(it->vertexOffset, it->verts.size());
                fillIndices.release(it->indexOffset, it->indexCount);
            }
            fillEntries.erase(it);
        }
        removedFills.remove(0, n);
        n = 0;
        for (; n < removedStrokes.size(); ++n) {
            auto it = strokeEntries.find(removedStrokes.at(n));
            if (it->removedFrame >= lastFrameToKeep)
                break;
            if (it->vertexOffset >= 0)
                strokeVertices.release(it->vertexOffset, it->verts.size());
            if (it->distanceOffset >= 0)
                strokeDistances.release(it->distanceOffset, it->distances.size());
            strokeEntries.erase(it);
        }
        removedStrokes.remove(0, n);
    }
    // Frees the space given to the pending entries, when making a buffer failed
    void unplacePending()
    {
        for (quint64 id : std::as_const(pendingFills)) {
            auto it = fillEntries.find(id);
            if (it != fillEntries.end() && it->vertexOffset >= 0) {
                fillVertices.release(it->vertexOffset, it->verts.size());
                fillIndices.release(it->indexOffset, it->indexCount);
                it->vertexOffset = -1;
                it->indexOffset = -1;
            }
        }
        for (quint64 id : std::as_const(pendingStrokes)) {
            auto it = strokeEntries.find(id);
            if (it == strokeEntries.end())
                continue;
            if (it->vertexOffset >= 0)
                strokeVertices.release(it->vertexOffset, it->verts.size());
            if (it->distanceOffset >= 0)
                strokeDistances.release(it->distanceOffset, it->distances.size());
            it->vertexOffset = -1;
            it->distanceOffset = -1;
        }
    }
};

// Whether the cached data is for the current scale or dash offset only
static bool isTransient(const QCCachedPathFillProperties &props)
{
    return props.scale != 0.0f;
}

static bool isTransient(const QCCachedPathStrokeProperties &props)
{
    return props.scale != 0.0f || !props.lineDash.isEmpty();
}

// The antialiasing that the user set, as the width depends on the device
// pixel ratio
template <typename Properties>
static float userAntialias(const Properties &p)
{
    return p.antialias * p.devicePixelRatio;
}

// Whether the properties differ at most in the scale and the device pixel
// ratio, so that the data of one replaces the data of the other
static bool isSameStyle(const QCCachedPathFillProperties &a, const QCCachedPathFillProperties &b)
{
    return qFuzzyCompare(userAntialias(a), userAntialias(b))
           && a.renderHints == b.renderHints
           && a.evenOdd == b.evenOdd;
}

// Whether the properties differ at most in the scale, the device pixel ratio,
// and the dash pattern and offset, so that the data of one replaces the data
// of the other. A dashed and a solid stroke are different styles.
static bool isSameStyle(const QCCachedPathStrokeProperties &a, const QCCachedPathStrokeProperties &b)
{
    return qFuzzyCompare(userAntialias(a), userAntialias(b))
           && qFuzzyCompare(a.strokeWidth, b.strokeWidth)
           && a.lineCap == b.lineCap
           && a.lineJoin == b.lineJoin
           && a.renderHints == b.renderHints
           && a.lineDash.isEmpty() == b.lineDash.isEmpty();
}

static qsizetype cachedDataBytes(const QCRhiCachedPathFillData &d)
{
    return d.verts.size() * sizeof(QCVertex);
}

static qsizetype cachedDataBytes(const QCRhiCachedPathStrokeData &d)
{
    return d.verts.size() * sizeof(QCVertex) + d.distances.size() * sizeof(QCStrokeFrame);
}

// The data of a scale dependent fill or stroke is cached for each scale, and
// that of a dashed stroke for each dash pattern and offset. Zooming or
// animating the dash offset would keep adding data, so this removes the data
// of the other scales and dashes of the same style as props that this frame
// doesn't use. The data of the other styles is kept, so that alternating
// between them, for example between two stroke widths, doesn't make the data
// again every time. The data that the earlier passes of the frame use is kept
// too, so that drawing the path at different scales in the same frame, for
// example into an offscreen canvas and with a shared painter, doesn't make the
// data again at every pass.
template <typename Properties, typename Data, typename SubpathCount>
static void removeUnusedTransientData(QHash<Properties, Data> *cache, const Properties &props,
                                      quint64 frame, QCRhiCachedPathGroup *cpg,
                                      SubpathCount subpathCount)
{
    for (auto it = cache->begin(); it != cache->end();) {
        if (isTransient(it.key()) && it->lastUsedFrame != frame && isSameStyle(it.key(), props)) {
            cpg->cachedVertexDataBytes -= cachedDataBytes(*it);
            cpg->totalSubpathCount -= subpathCount(*it);
            cpg->remove(*it, frame);
            it = cache->erase(it);
        } else {
            ++it;
        }
    }
}

struct QCRHIContext
{
    // Counts the frames, for knowing which cached data the frame uses
    quint64 frameCount = 0;
    QRhi *rhi = nullptr;
    QRhiCommandBuffer *cb = nullptr;
    QRhiRenderTarget *rt = nullptr;
    float dpr = 1.0f;

    float viewRect[4] = {};
    int oneCommonUniformBufferSize = 0;
    int oneCustomCommonUniformBufferSize = 0;
    int oneVertUniformBufferSize = 0;
    int vertUniformBufferCommonRegionAlignedSize = 0;
    QCPainterRhiRenderer::RenderFlags flags = QCPainterRhiRenderer::Antialiasing |
            QCPainterRhiRenderer::WindingEnforce;

    // Per frame buffers
    QVector<QCRHICall> calls;
    QVector<QCVertex> verts;
    // Stroke distances indexed like verts, only for the calls that use them
    QVector<QCStrokeFrame> strokeDistances;
    int strokeDistancesCount = 0; // used of strokeDistances
    // Zeros for the fills and texts drawn with brushes using the stroke distance
    QRhiBuffer *zeroDistanceBuffer = nullptr;
    QVector<uint32_t> indices;

    // Note: This is uchar as it can contain both
    // QCRHICommonUniforms and QCanvasCustomBrushPrivate::CommonUniforms.
    QVector<uchar> commonUniforms;
    QVector<QCRHIVertUniforms> vertUniforms;
    QVector<QCRHITexture> textures;
    int callsCount = 0;
    int vertsCount = 0;
    int indicesCount = 0;
    int commonUniformsCount = 0;
    int vertUniformsCount = 0;
    int texturesCount = 0;

    int textureId = 0;
    int dummyTex = 0;

    QVector<std::pair<QCRHISamplerDesc, QRhiSampler*>> samplers;
    QHash<QCRHIPipelineStateKey, QRhiGraphicsPipeline *> pipelines;

    int passId = 0;
    struct PerPassData {
        QRhiBuffer *vertexBuffer = nullptr;
        QRhiBuffer *indexBuffer = nullptr;
        QRhiBuffer *uniformBuffer = nullptr;
        QRhiBuffer *strokeDistanceBuffer = nullptr;
    };
    QHash<int, PerPassData> perPassData;
    PerPassData *currentPerPassData() { return &perPassData[passId]; }

    QHash<int, QCRhiCachedPathGroup> cachedPathGroups;

#ifndef QCPAINTER_DISABLE_TEXT_SUPPORT
    QCDistanceFieldGlyphCache *fontCache;
#endif
    QRhiResourceUpdateBatch *resourceUpdates = nullptr;
    QHash<QCRHISrbKey, QRhiShaderResourceBindings *> srbs;
    // The custom shader programs in use, by id, see releaseIdlePrograms()
    struct CustomProgram {
        std::shared_ptr<const QCanvasShaderProgram> program;
        quint64 lastUsedFrame = 0;
    };
    QHash<quint32, CustomProgram> customPrograms;

    // Timestamp of the frame being prepared, for custom brush animations.
    qint64 frameTimeNs = 0;

    // Text
    uint32_t textVertexOffset = 0;
    uint32_t textIndexOffset = 0;
    bool stencilRefSet = false;
    QVector<QCRHICustomCall> customCalls; // see QCRHICall::customPlusOne
};

QRhiGraphicsPipeline *QCPainterRhiRenderer::pipeline(const QCRHIPipelineStateKey &key,
                                                     QRhiRenderPassDescriptor *rpDesc,
                                                     QRhiShaderResourceBindings *srb,
                                                     const QCanvasShaderProgram *program)
{
    // Return pipeline if it already exists.
    auto it = rhiCtx->pipelines.constFind(key);
    if (it != rhiCtx->pipelines.constEnd())
        return it.value();

    QRhiGraphicsPipeline *ps = rhiCtx->rhi->newGraphicsPipeline();

    QCRHIShaders *shaders = QCPAINTER_RHI_SHADERS();

    const bool isTextRed = rhiCtx->rhi->isFeatureSupported(QRhi::RedOrAlpha8IsRed);
    QShader const *fs = nullptr;
    QShader const *vs = nullptr;

    Q_ASSERT(!key.state.customProgramId || (program && program->id() == key.state.customProgramId));
    const bool usesStrokeDistance = program && program->usesStrokeDistance();
    if (program && program->vertexShader().isValid()) {
        vs = &program->vertexShader();
    } else if (program) {
        vs = &shaders->customBrushVs(usesStrokeDistance,
                                     key.state.renderFlags & RenderFlag::CustomMatrix);
    } else {
        if (key.state.renderFlags & RenderFlag::CustomMatrix)
            vs = &shaders->vsCustomMat;
        else
            vs = &shaders->vs;
    }

    // The stencil-only passes of custom brushes use a shader that discards
    // nothing, so that they mark and clear all the pixels of the shape
    const bool writesColor = key.state.targetBlend.colorWrite != QRhiGraphicsPipeline::ColorMask();
    if (program && !writesColor) {
        fs = &shaders->stencilFs;
    } else if (program && program->fragmentShader().isValid()) {
        // Use custom brush shader
        fs = &program->fragmentShader();
    } else {
        // Use standard shaders, choose the correct one
        if (key.state.renderFlags & RenderFlag::Antialiasing) {
            if (key.state.renderFlags & RenderFlag::StencilStrokes) {
                if (key.state.renderFlags & RenderFlag::TransformedClipping)
                    fs = isTextRed ? &shaders->fsAASSSC : &shaders->fsAASSSCT;
                else
                    fs = isTextRed ? &shaders->fsAASS : &shaders->fsAASST;
            } else {
                if (key.state.renderFlags & RenderFlag::TransformedClipping)
                    fs = isTextRed ? &shaders->fsAASC : &shaders->fsAASCT;
                else
                    fs = isTextRed ? &shaders->fsAA : &shaders->fsAAT;
            }
        } else {
            if (key.state.renderFlags & RenderFlag::TransformedClipping) {
                fs = isTextRed ? &shaders->fsSC : &shaders->fsSCT;
            } else {
                fs = isTextRed ? &shaders->fs : &shaders->fsTA;
            }
        }
    }
    ps->setShaderStages({
        { QRhiShaderStage::Vertex, *vs },
        { QRhiShaderStage::Fragment, *fs }
    });
    if (!usesStrokeDistance)
        ps->setVertexInputLayout(shaders->vertexInputLayout);
    else if (key.state.constantStrokeInputs)
        ps->setVertexInputLayout(shaders->constantStrokeInputLayout);
    else
        ps->setVertexInputLayout(shaders->strokeDistanceInputLayout);
    ps->setShaderResourceBindings(srb);
    ps->setRenderPassDescriptor(rpDesc);

    QRhiGraphicsPipeline::Flags flags;
    if (key.state.usesStencilRef)
        flags |= QRhiGraphicsPipeline::UsesStencilRef;
    if (key.state.renderFlags & RenderFlag::SimpleClipping)
        flags |= QRhiGraphicsPipeline::UsesScissor;
    ps->setFlags(flags);

    ps->setTopology(key.state.topology);
    // A custom vertex shader can mirror the shape, which flips the winding of
    // all its triangles. They would all be culled as back faces.
    const bool customVertex = program && program->vertexShader().isValid();
    ps->setCullMode(customVertex ? QRhiGraphicsPipeline::None : key.state.cullMode);
    ps->setFrontFace(key.state.mirrored ? QRhiGraphicsPipeline::CW : QRhiGraphicsPipeline::CCW);

    ps->setTargetBlends({ key.state.targetBlend });

    ps->setSampleCount(key.state.sampleCount);

    // Depth test and write are generally OFF, but test can be requested with a flag.
    //
    // We do require a depth-stencil buffer though, due to relying on stencil,
    // but the depth part of the buffer is not written by QCanvasPainter. If this
    // would be needed for some feature in the future, note that enabling depth
    // buffer usage is not trivial, since it can cause various conflicts in
    // applications integrating QCanvasPainter rendering in 3D scenes, if they also
    // use the depth buffer while rendering the 2D drawing inline, targeting the
    // same main color and depth-stencil buffers the 3D rendering also targets.
    ps->setDepthTest(key.state.renderFlags & RenderFlag::DepthTest);
    ps->setDepthWrite(false);

    ps->setStencilTest(key.state.stencilTestEnable);
    ps->setStencilFront(key.state.stencilFront);
    ps->setStencilBack(key.state.stencilBack);
    ps->setStencilReadMask(key.state.stencilReadMask);
    ps->setStencilWriteMask(key.state.stencilWriteMask);

    if (!ps->create()) {
        qWarning("Failed to build graphics pipeline state");
        delete ps;
        return nullptr;
    }

    rhiCtx->pipelines.insert(key, ps);
    return ps;
}

QRhiSampler *QCPainterRhiRenderer::sampler(const QCRHISamplerDesc &samplerDescription)
{
    auto compareSampler = [samplerDescription](const std::pair<QCRHISamplerDesc, QRhiSampler*> &info) {
        return info.first == samplerDescription;
    };
    const auto found = std::find_if(rhiCtx->samplers.cbegin(), rhiCtx->samplers.cend(), compareSampler);
    if (found != rhiCtx->samplers.cend())
        return found->second;

    QRhiSampler *newSampler = rhiCtx->rhi->newSampler(samplerDescription.magFilter,
                                                      samplerDescription.minFilter,
                                                      samplerDescription.mipmap,
                                                      samplerDescription.hTiling,
                                                      samplerDescription.vTiling,
                                                      samplerDescription.zTiling);
    if (!newSampler->create()) {
        qWarning("Failed to build image sampler");
        delete newSampler;
        return nullptr;
    }
    rhiCtx->samplers << std::make_pair(samplerDescription, newSampler);
    return newSampler;
}

static bool ensureBufferCapacity(QRhiBuffer **buf, quint32 size, float overAllocateMultiplier = 1.0f)
{
    if ((*buf)->size() < size) {
        quint32 newSize = size * overAllocateMultiplier;
        (*buf)->setSize(newSize);
        if (!(*buf)->create()) {
            qWarning("Failed to recreate buffer with size %u", newSize);
            return false;
        }
    }
    return true;
}

QRhiResourceUpdateBatch *QCPainterRhiRenderer::resourceUpdateBatch()
{
    if (!rhiCtx->resourceUpdates)
        rhiCtx->resourceUpdates = rhiCtx->rhi->nextResourceUpdateBatch();
    return rhiCtx->resourceUpdates;
}

void QCPainterRhiRenderer::commitResourceUpdates()
{
    if (rhiCtx->resourceUpdates) {
        rhiCtx->cb->resourceUpdate(rhiCtx->resourceUpdates);
        rhiCtx->resourceUpdates = nullptr;
    }
}

QCRHITexture *QCPainterRhiRenderer::findTexture(QRhiTexture *texture) const
{
    for (int i = 0; i < rhiCtx->texturesCount; i++) {
        auto *tex = &rhiCtx->textures[i];
        if (tex->tex == texture)
            return tex;
    }
    return nullptr;
}

QCRHITexture *QCPainterRhiRenderer::findTexture(int id) const
{
    for (int i = 0; i < rhiCtx->texturesCount; i++) {
        auto *tex = &rhiCtx->textures[i];
        if (tex->id == id)
            return tex;

    }
    return nullptr;
}

static QCRHISamplerDesc samplerDescForTexture(const QCRHITexture *tex)
{
    QCRHISamplerDesc desc;
    desc.minFilter = (tex->flags & QCanvasPainter::ImageFlag::Nearest) ? QRhiSampler::Nearest : QRhiSampler::Linear;
    desc.magFilter = (tex->flags & QCanvasPainter::ImageFlag::Nearest) ? QRhiSampler::Nearest : QRhiSampler::Linear;
    desc.mipmap = (tex->flags & QCanvasPainter::ImageFlag::GenerateMipmaps) ?
                      ((tex->flags & QCanvasPainter::ImageFlag::Nearest) ? QRhiSampler::Nearest : QRhiSampler::Linear) :
                      QRhiSampler::None;
    desc.hTiling = (tex->flags & QCanvasPainter::ImageFlag::RepeatX) ? QRhiSampler::Repeat : QRhiSampler::ClampToEdge;
    desc.vTiling = (tex->flags & QCanvasPainter::ImageFlag::RepeatY) ? QRhiSampler::Repeat : QRhiSampler::ClampToEdge;
    desc.zTiling = QRhiSampler::Repeat;
    return desc;
}

QRhiShaderResourceBindings *QCPainterRhiRenderer::createSrb(int brushImage, int fontImage,
                                                            const QCRHICall *customCall)
{
    QCRHITexture* tex = nullptr;
    QCRHITexture* fontTex = nullptr;
    if (brushImage != 0)
        tex = findTexture(brushImage);
    if (!tex)
        tex = findTexture(rhiCtx->dummyTex);

    if (fontImage != 0)
        fontTex = findTexture(fontImage);
    if (!fontTex)
        fontTex = findTexture(rhiCtx->dummyTex);

    // As we fallback to dummy textures, at this point
    // textures and QRhiTexture inside them always exist.
    Q_ASSERT(tex && tex->tex);
    Q_ASSERT(fontTex && fontTex->tex);

    QRhiShaderResourceBindings *srb = rhiCtx->rhi->newShaderResourceBindings();
    QCRHIContext::PerPassData *ppd = rhiCtx->currentPerPassData();
    // The common bindings, the user uniform block, and the user textures
    constexpr int MaxBindings = 7 + QCanvasShaderProgram::MaxUserTextures;
    QVarLengthArray<QRhiShaderResourceBinding, MaxBindings> bindings = {
        QRhiShaderResourceBinding::uniformBuffer(0, QRhiShaderResourceBinding::VertexStage, ppd->uniformBuffer,
            0, VERT_UNIFORM_BUFFER_COMMON_REGION_SIZE),
        QRhiShaderResourceBinding::uniformBufferWithDynamicOffset(
            1, QRhiShaderResourceBinding::VertexStage | QRhiShaderResourceBinding::FragmentStage,
            ppd->uniformBuffer, customCall && customCall->program
                    ? sizeof(QCanvasCustomBrushPrivate::CommonUniforms)
                    : sizeof(QCRHICommonUniforms)),
        QRhiShaderResourceBinding::uniformBufferWithDynamicOffset(4, QRhiShaderResourceBinding::VertexStage,
            ppd->uniformBuffer, sizeof(QCRHIVertUniforms)),
        QRhiShaderResourceBinding::sampledTexture(2, QRhiShaderResourceBinding::FragmentStage, tex->tex, sampler(samplerDescForTexture(tex))),
        QRhiShaderResourceBinding::sampledTexture(3, QRhiShaderResourceBinding::FragmentStage, fontTex->tex, sampler(samplerDescForTexture(fontTex))),
    };

    // Custom brush uniform block and textures
    if (customCall && customCall->program) {
        const QCanvasShaderProgram *program = customCall->program.get();
        const auto stages = QRhiShaderResourceBinding::VertexStage | QRhiShaderResourceBinding::FragmentStage;
        if (program->userUniformBlockSize() > 0) {
            bindings.append(QRhiShaderResourceBinding::uniformBufferWithDynamicOffset(
                QCanvasShaderProgram::UserUniformBinding, stages,
                ppd->uniformBuffer, program->userUniformBlockSize()));
        }
        for (const QCanvasShaderProgram::Texture &t : program->textures()) {
            const int id = rhiCtx->customCalls.at(customCall->customPlusOne - 1).userTextures[t.index];
            QCRHITexture *userTex = id != 0 ? findTexture(id) : nullptr;
            if (!userTex || !userTex->tex)
                userTex = findTexture(rhiCtx->dummyTex);
            bindings.append(QRhiShaderResourceBinding::sampledTexture(
                QCanvasShaderProgram::FirstUserTextureBinding + t.index, stages,
                userTex->tex, sampler(samplerDescForTexture(userTex))));
        }
    }

    srb->setBindings(bindings.cbegin(), bindings.cend());
    if (!srb->create()) {
        qWarning("Failed to create resource bindings");
        delete srb;
        return nullptr;
    }
    return srb;
}

bool QCPainterRhiRenderer::renderCreate()
{
    // Initial allocations into data arrays
    rhiCtx->calls.resize(QCPAINTER_INITIAL_TOTAL_CALLS_SIZE);
    rhiCtx->verts.resize(QCPAINTER_INITIAL_TOTAL_VERTICES_SIZE);
    rhiCtx->indices.resize(QCPAINTER_INITIAL_TOTAL_INDICES_SIZE);
    rhiCtx->commonUniforms.resize(QCPAINTER_INITIAL_TOTAL_COMMON_UNIFORMS_SIZE);
    rhiCtx->vertUniforms.resize(QCPAINTER_INITIAL_TOTAL_VERT_UNIFORMS_SIZE);
    rhiCtx->textures.resize(QCPAINTER_INITIAL_TOTAL_TEXTURES_SIZE);

    rhiCtx->textureId = 0;

    // Add default non-transforming uniform as first.
    QTransform t;
    QCRHIVertUniforms u;
    transformToMat3x4(t, u.vertMat);
    rhiCtx->vertUniforms[0] = u;
    rhiCtx->vertUniformsCount = 1;

    // Some platforms do not allow to have unset textures.
    // Create empty one which is bound when there's no texture specified.
    rhiCtx->dummyTex = renderCreateTexture(TextureFormatAlpha, 16, 16, {}, nullptr);

    // The Dynamic, host-visible buffers in PerPassData stay not created until endPrepare.

    // The custom brush uniforms start like the standard ones and are larger,
    // so the calls with custom brushes have larger slots.
    static_assert(sizeof(QCRHICommonUniforms) <= sizeof(QCanvasCustomBrushPrivate::CommonUniforms));
    using CustomUniforms = QCanvasCustomBrushPrivate::CommonUniforms;
    static_assert(offsetof(QCRHICommonUniforms, alphaMult) == offsetof(CustomUniforms, alphaMult));
    static_assert(offsetof(QCRHICommonUniforms, colorEffects) == offsetof(CustomUniforms, colorEffects));
    static_assert(offsetof(QCRHICommonUniforms, globalAlpha) == offsetof(CustomUniforms, globalAlpha));
    static_assert(offsetof(QCRHICommonUniforms, unusedInt) == offsetof(CustomUniforms, unusedInt));
    rhiCtx->oneCommonUniformBufferSize = rhiCtx->rhi->ubufAligned(sizeof(QCRHICommonUniforms));
    rhiCtx->oneCustomCommonUniformBufferSize = rhiCtx->rhi->ubufAligned(
            sizeof(QCanvasCustomBrushPrivate::CommonUniforms));
    rhiCtx->oneVertUniformBufferSize = rhiCtx->rhi->ubufAligned(sizeof(QCRHIVertUniforms));
    rhiCtx->vertUniformBufferCommonRegionAlignedSize = rhiCtx->rhi->ubufAligned(VERT_UNIFORM_BUFFER_COMMON_REGION_SIZE);

    return true;
}

QCRHITexture *QCPainterRhiRenderer::renderCreateNativeTexture(QRhiTexture *texture, QCanvasPainter::ImageFlags flags)
{
    Q_ASSERT(texture);

    QCRHITexture *tex = nullptr;

    // Check if the texture already exists.
    for (int i = 0; i < rhiCtx->texturesCount; i++) {
        QCRHITexture *cached = &rhiCtx->textures[i];
        // A bit complicated. Check the rhi global resource id to eliminate the
        // problem of a new object possibly getting the same address as a
        // previously destroyed (and registered) one. Then also the size, given
        // one could do setPixelSize(); create(); on the texture and then our
        // stored size is stale.
        if (cached->tex && cached->tex == texture && cached->tex->globalResourceId() == texture->globalResourceId()) {
            if (cached->width == texture->pixelSize().width() && cached->height == texture->pixelSize().height())
                return cached;
            // update the existing entry
            tex = cached;
        }
    }

    if (!tex) {
        tex = allocTexture();
        tex->id = ++rhiCtx->textureId;
    }

    tex->width = texture->pixelSize().width();
    tex->height = texture->pixelSize().height();
    tex->flags = flags;
    tex->own = false; // we do not take ownership of texture
    tex->tex = texture;

    if (flags & QCanvasPainter::ImageFlag::GenerateMipmaps) {
        QRhiResourceUpdateBatch *u = resourceUpdateBatch();
        u->generateMips(tex->tex);
    }

    return tex;
}

// Considers the texture to have changed outside of QCanvasPainter, hence needs updating
QCRHITexture *QCPainterRhiRenderer::renderUpdateNativeTexture(
    QRhiTexture *oldTexture, QRhiTexture *texture)
{
    QCRHITexture *tex = nullptr;

    // Replace old texture with new one
    for (int i = 0; i < rhiCtx->texturesCount; i++) {
        if (rhiCtx->textures.at(i).tex == oldTexture) {
            tex = &rhiCtx->textures[i];
            tex->tex = texture;
            break;
        }
    }

    if (!tex) {
        //qDebug() << "Texture not found while updating, returning... (oldTexture: " << oldTexture
        //         << ", newTexture: " << texture << ")";
        return nullptr;
    }

    //qDebug() << "Updating QCanvasPainter font, w: h: " << texture->pixelSize().width() << ", "
    //         << texture->pixelSize().height() << " object: " << oldTexture
    //         << ", new object: " << texture << ", id: " << tex->id << ", flags: " << tex->flags;
    tex->width = texture->pixelSize().width();
    tex->height = texture->pixelSize().height();

    // Remove old binding that use this font texture from srbs
    auto &srbHash = rhiCtx->srbs;
    QHash<QCRHISrbKey, QRhiShaderResourceBindings *>::iterator i = srbHash.begin();
    while (i != srbHash.end()) {
        if (i.key().fontId == tex->id) {
            if (*i)
                (*i)->deleteLater();
            (*i) = nullptr;
        }
        i++;
    }

    return tex;
}

int QCPainterRhiRenderer::renderCreateTexture(QCTextureFormat format, int w, int h, QCanvasPainter::ImageFlags imageFlags, const uchar* data)
{
    QRhiTexture::Format texFormat = QRhiTexture::RGBA8;
    if (format == TextureFormatAlpha)
        texFormat = QRhiTexture::R8; // this excludes supporting OpenGL ES 2.0 but perhaps that's fine

    const QSize size(w, h);
    quint32 byteSize = 0;
    textureFormatInfo(texFormat, size, nullptr, &byteSize, nullptr);

    QRhiTexture::Flags flags;
    if (imageFlags & QCanvasPainter::ImageFlag::GenerateMipmaps)
        flags |= QRhiTexture::MipMapped | QRhiTexture::UsedWithGenerateMips;

    QRhiTexture *t = rhiCtx->rhi->newTexture(texFormat, size, 1, flags);
    if (!t->create()) {
        qWarning("Failed to create texture of size %dx%d", w, h);
        delete t;
        return 0;
    }

    QCRHITexture *tex = allocTexture();
    tex->id = ++rhiCtx->textureId;
    tex->width = w;
    tex->height = h;
    tex->flags = imageFlags;
    tex->own = true;
    tex->tex = t;

    QRhiResourceUpdateBatch *u = resourceUpdateBatch();
    if (data) {
        QRhiTextureSubresourceUploadDescription image(data, byteSize);
        QRhiTextureUploadDescription desc({ 0, 0, image });
        u->uploadTexture(tex->tex, desc);
    }

    if (imageFlags & QCanvasPainter::ImageFlag::GenerateMipmaps)
        u->generateMips(tex->tex);

    return tex->id;
}

bool QCPainterRhiRenderer::renderDeleteTexture(int image)
{
    for (int i = 0; i < rhiCtx->texturesCount; i++) {
        QCRHITexture *tex = &rhiCtx->textures[i];
        if (tex->id == image) {
            auto &srbHash = rhiCtx->srbs;
            for (auto it = srbHash.begin(); it != srbHash.end(); ) {
                if (it.key().usesTexture(image)) {
                    if (*it)
                        (*it)->deleteLater();
                    it = srbHash.erase(it);
                } else {
                    ++it;
                }
            }

            // Delete QRhiTexture (unless not owned), but leave QCRHITexture
            // to be reused.
            if (tex->own)
                delete tex->tex;
            tex->tex = nullptr;
            tex->id = 0;
            return true;
        }
    }
    return false;
}

// TODO: Unused for now. Remove if not needed.
bool QCPainterRhiRenderer::renderUpdateTexture(int image, int x, int y, int w, int h, const uchar* data)
{
    QCRHITexture* tex = findTexture(image);
    if (!tex)
        return false;

    QRhiResourceUpdateBatch *u = resourceUpdateBatch();
    if (data) {
        quint32 stride, byteSize, bytesPerPixel;
        textureFormatInfo(tex->tex->format(), tex->tex->pixelSize(), &stride, &byteSize, &bytesPerPixel);

        const quint32 startOffset = x * bytesPerPixel + y * stride;
        QRhiTextureSubresourceUploadDescription image(data + startOffset, byteSize - startOffset);
        image.setDataStride(stride);
        image.setDestinationTopLeft(QPoint(x, y));
        image.setSourceSize(QSize(w, h));

        QRhiTextureUploadDescription desc({ 0, 0, image });
        u->uploadTexture(tex->tex, desc);
    }

    return true;
}

bool QCPainterRhiRenderer::isOffscreenCanvasYUp() const
{
    return rhiCtx->rhi->isYUpInFramebuffer();
}

void QCPainterRhiRenderer::setViewport(float x, float y, float width, float height)
{
    rhiCtx->viewRect[0] = x;
    rhiCtx->viewRect[1] = y;
    rhiCtx->viewRect[2] = width;
    rhiCtx->viewRect[3] = height;
}

static QCRHIBlend blendCompositeOperation(QCanvasPainter::CompositeOperation op, bool blendEnable)
{
    QRhiGraphicsPipeline::BlendFactor sourceFactor;
    QRhiGraphicsPipeline::BlendFactor destinationFactor;

    switch (op) {
    case QCanvasPainter::CompositeOperation::SourceAtop:
        sourceFactor = QRhiGraphicsPipeline::DstAlpha;
        destinationFactor = QRhiGraphicsPipeline::OneMinusSrcAlpha;
        break;
    case QCanvasPainter::CompositeOperation::DestinationOut:
        sourceFactor = QRhiGraphicsPipeline::Zero;
        destinationFactor = QRhiGraphicsPipeline::OneMinusSrcAlpha;
        break;

    case QCanvasPainter::CompositeOperation::SourceOver:
    default:
        sourceFactor = QRhiGraphicsPipeline::One;
        destinationFactor = QRhiGraphicsPipeline::OneMinusSrcAlpha;
        break;
    }
    QCRHIBlend blend { blendEnable,
                       sourceFactor, destinationFactor,
                       sourceFactor, destinationFactor };
    return blend;
}

// The strokes and the antialiasing fringes of fills are triangle strips, one
// for each path. They are drawn as one triangle strip, connected by
// degenerate triangles, so that a call has one draw for any number of paths.
// Each strip starts at an even vertex index, so that its triangles keep their
// winding for back face culling. The strips are built from vertex pairs, so
// they have even vertex counts, but this doesn't depend on it.

// Returns the vertex count of the strips of \a paths as one triangle strip.
static int stripVertCount(const QCPath *paths, int pathsCount)
{
    int count = 0;
    for (int i = 0; i < pathsCount; i++) {
        const int stripCount = paths[i].strokeCount;
        if (stripCount <= 0)
            continue;
        if (count > 0)
            count += (count % 2) ? 3 : 2;
        count += stripCount;
    }
    return count;
}

// Copies the strips of \a paths from \a src to \a dst as one triangle strip.
// Returns the vertex count, the same as stripVertCount(). The count of the real
// triangles, without the degenerate ones joining the strips, is set to
// \a triangleCount.
template <typename T>
static int copyStrips(T *dst, const T *src, const QCPath *paths, int pathsCount, int *triangleCount)
{
    int count = 0;
    *triangleCount = 0;
    for (int i = 0; i < pathsCount; i++) {
        const int stripCount = paths[i].strokeCount;
        if (stripCount <= 0)
            continue;
        *triangleCount += std::max(stripCount - 2, 0);
        const T *strip = src + paths[i].strokeOffset;
        if (count > 0) {
            const T last = dst[count - 1];
            if (count % 2)
                dst[count++] = last;
            dst[count++] = last;
            dst[count++] = strip[0];
        }
        memcpy(dst + count, strip, sizeof(T) * stripCount);
        count += stripCount;
    }
    return count;
}

// Returns the needed vertex count for \a path.
// If \a indexCount is provided, calculates there the needed indices count.
static int maxVertCount(const QCPaths &paths, int pathsCount, int *indexCount = nullptr)
{
    int count = 0;
    if (indexCount)
        *indexCount = 0;
    for (int i = 0; i < pathsCount; i++) {
        const QCPath &path = paths.at(i);
        const int fillCount = path.fillCount;
        if (fillCount > 2) {
            count += fillCount;
            if (indexCount)
                *indexCount += (fillCount - 2) * 3;
        }
    }
    return count + stripVertCount(paths.constData(), pathsCount);
}

void QCPainterRhiRenderer::updateVertUniforms(QCRHICall *call, const QTransform &transform)
{
    if (rhiCtx->vertUniforms.size() < rhiCtx->vertUniformsCount + 1) {
        // Overallocate as suitable
        const int newSize = (rhiCtx->vertUniformsCount + 1) + rhiCtx->vertUniforms.size() * 0.5;
        rhiCtx->vertUniforms.resize(newSize);
    }
    // Set the transform and the offset.
    call->vertUniformBufferOffset = rhiCtx->vertUniformsCount;
    QCRHIVertUniforms &u = rhiCtx->vertUniforms[rhiCtx->vertUniformsCount++];
    transformToMat3x4(transform, u.vertMat);
}

QCRHICall* QCPainterRhiRenderer::allocCall()
{
    if (rhiCtx->callsCount + 1 > rhiCtx->calls.size()) {
        // Overallocate as suitable
        const int newSize = (rhiCtx->callsCount + 1) + rhiCtx->calls.size() * 0.5;
        rhiCtx->calls.resize(newSize);
    }
    QCRHICall *ret = &rhiCtx->calls[rhiCtx->callsCount++];
    *ret = {};
    return ret;
}

// Return unused texture slot or if not found,
// return new one and increase the texturesCount.
QCRHITexture *QCPainterRhiRenderer::allocTexture()
{
    QCRHITexture *tex = nullptr;
    for (int i = 0; i < rhiCtx->texturesCount; i++) {
        // Locate unused texture
        if (rhiCtx->textures.at(i).id == 0) {
            tex = &rhiCtx->textures[i];
            break;
        }
    }
    if (!tex) {
        // Or take next texture, allocate more if needed
        if (rhiCtx->texturesCount + 1 > rhiCtx->textures.size()) {
            // Overallocate as suitable
            const int newCount = (rhiCtx->texturesCount + 1) + rhiCtx->textures.size() * 0.5;
            rhiCtx->textures.resize(newCount);
        }
        tex = &rhiCtx->textures[rhiCtx->texturesCount++];
    }
    return tex;
}

int QCPainterRhiRenderer::allocVerts(int count)
{
    if (rhiCtx->vertsCount + count > rhiCtx->verts.size()) {
        // Overallocate as suitable
        const int newSize = (rhiCtx->vertsCount + count) + rhiCtx->verts.size() * 0.5;
        rhiCtx->verts.resize(newSize);
    }
    int ret = rhiCtx->vertsCount;
    rhiCtx->vertsCount += count;
    return ret;
}

int QCPainterRhiRenderer::allocIndices(int count)
{
    if (rhiCtx->indicesCount + count > rhiCtx->indices.size()) {
        // Overallocate as suitable
        const int newSize = (rhiCtx->indicesCount + count) + rhiCtx->indices.size() * 0.5;
        rhiCtx->indices.resize(newSize);
    }
    int ret = rhiCtx->indicesCount;
    rhiCtx->indicesCount += count;
    return ret;
}

// The size of each common uniform slot of call
int QCPainterRhiRenderer::commonUniformSlotSize(const QCRHICall *call) const
{
    return call->program ? rhiCtx->oneCustomCommonUniformBufferSize
                         : rhiCtx->oneCommonUniformBufferSize;
}

int QCPainterRhiRenderer::allocCommonUniforms(const QCRHICall *call, int count)
{
    const int structSize = commonUniformSlotSize(call);
    if ((rhiCtx->commonUniformsCount + (count * structSize)) > rhiCtx->commonUniforms.size()) {
        // Overallocate as suitable
        const int newSize = (rhiCtx->commonUniformsCount + count * structSize) + rhiCtx->commonUniforms.size() * 0.5;
        rhiCtx->commonUniforms.resize(newSize);
    }
    int ret = rhiCtx->commonUniformsCount;
    rhiCtx->commonUniformsCount += count * structSize;
    return ret;
}

// Allocates and copies the user uniform block of a custom brush to the
// common uniforms data. Keeps the following allocations aligned.
int QCPainterRhiRenderer::allocUserUniforms(const char *data, int size)
{
    const int alignedSize = rhiCtx->rhi->ubufAligned(size);
    if (rhiCtx->commonUniformsCount + alignedSize > rhiCtx->commonUniforms.size()) {
        // Overallocate as suitable
        const int newSize = (rhiCtx->commonUniformsCount + alignedSize) + rhiCtx->commonUniforms.size() * 0.5;
        rhiCtx->commonUniforms.resize(newSize);
    }
    const int ret = rhiCtx->commonUniformsCount;
    memcpy(&rhiCtx->commonUniforms[ret], data, size);
    rhiCtx->commonUniformsCount += alignedSize;
    return ret;
}

// Sets up the custom brush of the call: shaders, textures, and the user
// uniforms. Returns false when the brush cannot be drawn.
bool QCPainterRhiRenderer::setupCustomCall(QCRHICall *call, const QCanvasCustomBrushPrivate *privBrush)
{
    if (!privBrush->isValid())
        return false;
    call->program = privBrush->program;
    QCRHICustomCall &custom = rhiCtx->customCalls.emplace_back();
    call->customPlusOne = int(rhiCtx->customCalls.size());
    for (int i = 0; i < QCanvasShaderProgram::MaxUserTextures; ++i)
        custom.userTextures[i] = privBrush->textures[i].id();
    const int userBlockSize = privBrush->program->userUniformBlockSize();
    if (userBlockSize > 0) {
        Q_ASSERT(privBrush->uniformData.size() == userBlockSize);
        custom.userUniformBufferOffset = allocUserUniforms(privBrush->uniformData.constData(), userBlockSize);
    }
    return true;
}

// Whether the fill of a non-convex shape covers the triangles of the shape
// instead of its bounds. A custom vertex shader can move the triangles outside
// the bounds, and the fill has to clear the stencil everywhere they wrote it.
static bool fillCoversShapes(const QCRHICall *call)
{
    return call->program && call->program->vertexShader().isValid();
}

// Returns true when the custom brush can be drawn, warning when not
static bool isDrawable(const QCanvasCustomBrushPrivate *privBrush)
{
    if (privBrush->isValid())
        return true;
    if (privBrush->program)
        privBrush->program->warnNotDrawn();
    return false;
}

static QCanvasCustomBrushPrivate *customBrushPrivate(const QCanvasBrush &brush)
{
    if (brush.type() != QCanvasBrush::BrushType::Custom)
        return nullptr;
    return static_cast<QCanvasCustomBrushPrivate *>(QCanvasBrushPrivate::get(brush));
}

// Returns the bounds of the points in the user space, mapped with toLocal,
// the inverse of the transform of the painter.
template <typename V>
static QRectF localBounds(const V *v, qsizetype n, const QTransform &toLocal, float margin = 0.0f)
{
    if (n <= 0)
        return {};
    if (toLocal.type() <= QTransform::TxScale) {
        // The bounds map to the bounds
        float x0 = v[0].x, y0 = v[0].y, x1 = x0, y1 = y0;
        for (qsizetype i = 1; i < n; ++i) {
            x0 = std::min(x0, v[i].x);
            y0 = std::min(y0, v[i].y);
            x1 = std::max(x1, v[i].x);
            y1 = std::max(y1, v[i].y);
        }
        return toLocal.mapRect(QRectF(x0, y0, x1 - x0, y1 - y0))
                .adjusted(-margin, -margin, margin, margin);
    }
    qreal x0 = qInf(), y0 = qInf(), x1 = -qInf(), y1 = -qInf();
    for (qsizetype i = 0; i < n; ++i) {
        const QPointF p = toLocal.map(QPointF(v[i].x, v[i].y));
        x0 = std::min(x0, p.x());
        y0 = std::min(y0, p.y());
        x1 = std::max(x1, p.x());
        y1 = std::max(y1, p.y());
    }
    return QRectF(QPointF(x0 - margin, y0 - margin), QPointF(x1 + margin, y1 + margin));
}

// Returns half of strokeWidth, given in device pixels, in the user space.
// The bounds of strokes are the bounds of their points grown by it, so they
// are the same whether the path is cached, transformed, or neither.
static float localHalfWidth(float strokeWidth, const QTransform &transform)
{
    const float scale = getAverageScale(transform);
    return scale > 0.0f ? strokeWidth * 0.5f / scale : 0.0f;
}

// Converts the engine bounds (minX, minY, maxX, maxY) into a rectangle.
static QRectF boundsRect(const QRectF &engineBounds, float margin = 0.0f)
{
    if (engineBounds.x() > engineBounds.width())
        return QRectF();
    return QRectF(QPointF(engineBounds.x() - margin, engineBounds.y() - margin),
                  QPointF(engineBounds.width() + margin, engineBounds.height() + margin));
}

// Returns pointer to uniforms at i as QCRHICommonUniforms
QCRHICommonUniforms *QCPainterRhiRenderer::uniformPtr(int i) const
{
    return (QCRHICommonUniforms*)&rhiCtx->commonUniforms[i];
}

// Returns pointer to uniforms at i as QCanvasCustomBrushPrivate::CommonUniforms
QCanvasCustomBrushPrivate::CommonUniforms *QCPainterRhiRenderer::customUniformPtr(int i) const
{
    return (QCanvasCustomBrushPrivate::CommonUniforms*)&rhiCtx->commonUniforms[i];
}

static constexpr void setVert(QCVertex *vtx, float x, float y, float u = 0.5f, float v = 1.0f) noexcept
{
    vtx->x = x;
    vtx->y = y;
    vtx->u = u;
    vtx->v = v;
}

// Set inverted transform of \a t into \a m3. If t is
// identity matrix, no inversion is needed so set as-is.
static void setPaintTransform(const QTransform &t, float *m3) noexcept
{
    if (t.isIdentity())
        transformToMat3x4(t, m3);
    else
        transformToMat3x4(t.inverted(), m3);
}

// Sets the uniforms of the transformed clip. The fragment shader maps the points
// with scissorMat to the coordinates of the clip, where the clip is the rectangle
// of size 2 * scissorExt centered at the origin, and scissorScale turns those
// coordinates to the widths of the antialiasing. The points are in the logical
// coordinates, except those of the cached paths, which the vertex shader
// transforms. Then pointTransform is the transform of the points.
template <typename Uniforms>
static void setScissorUniforms(Uniforms *frag, const QCClip &clip, float aa,
                               const QTransform *pointTransform) noexcept
{
    if (clip.extent[0] < -0.5f || clip.extent[1] < -0.5f) {
        memset(frag->scissorMat, 0, sizeof(frag->scissorMat));
        frag->scissorExt[0] = 1.0f;
        frag->scissorExt[1] = 1.0f;
        frag->scissorScale[0] = 1.0f;
        frag->scissorScale[1] = 1.0f;
        return;
    }
    // clip.transform maps the coordinates of the clip to the logical ones
    QTransform toClip = clip.transform.inverted();
    if (pointTransform)
        toClip = *pointTransform * toClip;
    transformToMat3x4(toClip, frag->scissorMat);
    frag->scissorExt[0] = clip.extent[0];
    frag->scissorExt[1] = clip.extent[1];
    // The size of the coordinates of the clip in the logical ones. This does
    // not depend on the transform of the points.
    const float m1 = clip.transform.m11();
    const float m2 = clip.transform.m12();
    const float m3 = clip.transform.m21();
    const float m4 = clip.transform.m22();
    frag->scissorScale[0] = sqrt(m1 * m1 + m3 * m3) / aa;
    frag->scissorScale[1] = sqrt(m2 * m2 + m4 * m4) / aa;
}

static constexpr QCColor premulColor(QCColor c) noexcept
{
    c.r *= c.a;
    c.g *= c.a;
    c.b *= c.a;
    return c;
}

static constexpr QCRHIShaderType shaderTypeFromBrush(QCanvasBrushType brushType, bool textured) noexcept
{
    if (brushType == BrushColor)
        return ShaderColor;
    else if (brushType == BrushLinearGradient)
        return textured ? ShaderTexturedLinearGradient : ShaderLinearGradient;
    else if (brushType == BrushRadialGradient)
        return textured ? ShaderTexturedRadialGradient : ShaderRadialGradient;
    else if (brushType == BrushConicalGradient)
        return textured ? ShaderTexturedConicalGradient : ShaderConicalGradient;
    else if (brushType == BrushBoxGradient)
        return textured ? ShaderTexturedBoxGradient : ShaderBoxGradient;
    else if (brushType == BrushBoxShadow)
        return ShaderBoxShadow;
    else if (brushType == BrushGrid)
        return ShaderGridPattern;
    else if (brushType == BrushRadialGradientExtended)
        return textured ? ShaderTexturedRadialGradientExtended : ShaderRadialGradientExtended;

    // BrushImage
    return ShaderImage;
}

// Prepare common uniforms according to paint & clip.
void QCPainterRhiRenderer::preparePaint(QCRHICommonUniforms *frag, const QCPaint &paint,
                                        const QCState &state, float width, float aa, float strokeThr,
                                        float fontAlphaMin, float fontAlphaMax,
                                        const QTransform *pointTransform)
{
    memset((void*)frag, 0, sizeof(*frag));
    // If antialiasing is disabled, both aa and width must be at least 0.01
    // so alphaMult becomes >= 1.
    aa = std::max(aa, 0.01f);
    width = std::max(width, 0.01f);
    frag->innerCol = premulColor(paint.innerColor);
    if (paint.brushType == BrushBoxShadow)
        frag->outerCol = paint.outerColor; // Used for corner radius
    else
        frag->outerCol = premulColor(paint.outerColor);

    frag->globalAlpha = paint.alpha;
    frag->fontAlphaMin = fontAlphaMin;
    frag->fontAlphaMax = fontAlphaMax;

    if (rhiCtx->flags & QCPainterRhiRenderer::TransformedClipping)
        setScissorUniforms(frag, state.clip, aa, pointTransform);

    frag->extent[0] = paint.extent[0];
    frag->extent[1] = paint.extent[1];
    frag->alphaMult = (width * 0.5f + aa * 0.5f) / aa;
    frag->strokeThr = strokeThr;

    // Apply color effects
    if (qFuzzyCompare(state.brightness, 1.0f) &&
        qFuzzyCompare(state.contrast, 1.0f) &&
        qFuzzyCompare(state.saturation, 1.0f)) {
        // No color effects enabled
        frag->colorEffects[0] = -1.0f;
    } else {
        frag->colorEffects[0] = 1.0f; // Enabled
        frag->colorEffects[1] = state.brightness - 1.0f; // Brightness, default 0.0
        frag->colorEffects[2] = state.contrast; // Contrast, default 1.0
        frag->colorEffects[3] = state.saturation; // Saturation, default 1.0
    }

    if (paint.imageId != 0) {
        QCRHITexture* tex = findTexture(paint.imageId);
        if (tex && tex->flags & QCanvasPainter::ImageFlag::FlipY) {
            // Flip image vertically
            QTransform transform = paint.transform;
            transform.scale(1, -1);
            transform = transform.translate(0.0f, -frag->extent[1]);
            setPaintTransform(transform, frag->paintMat);
        } else {
            setPaintTransform(paint.transform, frag->paintMat);
        }

        frag->type = shaderTypeFromBrush(paint.brushType, true);
        frag->radius = paint.radius;
        frag->feather = paint.feather;

        if (tex && tex->tex->format() != QRhiTexture::R8)
            frag->texType = (tex->flags & QCanvasPainter::ImageFlag::Premultiplied) ? 0 : 1;
        else
            frag->texType = 2;
    } else {
        if (paint.brushType == BrushColor) {
            // Color
            frag->type = ShaderColor;
        } else {
            frag->type = shaderTypeFromBrush(paint.brushType, false);
            frag->radius = paint.radius;
            frag->feather = paint.feather;
            setPaintTransform(paint.transform, frag->paintMat);
        }
    }
}

// Prepare custom brush uniforms according to brush, clip, and the drawn shape.
void QCPainterRhiRenderer::prepareCustomPaint(QCanvasCustomBrushPrivate::CommonUniforms *frag, const QCPaint &paint,
                                              const QCanvasCustomBrushPrivate *privBrush, const QCState &state,
                                              float width, float aa, float strokeThr,
                                              float fontAlphaMin, float fontAlphaMax,
                                              const QCRhiCustomPaintInfo &info,
                                              const QTransform *pointTransform)
{
    memset((void*)frag, 0, sizeof(*frag));

    frag->globalAlpha = paint.alpha;
    frag->fontAlphaMin = fontAlphaMin;
    frag->fontAlphaMax = fontAlphaMax;

    // The brush clock advances once per frame timestamp
    frag->time = privBrush->time(rhiCtx->frameTimeNs);
    if (privBrush->animationRunning)
        m_drawnRunningAnimation = true;
    frag->drawType = info.drawType;
    frag->strokeWidth = info.strokeWidth;
    frag->bounds[0] = info.bounds.x();
    frag->bounds[1] = info.bounds.y();
    frag->bounds[2] = info.bounds.width();
    frag->bounds[3] = info.bounds.height();
    frag->dpr = rhiCtx->dpr;
    frag->canvasSize[0] = rhiCtx->viewRect[2];
    frag->canvasSize[1] = rhiCtx->viewRect[3];
    // The vertices of cached paths are in the user space, and the vertex
    // shader transforms them. The others are transformed already.
    transformToAxes(pointTransform ? QTransform() : info.toLocal, frag->localAxes, frag->origins);
    transformToAxes(pointTransform ? *pointTransform : QTransform(), frag->canvasAxes,
                    frag->origins + 2);

    const bool isTextRed = rhiCtx->rhi->isFeatureSupported(QRhi::RedOrAlpha8IsRed);
    frag->alphaIsRed = isTextRed;

    // If antialiasing is disabled, both aa and width must be at least 0.01
    // so alphaMult becomes >= 1.
    aa = std::max(aa, 0.01f);
    width = std::max(width, 0.01f);

    // Custom brushes always evaluate qc_clipMask(), see main() in customfrag.glsl
    setScissorUniforms(frag, state.clip, aa, pointTransform);

    frag->alphaMult = (width * 0.5f + aa * 0.5f) / aa;
    frag->strokeThr = strokeThr;

    // Apply color effects
    if (qFuzzyCompare(state.brightness, 1.0f) &&
        qFuzzyCompare(state.contrast, 1.0f) &&
        qFuzzyCompare(state.saturation, 1.0f)) {
        // No color effects enabled
        frag->colorEffects[0] = -1.0f;
    } else {
        frag->colorEffects[0] = 1.0f; // Enabled
        frag->colorEffects[1] = state.brightness - 1.0f; // Brightness, default 0.0
        frag->colorEffects[2] = state.contrast; // Contrast, default 1.0
        frag->colorEffects[3] = state.saturation; // Saturation, default 1.0
    }
}

// Adds the provided fill path geometry into rhiCtx->verts, also generating rhiCtx->indices,
// and sets up the draw call.
int QCPainterRhiRenderer::transferFillGeom(QCRHICall *call,
                                           int vertexCount, const QCVertex *vertices, int indexCount,
                                           int pathCount, const QCPath *pathInfos)
{
    int vertOffset = allocVerts(vertexCount);
    call->indexCount = indexCount;
    call->indexOffset = allocIndices(call->indexCount);

    uint32_t *indexPtr = &rhiCtx->indices[call->indexOffset];
    for (int i = 0; i < pathCount; i++) {
        const QCPath *pathFillInfo = &pathInfos[i];
        const int fillCount = pathFillInfo->fillCount;
        if (fillCount > 2) {
            memcpy(&rhiCtx->verts[vertOffset], &vertices[pathFillInfo->fillOffset], sizeof(QCVertex) * fillCount);
            int baseVertexIndex = vertOffset;
            for (int j = 2; j < fillCount; j++) {
                *indexPtr++ = baseVertexIndex;
                *indexPtr++ = baseVertexIndex + j - 1;
                *indexPtr++ = baseVertexIndex + j;
            }
            vertOffset += fillCount;
        }
    }
    // Antialiasing fringes after the fills
    call->stripOffset = vertOffset;
    call->stripCount = copyStrips(rhiCtx->verts.data() + vertOffset, vertices, pathInfos, pathCount,
                                  &call->stripTriangleCount);
    vertOffset += call->stripCount;

    return vertOffset;
}

// TODO: Possibly use index buffer so we have 4 verts per quad?
// (triangle strip doesn't gain us much for arbitrary rectangles)
void QCPainterRhiRenderer::renderStencil(const QCState &state, const QList<QRectF> &rects)
{
    QCRHICall *call = allocCall();

    call->type = CallStencilClip;
    call->simplePathFill = true;
    call->renderFlags = rhiCtx->flags;
    call->triangleCount = 6 * rects.size();
    const QRectF clipRect = state.clip.rect;
    call->scissor.setScissor(clipRect.x(), clipRect.y(), clipRect.width(), clipRect.height());

    int vertsCount = call->triangleCount + 6; // Add one rect for full-screen, in case of intersect
    int vertOffset = allocVerts(vertsCount);
    call->triangleOffset = vertOffset;
    QCVertex* quad = &rhiCtx->verts[call->triangleOffset];

    int i = 0;

    auto addVert = [&quad, &i, &state](QPointF p){
        const auto t = state.transform.map(p);
        setVert(&quad[i++], t.x(), t.y());
    };

    for (const auto &rect : rects) {
        addVert(rect.topLeft());
        addVert(rect.bottomLeft());
        addVert(rect.topRight());
        addVert(rect.bottomRight());
        addVert(rect.topRight());
        addVert(rect.bottomLeft());
    }

    QRectF viewRect{rhiCtx->viewRect[0], rhiCtx->viewRect[1], rhiCtx->viewRect[2], rhiCtx->viewRect[3]};
    const auto &rect = viewRect;

    setVert(&quad[i + 0], rect.x(), rect.y());
    setVert(&quad[i + 1], rect.x(), rect.bottom());
    setVert(&quad[i + 2], rect.right(), rect.y());
    setVert(&quad[i + 3], rect.right(), rect.bottom());
    setVert(&quad[i + 4], rect.right(), rect.y());
    setVert(&quad[i + 5], rect.x(), rect.bottom());

    call->commonUniformBufferOffset = allocCommonUniforms(call, 2);
    QCRHICommonUniforms* frag = uniformPtr(call->commonUniformBufferOffset);
    memset((void*)frag, 0, sizeof(*frag));
    frag->strokeThr = -1.0f;
    frag->type = ShaderStencilFill;
}

void QCPainterRhiRenderer::renderStencil(const QCState &state, const QVectorPath &path)
{
    QCRHICall *call = allocCall();
    call->type = CallStencilClip;
    call->renderFlags = rhiCtx->flags;
    call->fillRule = path.hasWindingFill() ? QCanvasPainter::FillRule::NonZero : QCanvasPainter::FillRule::EvenOdd;

    // Get path data
    const qreal *points = path.points();
    const QPainterPath::ElementType *elements = path.elements();
    int elementCount = path.elementCount();

    // Count triangles by analyzing subpaths
    int totalTriangles = 0;
    int currentSubpathStart = 0;

    if (elements) {
        for (int j = 0; j < elementCount; ++j) {
            if (elements[j] == QPainterPath::MoveToElement && j > 0) {
                // End of previous subpath
                int subpathLength = j - currentSubpathStart;
                if (subpathLength >= 3) {
                    totalTriangles += (subpathLength - 2);
                }
                currentSubpathStart = j;
            }
        }
        // Handle last subpath
        int lastSubpathLength = elementCount - currentSubpathStart;
        if (lastSubpathLength >= 3) {
            totalTriangles += (lastSubpathLength - 2);
        }
    } else {
        // Without elements, the first point is a MoveTo and all the rest are LineTo
        totalTriangles = elementCount - 2;
    }

    call->triangleCount = totalTriangles * 3; //triangleCount is actually count of triangle vertices

    const QRectF clipRect = state.clip.rect;
    call->scissor.setScissor(clipRect.x(), clipRect.y(), clipRect.width(), clipRect.height());

    int vertsCount = call->triangleCount + 6; // Add one rect for full-screen, in case of intersect
    int vertOffset = allocVerts(vertsCount);
    call->triangleOffset = vertOffset;
    QCVertex* quad = &rhiCtx->verts[call->triangleOffset];
    int i = 0;

    auto addVert = [&quad, &i, &state](QPointF p){
        const auto t = state.transform.map(p);
        setVert(&quad[i++], t.x(), t.y());
    };

    // Triangulate each subpath using fan triangulation
    currentSubpathStart = 0;
    for (int j = 1; j <= elementCount; ++j) {
        if (j == elementCount || (elements && elements[j] == QPainterPath::MoveToElement)) {
            // Triangulate subpath from currentSubpathStart to j
            int subpathLength = j - currentSubpathStart;
            if (subpathLength >= 3) {
                QPointF first(points[currentSubpathStart * 2], points[currentSubpathStart * 2 + 1]);
                for (int k = 1; k < subpathLength - 1; ++k) {
                    addVert(first);
                    addVert(QPointF(points[(currentSubpathStart + k) * 2],
                                    points[(currentSubpathStart + k) * 2 + 1]));
                    addVert(QPointF(points[(currentSubpathStart + k + 1) * 2],
                                    points[(currentSubpathStart + k + 1) * 2 + 1]));
                }
            }
            currentSubpathStart = j;
        }
    }

    // Add full-screen rect for intersect (not counted in call->triangleCount)
    QRectF viewRect{rhiCtx->viewRect[0], rhiCtx->viewRect[1],
                     rhiCtx->viewRect[2], rhiCtx->viewRect[3]};
    const auto &rect = viewRect;
    setVert(&quad[i + 0], rect.x(), rect.y());
    setVert(&quad[i + 1], rect.x(), rect.bottom());
    setVert(&quad[i + 2], rect.right(), rect.y());
    setVert(&quad[i + 3], rect.right(), rect.bottom());
    setVert(&quad[i + 4], rect.right(), rect.y());
    setVert(&quad[i + 5], rect.x(), rect.bottom());

    call->commonUniformBufferOffset = allocCommonUniforms(call, 2);
    QCRHICommonUniforms* frag = uniformPtr(call->commonUniformBufferOffset);
    memset((void*)frag, 0, sizeof(*frag));
    frag->strokeThr = -1.0f;
    frag->type = ShaderStencilFill;
}

void QCPainterRhiRenderer::clearStencil(const QCState &state)
{
    // TODO: use the new RHI API to do this more efficiently, where supported
    // and isFeatureSupported FALSE on Metal
    // Alternatively, keep track of the outer bounds of all the clipping we've done

    // emulate clear by rendering quad
    // if (!isFeatureSupported(QRhi::ClearStencil)) {
    QRectF viewRect{rhiCtx->viewRect[0], rhiCtx->viewRect[1], rhiCtx->viewRect[2], rhiCtx->viewRect[3]};

    QCRHICall *call = allocCall();

    call->type = CallClearStencil;
    call->renderFlags = rhiCtx->flags;
    call->triangleCount = 6;

    const QRectF clipRect = state.clip.rect;
    call->scissor.setScissor(clipRect.x(), clipRect.y(), clipRect.width(), clipRect.height());

    int vertsCount = call->triangleCount;
    int vertOffset = allocVerts(vertsCount);
    call->triangleOffset = vertOffset;
    QCVertex* quad = &rhiCtx->verts[call->triangleOffset];

    const auto &rect = viewRect;

    setVert(&quad[0], rect.x(), rect.y());
    setVert(&quad[1], rect.x(), rect.bottom());
    setVert(&quad[2], rect.right(), rect.y());
    setVert(&quad[3], rect.right(), rect.bottom());
    setVert(&quad[4], rect.right(), rect.y());
    setVert(&quad[5], rect.x(), rect.bottom());

    call->commonUniformBufferOffset = allocCommonUniforms(call, 2);
    QCRHICommonUniforms* frag = uniformPtr(call->commonUniformBufferOffset);
    memset((void*)frag, 0, sizeof(*frag));
    frag->strokeThr = -1.0f;
    frag->type = ShaderStencilFill;
}

void QCPainterRhiRenderer::renderFill(const QCPaint &paint, const QCState &state,
                                      const QRectF &bounds,
                                      std::optional<QCRhiUncachedPathDrawArgs> uncachedPathInfo,
                                      std::optional<QCRhiCachedPathDrawArgs> cachedPathInfo,
                                      QCanvasPainter::FillRule fillRule)
{
    // The points of cached paths are not transformed, the vertex shader does it
    const QTransform *pointTransform = cachedPathInfo ? &cachedPathInfo->pathTransform : nullptr;

    const QCanvasCustomBrushPrivate *customPriv = customBrushPrivate(state.customFill);
    if (customPriv && !isDrawable(customPriv))
        return;

    QCRHICall *call = allocCall();
    auto &ctx = m_e->ctx;
    const bool aaEnabled = testFlag(QCPainterRhiRenderer::Antialiasing) && state.antialias > 0;
    const float aa = aaEnabled ? state.antialias : 0.0f;

    call->type = CallFill;
    call->fillRule = fillRule;
    call->renderFlags = rhiCtx->flags;
    call->renderFlags.setFlag(QCPainterRhiRenderer::Antialiasing, aaEnabled);

    QCRhiCustomPaintInfo customInfo;
    customInfo.drawType = QCanvasCustomBrushPrivate::DrawFill;
    if (customPriv)
        setupCustomCall(call, customPriv);
    call->triangleCount = FILL_QUAD_VERTEX_COUNT;
    call->image = paint.imageId;
    call->blendFunc = blendCompositeOperation(state.compositeOperation, state.blendEnable);
    const QRectF clipRect = state.clip.rect;
    call->scissor.setScissor(clipRect.x(), clipRect.y(), clipRect.width(), clipRect.height());

    int vertOffset = 0;

    Q_ASSERT((uncachedPathInfo || cachedPathInfo) && !(uncachedPathInfo && cachedPathInfo));

    if (uncachedPathInfo) {
        // Painting directly, not using painterpath
        const QCRhiUncachedPathDrawArgs &pti = uncachedPathInfo.value();

        const bool isConvex = (pti.pathsCount == 1 && pti.paths.first().isConvex);
        if (isConvex) {
            call->type = CallConvexFill;
            call->triangleCount = 0;
        }

        int indexCount;
        int vertsCount = maxVertCount(pti.paths, pti.pathsCount, &indexCount) + call->triangleCount;
        // Note that it includes the fill quad (4 vertices unless convex) in vertsCount, and the return
        // value is exactly where those vertices start.
        vertOffset = transferFillGeom(call, vertsCount, ctx.vertices.constData(), indexCount,
                                      pti.pathsCount, pti.paths.constData());
        if (customPriv) {
            customInfo.toLocal = state.transform.inverted();
            customInfo.bounds = state.transform.isIdentity()
                    ? boundsRect(bounds)
                    : localBounds(ctx.points.constData(), ctx.pointsCount, customInfo.toLocal);
        }

    } else if (cachedPathInfo) {
        // Using a pathGroup. The geometry for this is only there in
        // ctx.vertices if the engine decided there was a cache miss
        // (pti.updateData is valid in that case, it's nullopt on a hit)

        const QCRhiCachedPathDrawArgs &pti = cachedPathInfo.value();

        // transform is applied in the vertex shader
        updateVertUniforms(call, pti.pathTransform);

        QCRhiCachedPathGroup *cpg = &rhiCtx->cachedPathGroups[pti.pathGroup];
        QCRhiCachedPath *cp = &cpg->cachedPaths[QCanvasPathPrivate::get(pti.canvasPath)->serialNumber];
        const QCCachedPathFillProperties fillProps = fillCacheProps(state, fillRule);
        if (isTransient(fillProps) && !cp->fill.contains(fillProps)) {
            removeUnusedTransientData(&cp->fill, fillProps, rhiCtx->frameCount, cpg,
                                      [](const QCRhiCachedPathFillData &d) { return d.paths.count(); });
        }
        QCRhiCachedPathFillData *cpf = &cp->fill[fillProps];
        cpf->lastUsedFrame = rhiCtx->frameCount;

        if (pti.updateData.has_value()) {
            // The cached vertex data in cp is stale. Update it from ctx.vertices.

            cpg->remove(*cpf, rhiCtx->frameCount);
            cpf->version = QCRhiCachedPathVersion::of(QCanvasPathPrivate::get(pti.canvasPath));
            cpf->isConvex = (pti.updateData->pathsCount == 1 && pti.updateData->paths.first().isConvex);
            const int triangleCount = cpf->isConvex ? 0 : call->triangleCount;

            int vertsCount = maxVertCount(pti.updateData->paths, pti.updateData->pathsCount, &cpf->indexCount) + triangleCount;

            // As on the uncached path, vertsCount, and so cpf->verts,
            // includes the space for the fill quad (4 vertices unless convex),
            // even though that is isn't in ctx.vertices.
            cpg->cachedVertexDataBytes -= cpf->verts.size() * sizeof(QCVertex);
            cpf->verts.resize(vertsCount);
            cpg->cachedVertexDataBytes += cpf->verts.size() * sizeof(QCVertex);

            cpg->totalSubpathCount -= cpf->paths.count();
            cpf->paths.resize(pti.updateData->pathsCount);
            cpg->totalSubpathCount += cpf->paths.count();

            // The section for this path fill in the buffer will be laid out as:
            //   <fill_vertices_subpath_0> [<fill_vertices_subpath_1> ...] [<antialiasing strips>] <fill quad>
            vertOffset = 0;
            for (int i = 0; i < pti.updateData->pathsCount; ++i) {
                QCRHIPath *cachedFillInfo = &cpf->paths[i];
                memset(cachedFillInfo, 0, sizeof(QCRHIPath));
                const QCPath *preparedPath = &pti.updateData->paths.at(i);
                const int fillCount = preparedPath->fillCount;
                if (fillCount > 2) {
                    cachedFillInfo->fillOffset = vertOffset;
                    cachedFillInfo->fillCount = fillCount;
                    const auto *vertices = &ctx.vertices;
                    memcpy(&cpf->verts[vertOffset], &vertices->at(preparedPath->fillOffset), sizeof(QCVertex) * fillCount);
                    vertOffset += fillCount;
                }
            }
            cpf->stripOffset = vertOffset;
            cpf->stripCount = copyStrips(cpf->verts.data() + vertOffset, ctx.vertices.constData(),
                                         pti.updateData->paths.constData(), pti.updateData->pathsCount,
                                         &cpf->stripTriangleCount);
            vertOffset += cpf->stripCount;

            cpf->bounds = boundsRect(bounds);
            if (!cpf->isConvex) {
                QCVertex *quad = &cpf->verts[vertOffset];
                setVert(&quad[0], bounds.width(), bounds.height(), 0.5f, 1.0f);
                setVert(&quad[1], bounds.width(), bounds.y(), 0.5f, 1.0f);
                setVert(&quad[2], bounds.x(), bounds.height(), 0.5f, 1.0f);
                setVert(&quad[3], bounds.x(), bounds.y(), 0.5f, 1.0f);
            }

            cpf->entryId = cpg->addFill(*cpf);
        }

        if (cpf->isConvex) {
            call->type = CallConvexFill;
            call->triangleCount = 0;
        } else {
            call->triangleOffset = cpf->verts.count() - FILL_QUAD_VERTEX_COUNT; // offset by the place of the entry
        }

        customInfo.bounds = cpf->bounds;
        call->pathGroup = pti.pathGroup;
        call->pathGroupEntryId = cpf->entryId;
        call->mirrored = state.transform.determinant() < 0.0;
        call->indexCount = cpf->indexCount;
        call->indexOffset = 0; // offset by the place of the entry
        call->stripOffset = cpf->stripOffset; // adjusted like triangleOffset
        call->stripCount = cpf->stripCount;
        call->stripTriangleCount = cpf->stripTriangleCount;
    }

    // Setup uniforms for draw calls
    if (call->type == CallFill) {
        if (uncachedPathInfo) {
            // Update fill quad
            call->triangleOffset = vertOffset;
            QCVertex *quad = &rhiCtx->verts[call->triangleOffset];
            setVert(&quad[0], bounds.width(), bounds.height(), 0.5f, 1.0f);
            setVert(&quad[1], bounds.width(), bounds.y(), 0.5f, 1.0f);
            setVert(&quad[2], bounds.x(), bounds.height(), 0.5f, 1.0f);
            setVert(&quad[3], bounds.x(), bounds.y(), 0.5f, 1.0f);
        }

        call->commonUniformBufferOffset = allocCommonUniforms(call, 2);
        if (customPriv) {
            // A custom vertex shader is used also for the stencil pass, so
            // that it produces the same geometry in both. Without one, the
            // stencil pass uses the built-in shaders, see pipeline().
            QCanvasCustomBrushPrivate::CommonUniforms *stencilFrag
                    = customUniformPtr(call->commonUniformBufferOffset);
            prepareCustomPaint(stencilFrag, paint, customPriv, state, aa, aa, -1.0f,
                               -1.0f, -1.0f, customInfo, pointTransform);
            stencilFrag->type = ShaderStencilFill;
            prepareCustomPaint(customUniformPtr(call->commonUniformBufferOffset + commonUniformSlotSize(call)),
                               paint, customPriv, state, aa, aa, -1.0f,
                               -1.0f, -1.0f, customInfo, pointTransform);
        } else {
            // Simple shader for stencil
            QCRHICommonUniforms* frag = uniformPtr(call->commonUniformBufferOffset);
            memset((void*)frag, 0, sizeof(*frag));
            frag->strokeThr = -1.0f;
            frag->type = ShaderStencilFill;
            // Fill shader
            preparePaint(uniformPtr(call->commonUniformBufferOffset + commonUniformSlotSize(call)),
                         paint, state, aa, aa, -1.0f, -1.0f, -1.0f, pointTransform);
        }
    } else {
        // CallConvexFill
        // Fill shader
        call->commonUniformBufferOffset = allocCommonUniforms(call, 1);
        if (customPriv) {
            prepareCustomPaint(customUniformPtr(call->commonUniformBufferOffset),
                               paint, customPriv, state, aa, aa, -1.0f,
                               -1.0f, -1.0f, customInfo, pointTransform);
        } else {
            preparePaint(uniformPtr(call->commonUniformBufferOffset),
                         paint, state, aa, aa, -1.0f, -1.0f, -1.0f, pointTransform);
        }
    }
}

// Adds the provided stroke path geometry into rhiCtx->verts and sets up the
// draw call.
void QCPainterRhiRenderer::transferStrokeGeom(QCRHICall *call,
                                              int vertexCount, const QCVertex *vertices,
                                              const QCStrokeFrame *distances,
                                              int pathCount, const QCPath *pathInfos)
{
    int vertOffset = allocVerts(vertexCount);
    if (distances) {
        // Only for the calls using them, see strokeInputBases()
        call->distanceOffset = rhiCtx->strokeDistancesCount;
        rhiCtx->strokeDistancesCount += vertexCount;
        if (rhiCtx->strokeDistances.size() < rhiCtx->strokeDistancesCount)
            rhiCtx->strokeDistances.resize(rhiCtx->strokeDistancesCount);
    }

    call->stripOffset = vertOffset;
    call->stripCount = copyStrips(rhiCtx->verts.data() + vertOffset, vertices, pathInfos, pathCount,
                                  &call->stripTriangleCount);
    if (distances) {
        int unusedTriangleCount;
        copyStrips(rhiCtx->strokeDistances.data() + call->distanceOffset, distances, pathInfos,
                   pathCount, &unusedTriangleCount);
    }
}

void QCPainterRhiRenderer::renderStroke(const QCPaint &paint, const QCState &state,
                                        float strokeWidth,
                                        std::optional<QCRhiUncachedPathDrawArgs> uncachedPathInfo,
                                        std::optional<QCRhiCachedPathDrawArgs> cachedPathInfo)
{
    // The points of cached paths are not transformed, the vertex shader does it
    const QTransform *pointTransform = cachedPathInfo ? &cachedPathInfo->pathTransform : nullptr;

    const QCanvasCustomBrushPrivate *customStrokePriv = customBrushPrivate(state.customStroke);
    if (customStrokePriv && !isDrawable(customStrokePriv))
        return;

    QCRHICall *call = allocCall();
    auto &ctx = m_e->ctx;
    const bool aaEnabled = testFlag(QCPainterRhiRenderer::Antialiasing) && state.antialias > 0;
    const float aa = aaEnabled ? state.antialias : 0.0f;
    call->type = CallStroke;
    call->renderFlags = rhiCtx->flags;
    call->renderFlags.setFlag(QCPainterRhiRenderer::Antialiasing, aaEnabled);

    QCRhiCustomPaintInfo customInfo;
    customInfo.drawType = QCanvasCustomBrushPrivate::DrawStroke;
    customInfo.strokeWidth = state.strokeWidth;
    if (customStrokePriv)
        setupCustomCall(call, customStrokePriv);
    const bool usesStrokeDistance = call->program && call->program->usesStrokeDistance();
    Q_ASSERT(!uncachedPathInfo || ctx.strokeData >= strokeDataNeeded(state));
    call->image = paint.imageId;
    call->blendFunc = blendCompositeOperation(state.compositeOperation, state.blendEnable);
    const QRectF clipRect = state.clip.rect;
    call->scissor.setScissor(clipRect.x(), clipRect.y(), clipRect.width(), clipRect.height());

    Q_ASSERT((uncachedPathInfo || cachedPathInfo) && !(uncachedPathInfo && cachedPathInfo));

    if (uncachedPathInfo) {
        // Painting directly, not using painterpath
        const QCRhiUncachedPathDrawArgs &pti = uncachedPathInfo.value();

        const int vertsCount = maxVertCount(pti.paths, pti.pathsCount);

        transferStrokeGeom(call, vertsCount, ctx.vertices.constData(),
                           usesStrokeDistance ? ctx.strokeDistances.constData() : nullptr,
                           pti.pathsCount, pti.paths.constData());
        if (customStrokePriv) {
            customInfo.toLocal = state.transform.inverted();
            const float margin = localHalfWidth(strokeWidth, state.transform);
            customInfo.bounds = state.transform.isIdentity()
                    ? boundsRect(ctx.bounds, margin)
                    : localBounds(ctx.points.constData(), ctx.pointsCount, customInfo.toLocal,
                                  margin);
        }

    } else if (cachedPathInfo) {
        // Using a pathGroup. The geometry for this is only there in
        // ctx.vertices if the engine decided there was a cache miss
        // (pti.updateData is valid in that case, it's nullopt on a hit)

        const QCRhiCachedPathDrawArgs &pti = cachedPathInfo.value();

        // transform is applied in the vertex shader
        updateVertUniforms(call, pti.pathTransform);

        QCRhiCachedPathGroup *cpg = &rhiCtx->cachedPathGroups[pti.pathGroup];
        QCRhiCachedPath *cp = &cpg->cachedPaths[QCanvasPathPrivate::get(pti.canvasPath)->serialNumber];
        const QCCachedPathStrokeProperties strokeProps = strokeCacheProps(state);
        if (isTransient(strokeProps) && !cp->stroke.contains(strokeProps)) {
            removeUnusedTransientData(&cp->stroke, strokeProps, rhiCtx->frameCount, cpg,
                                      [](const QCRhiCachedPathStrokeData &d) { return d.subpathCount; });
        }
        QCRhiCachedPathStrokeData *cps = &cp->stroke[strokeProps];
        cps->lastUsedFrame = rhiCtx->frameCount;

        if (pti.updateData.has_value()) {
            // The cached vertex data in cp is stale. Update it from ctx.vertices.

            // The earlier calls of the frame keep drawing the old data
            cpg->remove(*cps, rhiCtx->frameCount);
            cps->version = QCRhiCachedPathVersion::of(QCanvasPathPrivate::get(pti.canvasPath));

            const int vertsCount = maxVertCount(pti.updateData->paths, pti.updateData->pathsCount);

            Q_ASSERT(ctx.strokeData >= strokeDataNeeded(state));
            cps->strokeData = ctx.strokeData;
            cpg->cachedVertexDataBytes -= cachedDataBytes(*cps);
            cps->verts.resize(vertsCount);
            cps->distances.resize(cps->strokeData != QCStrokeData::None ? vertsCount : 0);
            cpg->cachedVertexDataBytes += cachedDataBytes(*cps);

            // The bounds are in the units of the points
            cps->bounds = boundsRect(ctx.bounds, localHalfWidth(strokeWidth, state.transform));
            cpg->totalSubpathCount -= cps->subpathCount;
            cps->subpathCount = pti.updateData->pathsCount;
            cpg->totalSubpathCount += cps->subpathCount;

            const QCPath *preparedPaths = pti.updateData->paths.constData();
            cps->stripCount = copyStrips(cps->verts.data(), ctx.vertices.constData(),
                                         preparedPaths, pti.updateData->pathsCount,
                                         &cps->stripTriangleCount);
            if (cps->strokeData != QCStrokeData::None) {
                int unusedTriangleCount;
                copyStrips(cps->distances.data(), ctx.strokeDistances.constData(),
                           preparedPaths, pti.updateData->pathsCount, &unusedTriangleCount);
            }

            cps->entryId = cpg->addStroke(*cps);
        }
        if (usesStrokeDistance)
            cpg->usesStrokeDistances = true;

        customInfo.bounds = cps->bounds;
        call->pathGroup = pti.pathGroup;
        call->pathGroupEntryId = cps->entryId;
        call->mirrored = state.transform.determinant() < 0.0;
        call->stripOffset = 0; // offset by the place of the entry
        call->stripCount = cps->stripCount;
        call->stripTriangleCount = cps->stripTriangleCount;
    }

    if (rhiCtx->flags & QCPainterRhiRenderer::StencilStrokes) {
        call->commonUniformBufferOffset = allocCommonUniforms(call, 2);
        if (customStrokePriv) {
            prepareCustomPaint(customUniformPtr(call->commonUniformBufferOffset),
                               paint, customStrokePriv, state, strokeWidth, aa, -1.0f,
                               -1.0f, -1.0f, customInfo, pointTransform);
            prepareCustomPaint(customUniformPtr(call->commonUniformBufferOffset + commonUniformSlotSize(call)),
                               paint, customStrokePriv, state, strokeWidth, aa, 1.0f - 0.5f/255.0f,
                               -1.0f, -1.0f, customInfo, pointTransform);
        } else {
            preparePaint(uniformPtr(call->commonUniformBufferOffset),
                         paint, state, strokeWidth, aa, -1.0f,
                         -1.0f, -1.0f, pointTransform);
            preparePaint(uniformPtr(call->commonUniformBufferOffset + commonUniformSlotSize(call)),
                         paint, state, strokeWidth, aa, 1.0f - 0.5f/255.0f,
                         -1.0f, -1.0f, pointTransform);
        }
    } else {
        call->commonUniformBufferOffset = allocCommonUniforms(call, 1);
        if (customStrokePriv) {
            prepareCustomPaint(customUniformPtr(call->commonUniformBufferOffset),
                               paint, customStrokePriv, state, strokeWidth, aa, -1.0f,
                               -1.0f, -1.0f, customInfo, pointTransform);
        } else {
            preparePaint(uniformPtr(call->commonUniformBufferOffset),
                         paint, state, strokeWidth, aa, -1.0f,
                         -1.0f, -1.0f, pointTransform);
        }
    }
}

#ifndef QCPAINTER_DISABLE_TEXT_SUPPORT

// Fill direct text with a normal brush, or color (emoji) glyphs when
// colorGlyphs is true.
void QCPainterRhiRenderer::renderTextFill(
    const QCPaint &paint,
    const QCState &state,
    const QCRhiDistanceFieldGlyphCache::VertexList &verts,
    const QCRhiDistanceFieldGlyphCache::IndexList &indices,
    bool colorGlyphs)
{
    QCRHICall *call = allocCall();
    auto &ctx = m_e->ctx;

    call->type = CallText;
    // Text uses own AA, so disable stroke antialiasing.
    call->renderFlags = rhiCtx->flags;
    call->renderFlags &= ~RenderFlag::Antialiasing;
    // Color glyphs sample their own RGBA atlas (bound as the font texture) and
    // ignore the paint's brush image; monochrome glyphs are tinted by paint.
    call->image = colorGlyphs ? 0 : paint.imageId;
    call->font = colorGlyphs ? ctx.colorFontId : ctx.fontId;
    call->blendFunc = blendCompositeOperation(state.compositeOperation, state.blendEnable);
    const QRectF clipRect = state.clip.rect;
    call->scissor.setScissor(clipRect.x(), clipRect.y(), clipRect.width(), clipRect.height());

    // Allocate vertices for all the paths.
    const int vertsCount = int(verts.size());
    call->triangleOffset = allocVerts(vertsCount);
    call->triangleCount = vertsCount;

    memcpy(&rhiCtx->verts[call->triangleOffset], verts.data(), sizeof(QCVertex) * vertsCount);

    // Allocate indices
    const int indicesCount = int(indices.size());
    call->indexOffset = allocIndices(indicesCount);
    call->indexCount = indicesCount;

    if (rhiCtx->rhi->isFeatureSupported(QRhi::BaseVertex)) {
        memcpy(&rhiCtx->indices[call->indexOffset],
               indices.data(),
               sizeof(uint32_t) * indicesCount);
    } else {
        const uint32_t *idxSrc = indices.data();
        uint32_t *idxDst = &rhiCtx->indices[call->indexOffset];
        for (int idx = 0; idx < indicesCount; ++idx) {
            *idxDst++ = *idxSrc + call->triangleOffset;
            ++idxSrc;
        }
        call->textTriangleOffsetBakedInToIndices = true;
    }

    // Fill shader
    call->commonUniformBufferOffset = allocCommonUniforms(call, 1);
    auto frag = uniformPtr(call->commonUniformBufferOffset);
    const float aa = 1.0f;
    if (colorGlyphs) {
        // Color glyphs carry their own colors, so the paint is ignored: use a
        // neutral paint and flag the shader to sample the atlas directly.
        QCPaint p = {};
        p.alpha = state.alpha;
        preparePaint(frag, p, state, 1.0f, aa, -1.0f, -1.0f, -1.0f);
        frag->type = ShaderColorGlyph;
    } else {
        preparePaint(frag, paint, state, 1.0f, aa, -1.0f, ctx.fontAlphaMin, ctx.fontAlphaMax);
    }
}

// Fill direct text with a custom brush
void QCPainterRhiRenderer::renderTextFillCustom(
        const QCPaint &paint,
        const QCState &state,
        const QCanvasCustomBrushPrivate *customBrushPriv,
        const QCRhiDistanceFieldGlyphCache::VertexList &verts,
        const QCRhiDistanceFieldGlyphCache::IndexList &indices)
{
    Q_ASSERT(customBrushPriv);
    if (!isDrawable(customBrushPriv))
        return;

    QCRHICall *call = allocCall();
    auto &ctx = m_e->ctx;

    call->type = CallText;
    // Text uses own AA, so disable stroke antialiasing.
    call->renderFlags = rhiCtx->flags;
    call->renderFlags &= ~RenderFlag::Antialiasing;
    call->image = paint.imageId;
    call->font = ctx.fontId;
    setupCustomCall(call, customBrushPriv);
    call->blendFunc = blendCompositeOperation(state.compositeOperation, state.blendEnable);
    const QRectF clipRect = state.clip.rect;
    call->scissor.setScissor(clipRect.x(), clipRect.y(), clipRect.width(), clipRect.height());

    // Allocate vertices for all the paths.
    const int vertsCount = int(verts.size());
    call->triangleOffset = allocVerts(vertsCount);
    call->triangleCount = vertsCount;

    memcpy(&rhiCtx->verts[call->triangleOffset], verts.data(), sizeof(QCVertex) * vertsCount);

    // Allocate indices
    const int indicesCount = int(indices.size());
    call->indexOffset = allocIndices(indicesCount);
    call->indexCount = indicesCount;

    if (rhiCtx->rhi->isFeatureSupported(QRhi::BaseVertex)) {
        memcpy(&rhiCtx->indices[call->indexOffset],
               indices.data(),
               sizeof(uint32_t) * indicesCount);
    } else {
        const uint32_t *idxSrc = indices.data();
        uint32_t *idxDst = &rhiCtx->indices[call->indexOffset];
        for (int idx = 0; idx < indicesCount; ++idx) {
            *idxDst++ = *idxSrc + call->triangleOffset;
            ++idxSrc;
        }
        call->textTriangleOffsetBakedInToIndices = true;
    }

    // Bounds of the glyph quads
    QCRhiCustomPaintInfo customInfo;
    customInfo.drawType = QCanvasCustomBrushPrivate::DrawText;
    // The glyph quads are transformed
    customInfo.toLocal = state.transform.inverted();
    customInfo.bounds = localBounds(verts.data(), vertsCount, customInfo.toLocal);

    // Fill shader
    call->commonUniformBufferOffset = allocCommonUniforms(call, 1);
    auto frag = customUniformPtr(call->commonUniformBufferOffset);
    const float aa = 1.0f;
    prepareCustomPaint(frag, paint, customBrushPriv, state, 0.1f, aa, -1.0f,
                       ctx.fontAlphaMin, ctx.fontAlphaMax, customInfo);
}

#endif

void QCPainterRhiRenderer::beginPrepare(QRhiCommandBuffer *cb,
                                        QRhiRenderTarget *rt,
                                        float devicePixelRatio)
{
    rhiCtx->cb = cb;
    rhiCtx->rt = rt;
    rhiCtx->dpr = qFuzzyIsNull(devicePixelRatio) ? rt->devicePixelRatio() : devicePixelRatio;
    rhiCtx->frameTimeNs = QCanvasShaderClock::nowNs();

    resetForPass();
}

// Keeps program and its pipelines while it is used. The program cache gives
// the same program, with the same id, to the brushes created with the same
// shaders meanwhile, so those reuse the pipelines.
void QCPainterRhiRenderer::useProgram(const std::shared_ptr<const QCanvasShaderProgram> &program)
{
    QCRHIContext::CustomProgram &p = rhiCtx->customPrograms[program->id()];
    if (!p.program)
        p.program = program;
    p.lastUsedFrame = rhiCtx->frameCount;
}

// Releases the resource bindings and pipelines of the custom shader programs
// that have not been used for QC_PROGRAM_IDLE_FRAMES frames.
void QCPainterRhiRenderer::releaseIdlePrograms()
{
    if (rhiCtx->customPrograms.isEmpty())
        return;
    // The unused call slots would keep their programs alive
    for (int i = rhiCtx->callsCount; i < rhiCtx->calls.size(); ++i)
        rhiCtx->calls[i].program.reset();
    for (auto it = rhiCtx->customPrograms.begin(); it != rhiCtx->customPrograms.end(); ) {
        if (rhiCtx->frameCount - it->lastUsedFrame <= QC_PROGRAM_IDLE_FRAMES) {
            ++it;
            continue;
        }
        const quint32 id = it.key();
        for (auto s = rhiCtx->srbs.begin(); s != rhiCtx->srbs.end(); ) {
            if (s.key().programId == id) {
                if (*s)
                    (*s)->deleteLater();
                s = rhiCtx->srbs.erase(s);
            } else {
                ++s;
            }
        }
        for (auto p = rhiCtx->pipelines.begin(); p != rhiCtx->pipelines.end(); ) {
            if (p.key().state.customProgramId == id) {
                if (*p)
                    (*p)->deleteLater();
                p = rhiCtx->pipelines.erase(p);
            } else {
                ++p;
            }
        }
        it = rhiCtx->customPrograms.erase(it);
    }
}

/*
    Sets up pipelines for the calls. Complex rendering requires multiple pipelines per call.

    Non-convex antialiased fills use the stencil buffer to make sure that each pixel is only
    touched once. This requires care when also using the stencil buffer for clipping.
    In that case, stencil clipping is using the high bit (0x80). The lower 7 bits are used for
    the winding fill algorithm.
    Step 1: Drawing shapes into the stencil buffer.
        The read mask and the stencil reference value are both set to 0x80, so that only
        pixels inside the clip region are changed. The write mask is set to 0x7F. This
        makes the winding algoritm work, incrementing the stencil value for normal path
        segments, and decrementing for "holes" in the shape.
    Step 2: Draw anti-aliased pixels
        These are drawn outside of the shape filled by the winding algorithm, which would
        mean stencil value 0 if we didn't have stencil clipping. That translates to a
        stencil value of exactly 0x80 in this case, which is handled by setting the
        stencil reference to 0x80.
    Step 3: Fill the interior and reset the stencil buffer
        In the non-clipping case, this is done by rendering a quad that simultaneously
        fills the color buffer where the stencil is non-zero, and clears the stencil buffer.
        In the stencil clipping case, this does seem difficult at first, since this means we
        need to fill where the stencil is any value except 0x00 or 0x80, and at the same time
        we have to set the stencil buffer to 0x80 where the stencil buffer is not equal to 0x00.
        The stencil operations only support comparisons with one reference value, and we can
        only write zero or the reference value to the stencil buffer.
        Fortunately, we know that step one only changed stencil buffer pixels that were inside
        the clip region. This means that we can fulfil all the requirements by setting the read
        and write masks to 0x7F, since any stencil pixel where (value & 0x7F) is non-zero will
        always have the 0x80 bit set.

    CallStroke with StencilStrokes (i.e. setHighQualityStroking) set also uses the
    stencil buffer:
    (Step 1 is used for non-high-quality stroking.)
    Step 2: Fill the interior of the stroke, and increment the stencil value
        When clipping, only where 0x80 bit is set, and only write to 0x7F
    Step 3: Draw the anti-aliased edges where stencil is not incremented
        When clipping, compare to 0x80
    Step 4: Reset the stencil buffer
        When clipping, only lowest 7 bits

    CallStencilClip does:
    - If stencil clipping is not active and simplePathFill is true (because we're rendering a QRegion)
      Step 1: set the stencil to 0x80. (ref 0x80)
    - If stencil clipping is active and simplePathFill is true, intersect by
      Step 1: Increment the stencil buffer if it is equal to 0x80 (ref 0x80)
      Step 2: Draw a full-screen quad that changes 0x80 to 0x00, and 0x81 to 0x80 (ref 0x80)
    - If FillMode is Winding and stencil clipping is not active
      Step 1: Render path with front-facing increment and back-facing decrement
      Step 2: Draw a full-screen quad that changes non-zero to 0x80 (ref 0x80, read mask 0x7F)
    - If FillMode is Winding and stencil clipping is active
      Step 1: Render path with front-facing increment and back-facing decrement
         only where high bit already set. This means read mask 0x80 and write mask 0x7F,
         and reference 0x80
      Step 2: Draw a full-screen quad that changes 0x80 to zero and anything above 0x80 to 0x80
    - If FillMode is EvenOdd and stencil clipping is not active
      Step 1: render path changing 0x00 to 0x80 and 0x00 to 0x80, i.e. read/write mask 0x80 and
         stencil op invert.
    - If FillMode is EvenOdd and stencil clipping is active
      Step 1: render path changing 0x80 to 0xC0 and 0xC0 to 0x80, i.e. reference 0x80, read mask
         0x80, write 0x40, and stencil op invert
      Step 2: Draw a full-screen quad that changes 0x80 to zero and 0xC0 to 0x80 (i.e. greater
         than 0x80 -> 0x80)
*/

// The indices of the fill triangles of an entry, after its vertices are placed
static void writeFillIndices(uint32_t *dst, const QCRhiGroupFillEntry &e)
{
    const uint32_t base = uint32_t(e.vertexOffset);
    for (const QCRHIPath &path : e.paths) {
        for (int j = 2; j < path.fillCount; j++) {
            *dst++ = base + path.fillOffset;
            *dst++ = base + path.fillOffset + j - 1;
            *dst++ = base + path.fillOffset + j;
        }
    }
}

// Makes a buffer for a path group, or returns null when it fails
static QRhiBuffer *newGroupBuffer(QRhi *rhi, QRhiBuffer::UsageFlags usage, quint32 size, int group,
                                  const char *kind)
{
    QRhiBuffer *buf = rhi->newBuffer(QRhiBuffer::Static, usage, size);
    buf->setName(QByteArrayLiteral("qc path group ") + QByteArray::number(group) + ' ' + kind);
    if (!buf->create()) {
        qWarning("Failed to create path group %s buffer", kind);
        delete buf;
        return nullptr;
    }
    return buf;
}

// Places the new entries of path group cpg in its buffers and uploads only
// their data. When an entry doesn't fit, or a buffer is missing, the buffer is
// made again, twice the size of all the entries, with all of them.
bool QCPainterRhiRenderer::updatePathGroupBuffers(int group, QCRhiCachedPathGroup *cpg,
                                                  QRhiResourceUpdateBatch *u)
{
    // Place the new entries first, so that nothing is uploaded into a buffer
    // that is then made again
    bool rebuildFills = !cpg->fillEntries.isEmpty() && !cpg->fillVertices.buf;
    for (quint64 id : std::as_const(cpg->pendingFills)) {
        auto it = cpg->fillEntries.find(id);
        if (rebuildFills || it == cpg->fillEntries.end())
            continue;
        const qint64 v = cpg->fillVertices.alloc(it->verts.size());
        const qint64 i = v >= 0 ? cpg->fillIndices.alloc(it->indexCount) : -1;
        if (i < 0) {
            if (v >= 0)
                cpg->fillVertices.release(v, it->verts.size());
            rebuildFills = true;
            continue;
        }
        it->vertexOffset = v;
        it->indexOffset = i;
    }
    // The distances once a brush uses them
    bool rebuildStrokes = !cpg->strokeEntries.isEmpty() && !cpg->strokeVertices.buf;
    bool rebuildDistances = cpg->usesStrokeDistances && !cpg->strokeDistances.buf;
    for (quint64 id : std::as_const(cpg->pendingStrokes)) {
        auto it = cpg->strokeEntries.find(id);
        if (it == cpg->strokeEntries.end())
            continue;
        if (!rebuildStrokes) {
            it->vertexOffset = cpg->strokeVertices.alloc(it->verts.size());
            rebuildStrokes = it->vertexOffset < 0;
        }
        if (cpg->strokeDistances.buf && !rebuildDistances && !it->distances.isEmpty()) {
            it->distanceOffset = cpg->strokeDistances.alloc(it->distances.size());
            rebuildDistances = it->distanceOffset < 0;
        }
    }

    // Make all the new buffers before replacing any, so that a failure leaves
    // the group as it was, to try again in the next pass
    struct Replacement {
        QCRhiGroupBuffer *target;
        quint32 count; // of all the entries
        quint32 elementSize;
        QRhiBuffer::UsageFlags usage;
        const char *kind;
        QRhiBuffer *buf = nullptr;
    };
    QVarLengthArray<Replacement, 4> replacements;
    quint32 fillVertexCount = 0;
    quint32 fillIndexCount = 0;
    quint32 strokeVertexCount = 0;
    quint32 distanceCount = 0;
    if (rebuildFills) {
        for (const QCRhiGroupFillEntry &e : std::as_const(cpg->fillEntries)) {
            fillVertexCount += e.verts.size();
            fillIndexCount += e.indexCount;
        }
        replacements.append({ &cpg->fillVertices, fillVertexCount, sizeof(QCVertex),
                              QRhiBuffer::VertexBuffer, "fill vbuf" });
        replacements.append({ &cpg->fillIndices, fillIndexCount, sizeof(uint32_t),
                              QRhiBuffer::IndexBuffer, "fill ibuf" });
    }
    if (rebuildStrokes) {
        for (const QCRhiGroupStrokeEntry &e : std::as_const(cpg->strokeEntries))
            strokeVertexCount += e.verts.size();
        replacements.append({ &cpg->strokeVertices, strokeVertexCount, sizeof(QCVertex),
                              QRhiBuffer::VertexBuffer, "stroke vbuf" });
    }
    if (rebuildDistances) {
        for (const QCRhiGroupStrokeEntry &e : std::as_const(cpg->strokeEntries))
            distanceCount += e.distances.size();
        replacements.append({ &cpg->strokeDistances, distanceCount, sizeof(QCStrokeFrame),
                              QRhiBuffer::VertexBuffer, "stroke dbuf" });
    }
    constexpr quint32 minBytes = 16384;
    for (Replacement &r : replacements) {
        const quint32 capacity = std::max(minBytes / r.elementSize, r.count * 2);
        r.buf = newGroupBuffer(rhiCtx->rhi, r.usage, capacity * r.elementSize, group, r.kind);
        if (!r.buf) {
            for (const Replacement &made : std::as_const(replacements))
                delete made.buf;
            cpg->unplacePending();
            return false;
        }
    }
    for (const Replacement &r : std::as_const(replacements))
        r.target->replace(r.buf, r.buf->size() / r.elementSize);

    auto upload = [&](QRhiBuffer *buf, size_t offset, size_t size, const void *data) {
        if (size > 0) {
            u->uploadStaticBuffer(buf, quint32(offset), quint32(size), data);
            logPathGroupUploadSize += int(size);
        }
    };
    auto uploadAll = [&](QRhiBuffer *buf, QByteArray data) {
        logPathGroupUploadSize += int(data.size());
        u->uploadStaticBuffer(buf, 0, std::move(data));
    };

    // Fills
    if (rebuildFills) {
        QByteArray vertexData(fillVertexCount * sizeof(QCVertex), Qt::Uninitialized);
        QByteArray indexData(fillIndexCount * sizeof(uint32_t), Qt::Uninitialized);
        for (QCRhiGroupFillEntry &e : cpg->fillEntries) {
            e.vertexOffset = cpg->fillVertices.alloc(e.verts.size());
            e.indexOffset = cpg->fillIndices.alloc(e.indexCount);
            memcpy(vertexData.data() + e.vertexOffset * sizeof(QCVertex), e.verts.constData(),
                   e.verts.size() * sizeof(QCVertex));
            writeFillIndices(reinterpret_cast<uint32_t *>(indexData.data()) + e.indexOffset, e);
        }
        uploadAll(cpg->fillVertices.buf, std::move(vertexData));
        uploadAll(cpg->fillIndices.buf, std::move(indexData));
        ++logPathGroupRebuildCount;
    } else {
        for (quint64 id : std::as_const(cpg->pendingFills)) {
            auto it = cpg->fillEntries.constFind(id);
            if (it == cpg->fillEntries.cend())
                continue;
            upload(cpg->fillVertices.buf, it->vertexOffset * sizeof(QCVertex),
                   it->verts.size() * sizeof(QCVertex), it->verts.constData());
            QVarLengthArray<uint32_t, 256> indices(it->indexCount);
            writeFillIndices(indices.data(), *it);
            upload(cpg->fillIndices.buf, it->indexOffset * sizeof(uint32_t),
                   it->indexCount * sizeof(uint32_t), indices.constData());
        }
    }

    // Strokes
    if (rebuildStrokes) {
        QByteArray vertexData(strokeVertexCount * sizeof(QCVertex), Qt::Uninitialized);
        for (QCRhiGroupStrokeEntry &e : cpg->strokeEntries) {
            e.vertexOffset = cpg->strokeVertices.alloc(e.verts.size());
            memcpy(vertexData.data() + e.vertexOffset * sizeof(QCVertex), e.verts.constData(),
                   e.verts.size() * sizeof(QCVertex));
        }
        uploadAll(cpg->strokeVertices.buf, std::move(vertexData));
        ++logPathGroupRebuildCount;
    }
    if (rebuildDistances) {
        QByteArray distanceData(distanceCount * sizeof(QCStrokeFrame), Qt::Uninitialized);
        for (QCRhiGroupStrokeEntry &e : cpg->strokeEntries) {
            e.distanceOffset = e.distances.isEmpty() ? -1 : cpg->strokeDistances.alloc(e.distances.size());
            if (e.distanceOffset >= 0) {
                memcpy(distanceData.data() + e.distanceOffset * sizeof(QCStrokeFrame),
                       e.distances.constData(), e.distances.size() * sizeof(QCStrokeFrame));
            }
        }
        uploadAll(cpg->strokeDistances.buf, std::move(distanceData));
        ++logPathGroupRebuildCount;
    }
    if (!rebuildStrokes || !rebuildDistances) {
        for (quint64 id : std::as_const(cpg->pendingStrokes)) {
            auto it = cpg->strokeEntries.constFind(id);
            if (it == cpg->strokeEntries.cend())
                continue;
            if (!rebuildStrokes) {
                upload(cpg->strokeVertices.buf, it->vertexOffset * sizeof(QCVertex),
                       it->verts.size() * sizeof(QCVertex), it->verts.constData());
            }
            if (!rebuildDistances && it->distanceOffset >= 0) {
                upload(cpg->strokeDistances.buf, it->distanceOffset * sizeof(QCStrokeFrame),
                       it->distances.size() * sizeof(QCStrokeFrame), it->distances.constData());
            }
        }
    }
    cpg->pendingFills.clear();
    cpg->pendingStrokes.clear();
    return true;
}

// Whether the fills and texts of brushes using the stroke inputs read them
// from one instance. Not with OpenGL, where the Android emulator kept reading
// one instance also in the strokes drawn after such a fill.
static bool constantStrokeInputs(QRhi *rhi)
{
    return rhi->isFeatureSupported(QRhi::Instancing) && rhi->backend() != QRhi::OpenGLES2;
}

void QCPainterRhiRenderer::endPrepare()
{
    rhiCtx->cb->debugMarkBegin("QCanvasPainter prep"_ba);
    releaseIdlePrograms();
    if (rhiCtx->callsCount > 0) {
        QRhiResourceUpdateBatch *u = resourceUpdateBatch();
#ifndef QCPAINTER_DISABLE_TEXT_SUPPORT
        rhiCtx->fontCache->commitResourceUpdates(u);
#endif
        QCRHIContext::PerPassData *ppd = rhiCtx->currentPerPassData();

        if (!ppd->vertexBuffer) {
            ppd->vertexBuffer = rhiCtx->rhi->newBuffer(QRhiBuffer::Static, QRhiBuffer::VertexBuffer, 16384);
            ppd->vertexBuffer->setName("qc vertex buffer");
            if (!ppd->vertexBuffer->create()) {
                qWarning("Failed to create vertex buffer");
                return;
            }
        }
        if (!ppd->indexBuffer) {
            ppd->indexBuffer = rhiCtx->rhi->newBuffer(QRhiBuffer::Static, QRhiBuffer::IndexBuffer, 16384);
            ppd->indexBuffer->setName("qc index buffer");
            if (!ppd->indexBuffer->create()) {
                qWarning("Failed to create index buffer");
                return;
            }
        }
        if (!ppd->uniformBuffer) {
            ppd->uniformBuffer = rhiCtx->rhi->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, 16384);
            ppd->uniformBuffer->setName("qc uniform buffer");
            if (!ppd->uniformBuffer->create()) {
                qWarning("Failed to create uniform buffer for binding 0, 1, and 4");
                return;
            }
        }

        // Dynamic uniform buffer for vertex shader, exposed as two bindings (0 and 4) in qcpainter.vert
        {
            const quint32 sizeOfVUBuf = rhiCtx->vertUniformsCount * rhiCtx->oneVertUniformBufferSize;
            ensureBufferCapacity(&ppd->uniformBuffer,
                rhiCtx->vertUniformBufferCommonRegionAlignedSize // common part for vertex shader
                + sizeOfVUBuf // per-call part for vertex shader
                + rhiCtx->commonUniformsCount // per-call part for vertex and fragment shaders
            );
            char *p = ppd->uniformBuffer->beginFullDynamicBufferUpdateForCurrentFrame();
            // vertUBuf contents
            constexpr int sizeOfViewRect = 4 * sizeof(float);
            constexpr int sizeOfYDown = sizeof(qint32);
            memcpy(p, rhiCtx->viewRect, sizeOfViewRect);
            const qint32 ndcIsYDown = !rhiCtx->rhi->isYUpInNDC();
            memcpy(p + 16, &ndcIsYDown, sizeOfYDown);
            // qc_useCustomMatrix of custom brush vertex shaders
            const qint32 useCustomMatrix = m_e->ctx.customMatrixValid;
            memcpy(p + 20, &useCustomMatrix, sizeof(qint32));
            if (m_e->ctx.customMatrixValid) {
                // mat4 is 16 aligned, hence the offset is 32, not 20
                memcpy(p + 32, m_e->ctx.customMatrix.constData(), 64);
            }

            // vertUBuf2 contents (different data for each call)
            int offset = rhiCtx->vertUniformBufferCommonRegionAlignedSize;
            memcpy(p + offset, rhiCtx->vertUniforms.constData(), sizeOfVUBuf);

            // fragUBuf contents (different data for each call)
            offset += sizeOfVUBuf; // aligned
            memcpy(p + offset, rhiCtx->commonUniforms.constData(), rhiCtx->commonUniformsCount);
            ppd->uniformBuffer->endFullDynamicBufferUpdateForCurrentFrame();
        }

        // Vertex buffer
        const int vertsCount = rhiCtx->vertsCount;
        const float overAllocate = 1.05f; // Allocate 5% extra buffer for vertices and indices
        const quint32 sizeOfVBuf = vertsCount * sizeof(QCVertex);
        ensureBufferCapacity(&ppd->vertexBuffer, sizeOfVBuf, overAllocate);
        u->uploadStaticBuffer(ppd->vertexBuffer, 0, sizeOfVBuf, rhiCtx->verts.constData());

        // Stroke distances of the custom brushes using them, see strokeInputBases()
        if (rhiCtx->strokeDistancesCount > 0) {
            const quint32 sizeOfDBuf = rhiCtx->strokeDistancesCount * sizeof(QCStrokeFrame);
            if (!ppd->strokeDistanceBuffer) {
                ppd->strokeDistanceBuffer = rhiCtx->rhi->newBuffer(QRhiBuffer::Static, QRhiBuffer::VertexBuffer, std::max(8192u, sizeOfDBuf));
                ppd->strokeDistanceBuffer->setName("qc stroke distance buffer");
                if (!ppd->strokeDistanceBuffer->create()) {
                    qWarning("Failed to create stroke distance buffer");
                    return;
                }
            }
            ensureBufferCapacity(&ppd->strokeDistanceBuffer, sizeOfDBuf, overAllocate);
            u->uploadStaticBuffer(ppd->strokeDistanceBuffer, 0, sizeOfDBuf, rhiCtx->strokeDistances.constData());
        }
        if (rhiCtx->indicesCount) {
            // Index buffer
            const quint32 sizeOfIBuf = rhiCtx->indicesCount * sizeof(uint32_t);
            ensureBufferCapacity(&ppd->indexBuffer, sizeOfIBuf, overAllocate);
            u->uploadStaticBuffer(ppd->indexBuffer, 0, sizeOfIBuf, rhiCtx->indices.constData());
        }

        // The space of the data removed in the earlier frames is free once the
        // GPU no longer reads it. Without the uploads on the GPU timeline, an
        // upload could overwrite data that the frames in flight still read.
        quint64 keepFrom = rhiCtx->frameCount;
#if QT_VERSION >= QT_VERSION_CHECK(6, 13, 0)
        if (!rhiCtx->rhi->isFeatureSupported(QRhi::StaticBuffersOnGpuTimeline))
#endif
            keepFrom -= std::min<quint64>(keepFrom, rhiCtx->rhi->resourceLimit(QRhi::FramesInFlight));
        for (auto it = rhiCtx->cachedPathGroups.begin(), end = rhiCtx->cachedPathGroups.end(); it != end; ++it) {
            it->reclaim(keepFrom);
            if (!updatePathGroupBuffers(it.key(), &*it, u))
                return;
        }

        // Fills and texts with brushes using the stroke inputs read zeros, the
        // same record for all the vertices, see constantStrokeInputLayout.
        // Otherwise a record for each vertex.
        const bool instancing = constantStrokeInputs(rhiCtx->rhi);
        quint32 zeroBytes = 0;
        for (int i = 0; i < rhiCtx->callsCount; i++) {
            const QCRHICall *call = &rhiCtx->calls[i];
            if (call->type == CallStroke || !call->program || !call->program->usesStrokeDistance())
                continue;
            quint32 vertexCount = instancing ? 1 : quint32(vertsCount);
            if (call->pathGroup != -1 && !instancing) {
                const QCRhiCachedPathGroup &cpg = rhiCtx->cachedPathGroups[call->pathGroup];
                if (cpg.fillVertices.buf)
                    vertexCount = cpg.fillVertices.buf->size() / sizeof(QCVertex);
            }
            zeroBytes = std::max(zeroBytes, quint32(vertexCount * sizeof(QCStrokeFrame)));
        }
        if (zeroBytes > 0 && (!rhiCtx->zeroDistanceBuffer || rhiCtx->zeroDistanceBuffer->size() < zeroBytes)) {
            if (rhiCtx->zeroDistanceBuffer)
                rhiCtx->zeroDistanceBuffer->deleteLater();
            if (!instancing)
                zeroBytes = std::max(8192u, zeroBytes * 2);
            rhiCtx->zeroDistanceBuffer = rhiCtx->rhi->newBuffer(QRhiBuffer::Static, QRhiBuffer::VertexBuffer, zeroBytes);
            rhiCtx->zeroDistanceBuffer->setName("qc zero distance buffer");
            if (!rhiCtx->zeroDistanceBuffer->create()) {
                qWarning("Failed to create zero distance buffer");
                delete rhiCtx->zeroDistanceBuffer;
                rhiCtx->zeroDistanceBuffer = nullptr;
                return;
            }
            u->uploadStaticBuffer(rhiCtx->zeroDistanceBuffer, QByteArray(zeroBytes, 0));
        }

        commitResourceUpdates();

        const int dummyTexId = findTexture(rhiCtx->dummyTex)->id;
        const QCRHISrbKey key = { rhiCtx->passId, dummyTexId, dummyTexId };
        QRhiShaderResourceBindings *srbWithDummyTexture = rhiCtx->srbs[key];
        if (!srbWithDummyTexture) {
            srbWithDummyTexture = createSrb(dummyTexId, dummyTexId);
            rhiCtx->srbs[key] = srbWithDummyTexture;
        }

        QRhiShaderResourceBindings *srbForLayout = srbWithDummyTexture; // all of them are layout-compatible, could use any

        QCRHIPipelineState basePs;

        basePs.renderFlags = rhiCtx->flags;
        basePs.sampleCount = rhiCtx->rt->sampleCount();

        // rpDesc and srbForLayout are the same for all graphics pipelines, so
        // create a base key and use withState() afterwards.
        QRhiRenderPassDescriptor *rpDesc = rhiCtx->rt->renderPassDescriptor();
        const QCRHIPipelineStateKey defaultBaseKey = QCRHIPipelineStateKey::create(basePs, rpDesc, srbForLayout);

        // The base key of the latest custom brush layout, made again only
        // when the srb changes. Only its layout matters, see withState().
        QCRHIPipelineStateKey customBaseKey;
        QRhiShaderResourceBindings *customBaseKeySrb = nullptr;

        bool stencilClipActive = false;
        for (int i = 0; i < rhiCtx->callsCount; i++) {

            QCRHICall *call = &rhiCtx->calls[i];

            const QCanvasShaderProgram *program = call->program.get();

            QCRHISrbKey key = { rhiCtx->passId, call->image, call->font };
            if (program) {
                key.programId = program->id();
                // Only the textures the program uses, and 0 for those not
                // found, which use the dummy texture, see createSrb()
                const QCRHICustomCall &custom = rhiCtx->customCalls.at(call->customPlusOne - 1);
                for (const QCanvasShaderProgram::Texture &t : program->textures()) {
                    const int id = custom.userTextures[t.index];
                    const QCRHITexture *tex = id != 0 ? findTexture(id) : nullptr;
                    key.userTextures[t.index] = tex && tex->tex ? id : 0;
                }
            }
            if (program)
                useProgram(call->program);
            QRhiShaderResourceBindings *srbWithCallTexture = rhiCtx->srbs.value(key);
            if (!srbWithCallTexture) {
                srbWithCallTexture = createSrb(call->image, call->font, program ? call : nullptr);
                rhiCtx->srbs[key] = srbWithCallTexture;
            }

            // Custom brushes have their own resource layout, which all the
            // pipelines of the call must use.
            if (program && srbWithCallTexture != customBaseKeySrb) {
                customBaseKey = QCRHIPipelineStateKey::create(basePs, rpDesc, srbWithCallTexture);
                customBaseKeySrb = srbWithCallTexture;
            }
            const QCRHIPipelineStateKey &baseKey = program ? customBaseKey : defaultBaseKey;
            QRhiShaderResourceBindings *srbForCallLayout = program ? srbWithCallTexture : srbForLayout;

            // Set the blending mode
            basePs.targetBlend.enable = call->blendFunc.enable;
            basePs.targetBlend.srcColor = call->blendFunc.srcRGB;
            basePs.targetBlend.dstColor = call->blendFunc.dstRGB;
            basePs.targetBlend.srcAlpha = call->blendFunc.srcAlpha;
            basePs.targetBlend.dstAlpha = call->blendFunc.dstAlpha;

            // Set a possible clipping mode
            basePs.renderFlags.setFlag(QCPainterRhiRenderer::TransformedClipping,
                                       call->renderFlags & QCPainterRhiRenderer::TransformedClipping);
            basePs.renderFlags.setFlag(QCPainterRhiRenderer::SimpleClipping,
                                       call->renderFlags & QCPainterRhiRenderer::SimpleClipping);

            // Set antialiasing mode.
            basePs.renderFlags.setFlag(QCPainterRhiRenderer::Antialiasing,
                                       call->renderFlags & QCPainterRhiRenderer::Antialiasing);

            // Set stencil stroking mode
            basePs.renderFlags.setFlag(QCPainterRhiRenderer::StencilStrokes,
                                       call->renderFlags & QCPainterRhiRenderer::StencilStrokes);

            basePs.renderFlags.setFlag(QCPainterRhiRenderer::CustomMatrix, m_e->ctx.customMatrixValid);

            // Custom shader
            basePs.customProgramId = program ? program->id() : 0;
            basePs.mirrored = call->mirrored;
            basePs.constantStrokeInputs = program && program->usesStrokeDistance()
                    && call->type != CallStroke && constantStrokeInputs(rhiCtx->rhi);

            if (call->type == CallFill) {
                // The stencil pass of a custom brush uses the resource layout of
                // the brush, so it needs the srb of the brush too.
                call->srb[0] = program ? srbWithCallTexture : srbWithDummyTexture;
                call->srb[1] = srbWithCallTexture;

                bool winding = call->fillRule == QCanvasPainter::FillRule::NonZero;

                // 1. Draw shapes
                QCRHIPipelineState ps = basePs;
                ps.stencilTestEnable = true;

                if (stencilClipActive) {
                    ps.stencilWriteMask = 0x7F;
                    ps.stencilReadMask = 0x80;
                    ps.usesStencilRef = true;
                    ps.stencilFront = {
                        QRhiGraphicsPipeline::Keep,
                        QRhiGraphicsPipeline::Keep,
                        winding ? QRhiGraphicsPipeline::IncrementAndWrap : QRhiGraphicsPipeline::Invert,
                        QRhiGraphicsPipeline::Equal
                    };
                    ps.stencilBack = {
                        QRhiGraphicsPipeline::Keep,
                        QRhiGraphicsPipeline::Keep,
                        winding ? QRhiGraphicsPipeline::DecrementAndWrap : QRhiGraphicsPipeline::Invert,
                        QRhiGraphicsPipeline::Equal
                    };
                    call->stencilRef = 0x80;
                } else {
                    ps.stencilWriteMask = 0xFF;
                    ps.stencilReadMask = 0xFF;
                    ps.stencilFront = {
                        QRhiGraphicsPipeline::Keep,
                        QRhiGraphicsPipeline::Keep,
                        winding ? QRhiGraphicsPipeline::IncrementAndWrap : QRhiGraphicsPipeline::Invert,
                        QRhiGraphicsPipeline::Always
                    };
                    ps.stencilBack = {
                        QRhiGraphicsPipeline::Keep,
                        QRhiGraphicsPipeline::Keep,
                        winding ? QRhiGraphicsPipeline::DecrementAndWrap : QRhiGraphicsPipeline::Invert,
                        QRhiGraphicsPipeline::Always
                    };
                }

                ps.cullMode = QRhiGraphicsPipeline::None;
                ps.targetBlend.colorWrite = {};

                call->ps[0] = pipeline(baseKey.withState(ps), rpDesc, srbForCallLayout, program);

                // 2. Draw anti-aliased pixels
                ps.cullMode = QRhiGraphicsPipeline::Back;
                ps.targetBlend.colorWrite = QRhiGraphicsPipeline::ColorMask(0xF);
                ps.stencilWriteMask = 0xFF;
                ps.stencilReadMask = 0xFF;
                if (stencilClipActive)
                    ps.usesStencilRef = true;
                ps.stencilFront = {
                    QRhiGraphicsPipeline::Keep,
                    QRhiGraphicsPipeline::Keep,
                    QRhiGraphicsPipeline::Keep,
                    QRhiGraphicsPipeline::Equal
                };
                ps.stencilBack = ps.stencilFront;
                ps.topology = QRhiGraphicsPipeline::TriangleStrip;

                call->ps[1] = pipeline(baseKey.withState(ps), rpDesc, srbForCallLayout, program);

                // 3. Draw fill
                if (fillCoversShapes(call))
                    ps.topology = basePs.topology;
                if (stencilClipActive) {
                    ps.stencilReadMask = 0x7F;
                    ps.stencilWriteMask = 0x7F;
                }
                // same stencil ops for clip and no-clip
                ps.stencilFront = {
                    QRhiGraphicsPipeline::StencilZero,
                    QRhiGraphicsPipeline::StencilZero,
                    QRhiGraphicsPipeline::StencilZero,
                    QRhiGraphicsPipeline::NotEqual
                };
                ps.stencilBack = ps.stencilFront;

                call->ps[2] = pipeline(baseKey.withState(ps), rpDesc, srbForCallLayout, program);

                // 4. Clear the stencil where a custom brush discarded all the
                // fragments, which keep their stencil value
                if (program) {
                    ps.targetBlend.colorWrite = {};
                    call->ps[3] = pipeline(baseKey.withState(ps), rpDesc, srbForCallLayout, program);
                }
            } else if (call->type == CallConvexFill) {
                call->srb[0] = srbWithCallTexture;

                QCRHIPipelineState ps = basePs;
                if (stencilClipActive) {
                    ps.stencilTestEnable = true;
                    ps.stencilWriteMask = 0;
                    ps.usesStencilRef = true;
                    ps.stencilFront = {
                        QRhiGraphicsPipeline::Keep,
                        QRhiGraphicsPipeline::Keep,
                        QRhiGraphicsPipeline::Keep,
                        QRhiGraphicsPipeline::Equal
                    };
                    call->stencilRef = 0x80;
                }
                // 1. Draw fill
                call->ps[0] = pipeline(baseKey.withState(ps), rpDesc, srbForCallLayout, program);

                // 2. Draw antialiased edges
                ps.topology = QRhiGraphicsPipeline::TriangleStrip;

                call->ps[1] = pipeline(baseKey.withState(ps), rpDesc, srbForCallLayout, program);
            } else if (call->type == CallStroke) {
                call->srb[0] = srbWithCallTexture;

                // 1. Draw Strokes (no stencil)
                QCRHIPipelineState ps = basePs;
                ps.topology = QRhiGraphicsPipeline::TriangleStrip;
                if (stencilClipActive) {
                    ps.stencilTestEnable = true;
                    ps.stencilWriteMask = 0;
                    ps.usesStencilRef = true;
                    ps.stencilFront = {
                        QRhiGraphicsPipeline::Keep,
                        QRhiGraphicsPipeline::Keep,
                        QRhiGraphicsPipeline::Keep,
                        QRhiGraphicsPipeline::Equal
                    };
                    call->stencilRef = 0x80;
                }

                call->ps[0] = pipeline(baseKey.withState(ps), rpDesc, srbForCallLayout, program);

                // 2. Fill the stroke base without overlap (for semi-transparent strokes)
                ps.stencilTestEnable = true;
                if (stencilClipActive) {
                    ps.stencilWriteMask = 0x7F;
                    ps.stencilReadMask = 0xFF;
                    ps.usesStencilRef = true;
                    call->stencilRef = 0x80;
                } else {
                    ps.stencilWriteMask = 0xFF;
                    ps.stencilReadMask = 0xFF;
                }
                ps.stencilFront = {
                    QRhiGraphicsPipeline::Keep,
                    QRhiGraphicsPipeline::Keep,
                    QRhiGraphicsPipeline::IncrementAndClamp,
                    QRhiGraphicsPipeline::Equal
                };
                ps.stencilBack = ps.stencilFront;

                call->ps[1] = pipeline(baseKey.withState(ps), rpDesc, srbForCallLayout, program);

                // 3. Draw anti-aliased pixels.
                if (stencilClipActive) {
                    ps.stencilWriteMask = 0x7F;
                    ps.stencilReadMask = 0xFF;
                    ps.usesStencilRef = true;
                    call->stencilRef = 0x80;
                }

                ps.stencilFront = {
                    QRhiGraphicsPipeline::Keep,
                    QRhiGraphicsPipeline::Keep,
                    QRhiGraphicsPipeline::Keep,
                    QRhiGraphicsPipeline::Equal
                };
                ps.stencilBack = ps.stencilFront;

                call->ps[2] = pipeline(baseKey.withState(ps), rpDesc, srbForCallLayout, program);

                // 4. Clear stencil buffer
                ps.targetBlend.colorWrite = {};
                if (stencilClipActive) {
                    ps.stencilWriteMask = 0x7F;
                }
                ps.stencilFront = {
                    QRhiGraphicsPipeline::StencilZero,
                    QRhiGraphicsPipeline::StencilZero,
                    QRhiGraphicsPipeline::StencilZero,
                    QRhiGraphicsPipeline::Always
                };
                ps.stencilBack = ps.stencilFront;

                call->ps[3] = pipeline(baseKey.withState(ps), rpDesc, srbForCallLayout, program);
            } else if (call->type == CallText) {
                call->srb[0] = srbWithCallTexture;

                QCRHIPipelineState ps = basePs;
                if (stencilClipActive) {
                    ps.stencilTestEnable = true;
                    ps.stencilWriteMask = 0;
                    ps.usesStencilRef = true;
                    ps.stencilFront = {
                        QRhiGraphicsPipeline::Keep,
                        QRhiGraphicsPipeline::Keep,
                        QRhiGraphicsPipeline::Keep,
                        QRhiGraphicsPipeline::Equal
                    };
                    call->stencilRef = 0x80;
                }

                // 1.
                call->ps[0] = pipeline(
                    baseKey.withState(ps),
                    rpDesc,
                    srbForCallLayout,
                    program);
            } else if (call->type == CallClearStencil) {
                call->srb[0] = srbWithDummyTexture;

                QCRHIPipelineState ps = basePs;
                ps.stencilTestEnable = true;
                ps.stencilWriteMask = 0xFF;
                ps.stencilReadMask = 0xFF;
                ps.stencilFront = {
                    QRhiGraphicsPipeline::StencilZero,
                    QRhiGraphicsPipeline::StencilZero,
                    QRhiGraphicsPipeline::StencilZero,
                    QRhiGraphicsPipeline::Always
                };
                ps.cullMode = QRhiGraphicsPipeline::None;
                ps.targetBlend.colorWrite = {};

                call->ps[0] = pipeline(baseKey.withState(ps), rpDesc, srbForCallLayout, program);
                stencilClipActive = false;
            } else if (call->type == CallStencilClip) {
                call->srb[0] = srbWithDummyTexture;

                // #1 Fill OR intersect
                const bool intersectClip = stencilClipActive;
                const bool regionClip = call->simplePathFill;
                const bool windingClip = call->fillRule == QCanvasPainter::FillRule::NonZero && !regionClip;
                QCRHIPipelineState ps = basePs;
                ps.stencilTestEnable = true;

                ps.usesStencilRef = true;

                if (regionClip) {
                    if (!intersectClip) {
                        // Just write
                        ps.stencilWriteMask = 0x80;
                        ps.stencilReadMask = 0x80;
                        ps.stencilFront = {
                            QRhiGraphicsPipeline::Replace,
                            QRhiGraphicsPipeline::Replace,
                            QRhiGraphicsPipeline::Replace,
                            QRhiGraphicsPipeline::Always
                        };
                    } else {
                        // Increment 0x80 -> 0x81
                        ps.stencilWriteMask = 0xFF;
                        ps.stencilReadMask = 0xFF;
                        ps.stencilFront = {
                            QRhiGraphicsPipeline::Keep,
                            QRhiGraphicsPipeline::Keep,
                            QRhiGraphicsPipeline::IncrementAndClamp,
                            QRhiGraphicsPipeline::Equal
                        };
                    }
                    ps.stencilBack = ps.stencilFront;
                } else if (windingClip) {
                    if (!intersectClip) {
                        ps.stencilFront = {
                            QRhiGraphicsPipeline::Keep,
                            QRhiGraphicsPipeline::Keep,
                            QRhiGraphicsPipeline::IncrementAndWrap,
                            QRhiGraphicsPipeline::Always
                        };
                        ps.stencilBack = {
                            QRhiGraphicsPipeline::Keep,
                            QRhiGraphicsPipeline::Keep,
                            QRhiGraphicsPipeline::DecrementAndWrap,
                            QRhiGraphicsPipeline::Always
                        };
                        ps.stencilWriteMask = 0xFF;
                        ps.stencilReadMask = 0xFF;
                    } else {
                        ps.stencilFront = {
                            QRhiGraphicsPipeline::Keep,
                            QRhiGraphicsPipeline::Keep,
                            QRhiGraphicsPipeline::IncrementAndWrap,
                            QRhiGraphicsPipeline::Equal
                        };
                        ps.stencilBack = {
                            QRhiGraphicsPipeline::Keep,
                            QRhiGraphicsPipeline::Keep,
                            QRhiGraphicsPipeline::DecrementAndWrap,
                            QRhiGraphicsPipeline::Equal
                        };
                        ps.stencilWriteMask = 0x7F;
                        ps.stencilReadMask = 0x80;
                    }
                } else { // evenOdd
                    if (!intersectClip) {
                        ps.stencilFront = {
                            QRhiGraphicsPipeline::Keep,
                            QRhiGraphicsPipeline::Keep,
                            QRhiGraphicsPipeline::Invert,
                            QRhiGraphicsPipeline::Always
                        };
                        ps.stencilWriteMask = 0x80;
                        ps.stencilReadMask = 0xFF;
                    } else {
                        ps.stencilFront = {
                            QRhiGraphicsPipeline::Keep,
                            QRhiGraphicsPipeline::Keep,
                            QRhiGraphicsPipeline::Invert,
                            QRhiGraphicsPipeline::Equal
                        };
                        ps.stencilWriteMask = 0x40;
                        ps.stencilReadMask = 0x80;
                    }
                    ps.stencilBack = ps.stencilFront;
                }

                ps.cullMode = QRhiGraphicsPipeline::None;
                ps.targetBlend.colorWrite = {};

                call->ps[0] = pipeline(baseKey.withState(ps), rpDesc, srbForCallLayout, program);

                ps = basePs;

                // #2 "Normalize" step after intersect/fill rule: 0x80 -> 0x00; 0x81 or greater -> 0x80;
                ps.stencilTestEnable = true;
                ps.stencilWriteMask = 0xFF;
                ps.stencilReadMask = 0xFF;
                ps.stencilFront = {
                    QRhiGraphicsPipeline::StencilZero,
                    QRhiGraphicsPipeline::StencilZero,
                    QRhiGraphicsPipeline::Replace,
                    QRhiGraphicsPipeline::Less
                };
                // For Winding non-intersect, change non-zero to 0x80
                if (windingClip && !intersectClip)
                    ps.stencilReadMask = 0x7F;

                ps.usesStencilRef = true;

                // ps.cullMode = QRhiGraphicsPipeline::None;
                ps.targetBlend.colorWrite = {};
                call->ps[1] = pipeline(baseKey.withState(ps), rpDesc, srbForCallLayout, program);

                stencilClipActive = true;
                call->stencilRef = 0x80; // Just one stencil ref for whole call (change this???)
            }
        }
    }

    // In case there are no draw calls, but something enqueued resource
    // operations, such as a texture upload.
    if (rhiCtx->resourceUpdates)
        commitResourceUpdates();

#ifdef QCPAINTER_PERF_DEBUG
    m_e->perf.tick();
#endif
    rhiCtx->cb->debugMarkEnd();
}

void QCPainterRhiRenderer::beginPrepareAndPaint(QRhiCommandBuffer *cb, QRhiRenderTarget *rt)
{
    const float dpr = rt->devicePixelRatio();
    const float logicalWidth = rt->pixelSize().width() / dpr;
    const float logicalHeight = rt->pixelSize().height() / dpr;
    beginPrepareAndPaint(cb, rt, logicalWidth, logicalHeight, dpr);
}

void QCPainterRhiRenderer::beginPrepareAndPaint(QRhiCommandBuffer *cb, QRhiRenderTarget *rt, float logicalWidth, float logicalHeight, float dpr)
{
    beginPrepare(cb, rt, dpr);
    m_e->beginPaint(logicalWidth, logicalHeight, dpr);
}

void QCPainterRhiRenderer::setCustomMatrix(const QMatrix4x4 &matrix)
{
    m_e->setCustomMatrix(matrix);
}

void QCPainterRhiRenderer::endPrepareAndPaint()
{
    m_e->endPaint();
    endPrepare();
}

void QCPainterRhiRenderer::bindPipeline(QCRHICall *call,
                                        int pipelineIndex, int srbIndex,
                                        const QRhiCommandBuffer::DynamicOffset &vertDynamicOffset,
                                        const QRhiCommandBuffer::DynamicOffset &dynamicOffset,
                                        bool indexedDraw,
                                        bool *needsViewport)
{
    rhiCtx->cb->setGraphicsPipeline(call->ps[pipelineIndex]);
    // Combine offsets
    QRhiCommandBuffer::DynamicOffset offsets[3] { dynamicOffset, vertDynamicOffset, {} };
    int offsetCount = 2;
    if (call->program && call->program->userUniformBlockSize() > 0) {
        // Custom brush uniform block, stored with the common uniforms
        const quint32 startOffset = rhiCtx->vertUniformBufferCommonRegionAlignedSize
                + rhiCtx->vertUniformsCount * rhiCtx->oneVertUniformBufferSize;
        offsets[offsetCount++] = { QCanvasShaderProgram::UserUniformBinding,
                                   startOffset + quint32(rhiCtx->customCalls.at(call->customPlusOne - 1)
                                                                 .userUniformBufferOffset) };
    }
    rhiCtx->cb->setShaderResources(call->srb[srbIndex], offsetCount, offsets);

    if (*needsViewport) {
        *needsViewport = false;
        const QSize size = rhiCtx->rt->pixelSize();
        rhiCtx->cb->setViewport({ 0.0f, 0.0f, float(size.width()), float(size.height()) });
    }

    if (call->renderFlags & QCPainterRhiRenderer::SimpleClipping)
        rhiCtx->cb->setScissor(call->scissor);

    QCRHIContext::PerPassData *ppd = rhiCtx->currentPerPassData();
    QRhiCommandBuffer::VertexInput vbufBinding(ppd->vertexBuffer, 0);
    QRhiBuffer *indexBuffer = ppd->indexBuffer;

    if (call->pathGroup != -1) {
        const QCRhiCachedPathGroup &cpg(rhiCtx->cachedPathGroups[call->pathGroup]);
        if (call->type == CallStroke) {
            vbufBinding.first = cpg.strokeVertices.buf;
        } else {
            vbufBinding.first = cpg.fillVertices.buf;
            indexBuffer = cpg.fillIndices.buf;
        }
    }

    // Custom brushes using the stroke distance have a second vertex buffer
    QRhiCommandBuffer::VertexInput vbufBindings[2] = { vbufBinding, { rhiCtx->zeroDistanceBuffer, 0 } };
    int bindingCount = 1;
    if (call->program && call->program->usesStrokeDistance()) {
        bindingCount = 2;
        if (call->type == CallStroke) {
            vbufBindings[1].first = call->pathGroup != -1
                    ? rhiCtx->cachedPathGroups[call->pathGroup].strokeDistances.buf
                    : ppd->strokeDistanceBuffer;
        }
        Q_ASSERT(vbufBindings[1].first);
    }
    int vertexBase = 0;
    int distanceBase = 0;
    if (strokeInputBases(call, &vertexBase, &distanceBase)) {
        vbufBindings[0].second = quint32(vertexBase * sizeof(QCVertex));
        vbufBindings[1].second = quint32(distanceBase * sizeof(QCStrokeFrame));
    }

    if (indexedDraw) {
        rhiCtx->cb->setVertexInput(
            0, bindingCount, vbufBindings, indexBuffer,
            0, QRhiCommandBuffer::IndexUInt32);
    } else {
        rhiCtx->cb->setVertexInput(0, bindingCount, vbufBindings);
    }

    // The stencil ref has to be set after binding the pipeline
    // We know that we only set the stencil ref to non-zero values,
    // but the value is persistent on OpenGL, so we have to set it back to 0
    // manually at the start, even if we don't use it in the pipeline.
    if (call->stencilRef || rhiCtx->stencilRefSet) {
        rhiCtx->cb->setStencilRef(call->stencilRef);
        rhiCtx->stencilRefSet = call->stencilRef;
    }
}

void QCPainterRhiRenderer::renderDelete()
{
    if (!rhiCtx)
        return;

    for (int i = 0; i < rhiCtx->texturesCount; i++) {
        if (rhiCtx->textures[i].own)
            delete rhiCtx->textures[i].tex;
    }
    rhiCtx->textures.clear();
    rhiCtx->texturesCount = 0;

    for (const auto &samplerInfo : std::as_const(rhiCtx->samplers))
        delete samplerInfo.second;

    qDeleteAll(rhiCtx->pipelines);

    qDeleteAll(rhiCtx->srbs);

    for (auto it = rhiCtx->cachedPathGroups.begin(), end = rhiCtx->cachedPathGroups.end(); it != end; ++it) {
        delete it->fillVertices.buf;
        delete it->fillIndices.buf;
        delete it->strokeVertices.buf;
        delete it->strokeDistances.buf;
    }

    for (const QCRHIContext::PerPassData &ppd : std::as_const(rhiCtx->perPassData)) {
        delete ppd.vertexBuffer;
        delete ppd.indexBuffer;
        delete ppd.uniformBuffer;
        delete ppd.strokeDistanceBuffer;
    }
    rhiCtx->perPassData.clear();
    delete rhiCtx->zeroDistanceBuffer;
    rhiCtx->zeroDistanceBuffer = nullptr;

#ifndef QCPAINTER_DISABLE_TEXT_SUPPORT
    delete rhiCtx->fontCache;
#endif

    rhiCtx->calls.clear();
    rhiCtx->verts.clear();
    rhiCtx->indices.clear();
    rhiCtx->commonUniforms.clear();

    QVector<QCRhiCanvas> canvasesToDelete;
    std::swap(m_canvases, canvasesToDelete);
    for (QCRhiCanvas &canvas : canvasesToDelete)
        canvas.destroy();

    delete rhiCtx;
}

#ifndef QCPAINTER_DISABLE_TEXT_SUPPORT
int QCPainterRhiRenderer::populateFont(
    const QFont &font,
    const QRectF &rect,
    const QString &text,
    QCRhiDistanceFieldGlyphCache::VertexList &vertices,
    QCRhiDistanceFieldGlyphCache::IndexList &indices)
{
    QCRHIContext *rc = rhiCtx;
    QCRHITexture *tex = nullptr;

    auto effectiveAlign = m_e->effectiveTextAlign(text);
    auto *fontKeyData = rc->fontCache->generate(text, rect, font, &(m_e->state), effectiveAlign,
                            m_e->ctx.devicePxRatio, &vertices, &indices);

    rc->fontCache->commitResourceUpdates(resourceUpdateBatch(), fontKeyData);

    auto mainTexture = rc->fontCache->getCurrentTextures(fontKeyData);
    auto currentTexture = rc->fontCache->getOldTextures(fontKeyData);

    if (!mainTexture)
        return 0;

    // Font texture not created or changed
    if (!currentTexture) {
        tex = renderCreateNativeTexture(mainTexture);
        rc->fontCache->setOldTexture(fontKeyData, tex->tex);
    }
    // Texture has already been created
    if (!tex && currentTexture != mainTexture) {
        tex = renderUpdateNativeTexture(currentTexture, mainTexture);
        rc->fontCache->setOldTexture(fontKeyData, tex->tex);
    } else if (!tex) {
        // Find texture
        tex = findTexture(currentTexture);
    }

    // Todo: Gets only one texture, add support for multiple
    if (!tex)
        return 0;

    int textureWidth = tex->tex->pixelSize().width();
    int textureHeight = tex->tex->pixelSize().height();

    //Convert UVs to 0..1
    // for (int i = 0; i < vertices.size(); ++i) {
    //     vertices[i].tx /= textureWidth;
    //     vertices[i].ty /= textureHeight;
    // }


    tex->width = textureWidth;
    tex->height = textureHeight;

    return tex->id;
}

int QCPainterRhiRenderer::populateFontFromShapedText(
    QFontEngine *fontEngine,
    const quint32 *glyphIndexes,
    const QFixedPoint *glyphPositions,
    int glyphCount,
    QCRhiDistanceFieldGlyphCache::VertexList &vertices,
    QCRhiDistanceFieldGlyphCache::IndexList &indices)
{
    QCRHIContext *rc = rhiCtx;
    QCRHITexture *tex = nullptr;

    auto *fontKeyData = rc->fontCache->generateFromShapedText(fontEngine, glyphIndexes, glyphPositions, glyphCount,
                                        m_e->state, m_e->ctx.devicePxRatio, &vertices, &indices);

    rc->fontCache->commitResourceUpdates(resourceUpdateBatch(), fontKeyData);

    auto mainTexture = rc->fontCache->getCurrentTextures(fontKeyData);
    auto currentTexture = rc->fontCache->getOldTextures(fontKeyData);

    if (!mainTexture)
        return 0;

    if (!currentTexture) {
        tex = renderCreateNativeTexture(mainTexture);
        rc->fontCache->setOldTexture(fontKeyData, tex->tex);
    }
    if (!tex && currentTexture != mainTexture) {
        tex = renderUpdateNativeTexture(currentTexture, mainTexture);
        rc->fontCache->setOldTexture(fontKeyData, tex->tex);
    } else if (!tex) {
        tex = findTexture(currentTexture);
    }

    if (!tex)
        return 0;

    int textureWidth = tex->tex->pixelSize().width();
    int textureHeight = tex->tex->pixelSize().height();

    tex->width = textureWidth;
    tex->height = textureHeight;

    return tex->id;
}

// Returns the color (emoji) glyph geometry and atlas produced by the most recent
// populateFont()/generate() call. Must be called after populateFont() for the
// same text, since generate() produces both mono and color geometry in one pass.
int QCPainterRhiRenderer::populateColorFont(
    QCRhiDistanceFieldGlyphCache::VertexList &vertices,
    QCRhiDistanceFieldGlyphCache::IndexList &indices)
{
    QCDistanceFieldGlyphCache *cache = rhiCtx->fontCache;
    QRhiTexture *atlas = cache->colorGlyphTexture();
    if (!atlas || cache->colorIndices().isEmpty())
        return 0;

    // The atlas uploads are merged into the frame's resource update batch by
    // endPrepare() -> commitResourceUpdates(), before the batch is submitted and
    // hence before the draw call recorded below runs.
    vertices = cache->colorVertices();
    indices = cache->colorIndices();

    QRhiTexture *prevAtlas = cache->prevColorGlyphTexture();
    QCRHITexture *tex = nullptr;
    if (prevAtlas && prevAtlas != atlas)
        tex = renderUpdateNativeTexture(prevAtlas, atlas);
    if (!tex)
        tex = renderCreateNativeTexture(atlas);
    if (!tex)
        return 0;
    cache->setPrevColorGlyphTexture(atlas);
    return tex->id;
}
#endif

QCContext *QCPainterRhiRenderer::createRhiContext(QRhi *rhi)
{
    rhiCtx = new QCRHIContext;
    rhiCtx->rhi = rhi;
    QCContext *ctx = m_e->initialize(this);
    if (!ctx) {
        qWarning("Failed to create QCPainterEngine");
        return nullptr;
    }
    if (!renderCreate()) {
        qWarning("Failed to create QCPainterRhiRenderer");
        delete ctx;
        return nullptr;
    }
#ifndef QCPAINTER_DISABLE_TEXT_SUPPORT
    rhiCtx->fontCache = new QCDistanceFieldGlyphCache(rhi);
#endif
    return ctx;
}

QCPainterRhiRenderer::QCPainterRhiRenderer()
{
    m_canvasGrabs.reserve(4);
}

QCPainterRhiRenderer::~QCPainterRhiRenderer()
{
    destroy();
}

void QCPainterRhiRenderer::create(QRhi *rhi, QCanvasPainter *painter)
{
    if (ctx)
        destroy();

    // One painter -> one engine -> one renderer at a time.
    m_painter = painter;
    auto *painterPriv = QCanvasPainterPrivate::get(m_painter);
    m_e = painterPriv->engine();
    painterPriv->m_renderer = this;

    ctx = createRhiContext(rhi);
}

void QCPainterRhiRenderer::destroy()
{
    if (!ctx)
        return;

    if (m_e) {
        // The engine is owned by the painter. The same engine object (and painter)
        // can be reused with another renderer after this.
        m_e->cleanup();
        m_e = nullptr;
    }

    renderDelete();

    // Detach from the painter.
    auto *painterPriv = QCanvasPainterPrivate::get(m_painter);
    painterPriv->m_renderer = nullptr;

    m_painter = nullptr;
    ctx = nullptr;
}

void QCPainterRhiRenderer::render()
{
    rhiCtx->cb->debugMarkBegin("QCanvasPainter render"_ba);

    bool needsViewport = true;
    bool stencilClippingActive = false;

    // Draws the triangle strip (anti-aliased edges / stroke) of the call, if any.
    auto drawStrips = [this](const QCRHICall *call, int vbufOffsetAdjust, auto &drawCallCount, auto &triCount) {
        if (call->stripCount > 0) {
            rhiCtx->cb->draw(call->stripCount, 1, call->stripOffset + vbufOffsetAdjust);
            drawCallCount++;
            triCount += call->stripTriangleCount;
        }
    };

    for (int i = 0; i < rhiCtx->callsCount; i++) {
        QCRHICall *call = &rhiCtx->calls[i];
        // Nothing to draw, the stencil pass of a fill would not mark anything either
        if (call->type < CallText && call->indexCount == 0 && call->stripCount == 0) //### Careful with enum order
            continue;

        // The default offset at 0, with empty transform. NB have to add an offset to skip
        // the data exposed as the other uniform buffer binding.
        QRhiCommandBuffer::DynamicOffset vertDynamicOffsetForCall(4, rhiCtx->vertUniformBufferCommonRegionAlignedSize);
        int vbufOffsetAdjust = 0;
        int ibufOffsetAdjust = 0;
        if (call->pathGroup != -1) {
            const auto cpgIt = rhiCtx->cachedPathGroups.constFind(call->pathGroup);
            if (cpgIt == rhiCtx->cachedPathGroups.cend())
                continue;

            const QCRhiCachedPathGroup &cpg(*cpgIt);
            if (call->type == CallStroke) {
                const auto e = cpg.strokeEntries.constFind(call->pathGroupEntryId);
                // The entries stay until no call of the frame draws them
                Q_ASSERT(e != cpg.strokeEntries.cend());
                // Not placed when making a buffer failed
                if (e == cpg.strokeEntries.cend() || e->vertexOffset < 0)
                    continue;
                vbufOffsetAdjust = int(e->vertexOffset);
            } else if (call->type == CallFill || call->type == CallConvexFill) {
                const auto e = cpg.fillEntries.constFind(call->pathGroupEntryId);
                // The entries stay until no call of the frame draws them
                Q_ASSERT(e != cpg.fillEntries.cend());
                // Not placed when making a buffer failed
                if (e == cpg.fillEntries.cend() || e->vertexOffset < 0)
                    continue;
                vbufOffsetAdjust = int(e->vertexOffset);
                ibufOffsetAdjust = int(e->indexOffset);
            }
        }
        // The vertex buffer is bound at the first vertex of the call
        int vertexBase = 0;
        int distanceBase = 0;
        if (strokeInputBases(call, &vertexBase, &distanceBase))
            vbufOffsetAdjust -= vertexBase;

        // vertUniformBufferOffset is 0 unless updateVertUniforms() was called (due to path groups and caching).
        vertDynamicOffsetForCall.second += call->vertUniformBufferOffset * rhiCtx->oneVertUniformBufferSize;

        // where part 3 (common for vs & fs) starts in the buffer
        const quint32 startOffset = rhiCtx->vertUniformBufferCommonRegionAlignedSize + rhiCtx->vertUniformsCount * rhiCtx->oneVertUniformBufferSize;
        QRhiCommandBuffer::DynamicOffset dynamicOffsetForCall(1, startOffset + call->commonUniformBufferOffset);
        QRhiCommandBuffer::DynamicOffset dynamicOffsetForCallPlusOne(1, startOffset + call->commonUniformBufferOffset + commonUniformSlotSize(call));

        if (call->type == CallFill) {
            // Not at all when a pipeline failed, as the stencil would not be cleared
            const int passCount = call->program ? 4 : 3;
            if (std::find(call->ps, call->ps + passCount, nullptr) != call->ps + passCount)
                continue;

            // 1. Draw shapes
            if (call->indexCount) {
                bindPipeline(call, 0, 0, vertDynamicOffsetForCall, dynamicOffsetForCall, true, &needsViewport);
                rhiCtx->cb->drawIndexed(call->indexCount, 1, call->indexOffset + ibufOffsetAdjust);
                logFillDrawCallCount++;
                logFillTriCount += call->indexCount / 3;
            }

            // 2. Draw anti-aliased pixels
            if (call->renderFlags & QCPainterRhiRenderer::Antialiasing) {
                bindPipeline(call, 1, 1, vertDynamicOffsetForCall, dynamicOffsetForCallPlusOne, false, &needsViewport);
                // Draw antialiased edges
                drawStrips(call, vbufOffsetAdjust, logFillDrawCallCount, logFillTriCount);
            }

            // 3. Draw fill, and 4. clear the stencil of custom brushes
            for (int pass = 2; pass < passCount; ++pass) {
                if (!fillCoversShapes(call)) {
                    bindPipeline(call, pass, 1, vertDynamicOffsetForCall, dynamicOffsetForCallPlusOne, false, &needsViewport);
                    rhiCtx->cb->draw(call->triangleCount, 1, call->triangleOffset + vbufOffsetAdjust);
                    logFillDrawCallCount++;
                    logFillTriCount += call->triangleCount - 2;
                } else if (call->indexCount) {
                    bindPipeline(call, pass, 1, vertDynamicOffsetForCall, dynamicOffsetForCallPlusOne, true, &needsViewport);
                    rhiCtx->cb->drawIndexed(call->indexCount, 1, call->indexOffset + ibufOffsetAdjust);
                    logFillDrawCallCount++;
                    logFillTriCount += call->indexCount / 3;
                }
            }
        } else if (call->type == CallConvexFill) {
            // 1. Draw fill
            if (call->indexCount) {
                bindPipeline(call, 0, 0, vertDynamicOffsetForCall, dynamicOffsetForCall, true, &needsViewport);
                rhiCtx->cb->drawIndexed(call->indexCount, 1, call->indexOffset + ibufOffsetAdjust);
                logFillDrawCallCount++;
                logFillTriCount += call->indexCount / 3;
            }

            // 2. Draw antialiased edges
            if (call->renderFlags & QCPainterRhiRenderer::Antialiasing) {
                bindPipeline(call, 1, 0, vertDynamicOffsetForCall, dynamicOffsetForCall, false, &needsViewport);
                drawStrips(call, vbufOffsetAdjust, logFillDrawCallCount, logFillTriCount);
            }
        } else if (call->type == CallStroke) {
            if (!(call->renderFlags & QCPainterRhiRenderer::StencilStrokes)) {
                // 1. Draw Strokes
                bindPipeline(call, 0, 0, vertDynamicOffsetForCall, dynamicOffsetForCall, false, &needsViewport);
                drawStrips(call, vbufOffsetAdjust, logStrokeDrawCallCount, logStrokeTriCount);
            } else {
                // 2. Fill the stroke base without overlap
                bindPipeline(call, 1, 0, vertDynamicOffsetForCall, dynamicOffsetForCallPlusOne, false, &needsViewport);
                drawStrips(call, vbufOffsetAdjust, logStrokeDrawCallCount, logStrokeTriCount);

                // 3. Draw anti-aliased pixels.
                if (call->renderFlags & QCPainterRhiRenderer::Antialiasing) {
                    bindPipeline(call, 2, 0, vertDynamicOffsetForCall, dynamicOffsetForCall, false, &needsViewport);
                    drawStrips(call, vbufOffsetAdjust, logStrokeDrawCallCount, logStrokeTriCount);
                }

                //  4. Clear stencil buffer.
                bindPipeline(call, 3, 0, vertDynamicOffsetForCall, dynamicOffsetForCall, false, &needsViewport);
                drawStrips(call, vbufOffsetAdjust, logStrokeDrawCallCount, logStrokeTriCount);
            }
        } else if (call->type == CallText) {
#ifndef QCPAINTER_DISABLE_TEXT_SUPPORT
            bindPipeline(call, 0, 0, vertDynamicOffsetForCall, dynamicOffsetForCall, true, &needsViewport);

            const int iCount = (call->triangleCount / 2) * 3;
            if (call->textTriangleOffsetBakedInToIndices)
                rhiCtx->cb->drawIndexed(iCount, 1, call->indexOffset);
            else
                rhiCtx->cb->drawIndexed(iCount, 1, call->indexOffset, call->triangleOffset);

            logTextDrawCallCount++;
            logTextTriCount += iCount / 3;
#endif
        } else if (call->type == CallClearStencil) {
            bindPipeline(call, 0, 0, vertDynamicOffsetForCall, dynamicOffsetForCall, false, &needsViewport);
            rhiCtx->cb->draw(call->triangleCount, 1, call->triangleOffset);
            logFillDrawCallCount++;
            logFillTriCount += call->triangleCount / 3;
            stencilClippingActive = false;
        } else if (call->type == CallStencilClip) {
            bindPipeline(call, 0, 0, vertDynamicOffsetForCall, dynamicOffsetForCall, false, &needsViewport);
            rhiCtx->cb->draw(call->triangleCount, 1, call->triangleOffset);
            logFillDrawCallCount++;
            logFillTriCount += call->triangleCount / 3;
            const bool windingFill = call->fillRule == QCanvasPainter::FillRule::NonZero && !call->simplePathFill;
            if (stencilClippingActive || windingFill) {
                // "normalize" full-screen quad [TODO: optimize]
                bindPipeline(call, 1, 0, vertDynamicOffsetForCall, dynamicOffsetForCall, false, &needsViewport);
                rhiCtx->cb->draw(6, 1, call->triangleOffset + call->triangleCount);
                logFillDrawCallCount++;
                logFillTriCount += 2;
            }
            stencilClippingActive = true;
        }
    }

    rhiCtx->cb->debugMarkEnd();

#ifndef QCPAINTER_DISABLE_TEXT_SUPPORT
    rhiCtx->fontCache->optimizeCacheAfterRendering();
#endif

    // Bump passId. This changes what currentPerPassData returns, and the value
    // is used as the SrbKey too. This allows subsequent render passes with this
    // same renderer (and painter+engine) within the same frame. This is
    // relevant in particular when multiple widgets or Quick items use
    // QCanvasPainterFactory::sharedInstance(), i.e. reusing the same
    // painter+engine+renderer. These subsequent drawing passes have their own
    // dedicated buffers, and by extension shader resource binding objects, to
    // not conflict with the data needed by the earlier draw calls.
    rhiCtx->passId += 1;
}

void QCPainterRhiRenderer::resetForPass()
{
    rhiCtx->callsCount = 0;

    rhiCtx->vertsCount = 0;
    rhiCtx->indicesCount = 0;
    rhiCtx->customCalls.clear();
    rhiCtx->strokeDistancesCount = 0;

    rhiCtx->commonUniformsCount = 0;
    // Note: There is always 1 dynamic vert uniform, with the default transformation.
    rhiCtx->vertUniformsCount = 1;

    rhiCtx->flags &= ~(QCPainterRhiRenderer::SimpleClipping | QCPainterRhiRenderer::TransformedClipping);
    rhiCtx->flags |= QCPainterRhiRenderer::WindingEnforce;
}

void QCPainterRhiRenderer::resetForNewFrame()
{
    // Assumptions:
    //
    // Might be called multiple times. (e.g. when multiple widgets/items share the
    // same painter, and they do not know about each other, all calling this
    // function)
    //
    // Might be called at unusual times, e.g. when the previous frame is submitted.
    // Do not make assumptions that this directly corresponds to QRhi::beginFrame().
    //
    // Or it might not be called at all before the very first frame when the
    // renderer has just been created.

    rhiCtx->passId = 0;
    rhiCtx->frameCount++;

    resetForPass();

    resetDebugCounters();

    for (auto it = rhiCtx->cachedPathGroups.begin(), end = rhiCtx->cachedPathGroups.end(); it != end; ++it) {
        it->usesStrokeDistances = false;
    }
}

void QCPainterRhiRenderer::resetDebugCounters()
{
    logFillDrawCallCount = 0;
    logStrokeDrawCallCount = 0;
    logTextDrawCallCount = 0;
    logFillTriCount = 0;
    logStrokeTriCount = 0;
    logTextTriCount = 0;
    logPathGroupUploadSize = 0;
    logPathGroupRebuildCount = 0;
}

void QCPainterRhiRenderer::syncDebugCounters()
{
    QCanvasPainterPrivate *pd = QCanvasPainterPrivate::get(m_painter);
    auto &dc(ctx->debugCounters);

    dc.fillDrawCallCount = logFillDrawCallCount;
    dc.strokeDrawCallCount = logStrokeDrawCallCount;
    dc.textDrawCallCount = logTextDrawCallCount;
    dc.fillTriangleCount = logFillTriCount;
    dc.strokeTriangleCount = logStrokeTriCount;
    dc.textTriangleCount = logTextTriCount;
    dc.drawCallCount = logFillDrawCallCount + logStrokeDrawCallCount + logTextDrawCallCount;
    dc.triangleCount = logFillTriCount + logStrokeTriCount + logTextTriCount;

    dc.imageMemoryUsage = pd->m_imageTracker.dataAmount() / 1000;
    dc.imageCount = pd->m_imageTracker.size();

    dc.pathGroupCount = rhiCtx->cachedPathGroups.count();
    dc.cachedSubpathCount = 0;
    dc.cachedPathVertexDataSize = 0;
    for (auto it = rhiCtx->cachedPathGroups.cbegin(), end = rhiCtx->cachedPathGroups.cend(); it != end; ++it) {
        dc.cachedSubpathCount += it->totalSubpathCount;
        dc.cachedPathVertexDataSize += it->cachedVertexDataBytes;
    }
    dc.pathGroupUploadSize = logPathGroupUploadSize;
    dc.pathGroupBufferRebuildCount = logPathGroupRebuildCount;
}

// When hasDrawCalls() is false, it effectively means that
// endPrepare() and render() would not do anything meaningful.
bool QCPainterRhiRenderer::hasDrawCalls() const
{
    return rhiCtx && rhiCtx->callsCount > 0;
}

bool QCPainterRhiRenderer::testFlag(RenderFlag flag) const
{
    return rhiCtx->flags.testFlag(flag);
}

void QCPainterRhiRenderer::setFlag(RenderFlags flag, bool enable)
{
    if (rhiCtx) {
        if (enable)
            rhiCtx->flags |= flag;
        else
            rhiCtx->flags &= ~flag;

        // Note: renderCreate doesn't seem to be required
        //renderCreate();
    }
}

QCPainterRhiRenderer::RenderFlags QCPainterRhiRenderer::flags() const
{
    return rhiCtx ? rhiCtx->flags : QCPainterRhiRenderer::RenderFlags();
}

// Returns hash int of those render flag properties
// that affect fill/stroke path caching.
int QCPainterRhiRenderer::flagsCacheProps() const
{
    int flags = 0;
    flags += (rhiCtx->flags & RenderFlag::Antialiasing) * RenderFlag::Antialiasing;
    flags += (rhiCtx->flags & RenderFlag::StencilStrokes) * RenderFlag::StencilStrokes;
    flags += (rhiCtx->flags & RenderFlag::WindingEnforce) * RenderFlag::WindingEnforce;
    return flags;
}

bool QCPainterRhiRenderer::isPathCachedForFill(QCanvasPath *path, int pathGroup, const QCState &state,
                                               QCanvasPainter::FillRule fillRule)
{
    auto it = rhiCtx->cachedPathGroups.constFind(pathGroup);
    if (it != rhiCtx->cachedPathGroups.cend()) {
        const QCanvasPathPrivate *pathd = QCanvasPathPrivate::get(path);
        auto pit = it->cachedPaths.constFind(pathd->serialNumber);
        if (pit != it->cachedPaths.cend()) {
            auto fit = pit->fill.constFind(fillCacheProps(state, fillRule));
            return fit != pit->fill.cend() && fit->version == QCRhiCachedPathVersion::of(pathd);
        }
    }
    return false;
}

bool QCPainterRhiRenderer::isPathCachedForStroke(QCanvasPath *path, int pathGroup, const QCState &state)
{
    auto it = rhiCtx->cachedPathGroups.constFind(pathGroup);
    if (it != rhiCtx->cachedPathGroups.cend()) {
        const QCanvasPathPrivate *pathd = QCanvasPathPrivate::get(path);
        auto pit = it->cachedPaths.constFind(pathd->serialNumber);
        if (pit != it->cachedPaths.cend()) {
            auto sit = pit->stroke.constFind(strokeCacheProps(state));
            // Not cached if the brush needs distances or frames the cached
            // data lacks
            return sit != pit->stroke.cend() && sit->version == QCRhiCachedPathVersion::of(pathd)
                    && sit->strokeData >= strokeDataNeeded(state);
        }
    }
    return false;
}

QCCachedPathFillProperties QCPainterRhiRenderer::fillCacheProps(const QCState &state,
                                                                QCanvasPainter::FillRule fillRule) const
{
    // See QCCachedPathFillProperties::scale and QCPainterEngine::fill(): the
    // antialiasing fringe is in device pixels.
    const bool fringe = testFlag(QCPainterRhiRenderer::Antialiasing) && state.antialias > 0.0f;
    return { state.antialias, flagsCacheProps(),
             fringe ? quantizedScale(getAverageScale(state.transform)) : 0.0f,
             fringe && fillRule == QCanvasPainter::FillRule::EvenOdd, m_e->ctx.devicePxRatio };
}

// What expandStroke() should calculate: what the brush uses, or more if the
// cached stroke data of the path has it, so that the data is not rebuilt
QCStrokeData QCPainterRhiRenderer::strokeDataNeeded(const QCState &state, QCanvasPath *path, int pathGroup) const
{
    QCStrokeData result = QCStrokeData::None;
    const QCanvasCustomBrushPrivate *customStrokePriv = customBrushPrivate(state.customStroke);
    if (customStrokePriv && customStrokePriv->isValid()) {
        const QCanvasShaderProgram *program = customStrokePriv->program.get();
        if (program->usesStrokeFrame())
            return QCStrokeData::Frames;
        if (program->usesStrokeDistance())
            result = QCStrokeData::Distances;
    }
    if (!path || pathGroup == -1)
        return result;
    auto it = rhiCtx->cachedPathGroups.constFind(pathGroup);
    if (it == rhiCtx->cachedPathGroups.cend())
        return result;
    auto pit = it->cachedPaths.constFind(QCanvasPathPrivate::get(path)->serialNumber);
    if (pit == it->cachedPaths.cend())
        return result;
    auto sit = pit->stroke.constFind(strokeCacheProps(state));
    return sit != pit->stroke.cend() ? std::max(result, sit->strokeData) : result;
}

// The stroke inputs of a call are packed: the stroke distance buffers hold
// only the calls using them. For those, this gives the first vertex of the
// call in the vertex buffer and in the distance buffer, where both buffers
// are bound, and returns true.
bool QCPainterRhiRenderer::strokeInputBases(const QCRHICall *call, int *vertexBase,
                                            int *distanceBase) const
{
    if (call->type != CallStroke || !call->program || !call->program->usesStrokeDistance())
        return false;
    if (call->pathGroup != -1) {
        const QCRhiCachedPathGroup &cpg = rhiCtx->cachedPathGroups[call->pathGroup];
        const auto e = cpg.strokeEntries.constFind(call->pathGroupEntryId);
        const bool placed = e != cpg.strokeEntries.cend();
        *vertexBase = int(placed ? std::max<qint64>(e->vertexOffset, 0) : 0) + call->stripOffset;
        *distanceBase = int(placed ? std::max<qint64>(e->distanceOffset, 0) : 0);
    } else {
        *vertexBase = call->stripOffset;
        *distanceBase = call->distanceOffset;
    }
    return true;
}
QCCachedPathStrokeProperties QCPainterRhiRenderer::strokeCacheProps(const QCState &state) const
{
    // The offset doesn't matter for solid strokes
    qreal lineDashOffset = 0.0;
    if (!state.lineDash.isEmpty()) {
        const qreal patternLength = std::accumulate(state.lineDash.cbegin(), state.lineDash.cend(), 0.0);
        if (patternLength > 0.0) {
            lineDashOffset = std::fmod(state.lineDashOffset, patternLength);
            if (lineDashOffset < 0.0)
                lineDashOffset += patternLength;
        }
    }
    // See QCCachedPathStrokeProperties::scale and QCPainterEngine::stroke():
    // the antialiasing fringe, the width that is the minimum for the antialiasing
    // and the maximum width are in device pixels. The segments of round caps
    // and joins are divided with a tolerance in device pixels, so that they are
    // as smooth at all scales as without a path group.
    const float scale = quantizedScale(getAverageScale(state.transform));
    const float widthInPixels = state.strokeWidth * scale;
    const bool fringe = testFlag(QCPainterRhiRenderer::Antialiasing) && state.antialias > 0.0f;
    const bool round = state.lineCap == QCanvasPainter::LineCap::Round
                       || state.lineJoin == QCanvasPainter::LineJoin::Round;
    const bool sizedInPixels = fringe || round || widthInPixels < state.antialias
                               || widthInPixels > QCPAINTER_MAX_STROKE_WIDTH;
    return { state.antialias, state.strokeWidth, state.lineCap, state.lineJoin, flagsCacheProps(),
             state.lineDash, lineDashOffset, sizedInPixels ? scale : 0.0f, m_e->ctx.devicePxRatio };
}

void QCPainterRhiRenderer::removePathGroup(int pathGroup)
{
    auto it = rhiCtx->cachedPathGroups.constFind(pathGroup);
    if (it != rhiCtx->cachedPathGroups.cend()) {
        for (QRhiBuffer *buf : { it->fillVertices.buf, it->fillIndices.buf,
                                 it->strokeVertices.buf, it->strokeDistances.buf }) {
            if (buf)
                buf->deleteLater();
        }
        rhiCtx->cachedPathGroups.erase(it);
    }
}

static inline bool isCompressedFormat(QRhiTexture::Format format)
{
    return (format >= QRhiTexture::BC1 && format <= QRhiTexture::BC7)
            || (format >= QRhiTexture::ETC2_RGB8 && format <= QRhiTexture::ETC2_RGBA8)
            || (format >= QRhiTexture::ASTC_4x4 && format <= QRhiTexture::ASTC_12x12);
}

static void compressedFormatInfo(QRhiTexture::Format format, QSize size, quint32 *bpl, quint32 *byteSize, QSize *blockDim)
{
    int xdim = 4;
    int ydim = 4;
    quint32 blockSize = 0;

    switch (format) {
    case QRhiTexture::BC1:
        blockSize = 8;
        break;
    case QRhiTexture::BC2:
        blockSize = 16;
        break;
    case QRhiTexture::BC3:
        blockSize = 16;
        break;
    case QRhiTexture::BC4:
        blockSize = 8;
        break;
    case QRhiTexture::BC5:
        blockSize = 16;
        break;
    case QRhiTexture::BC6H:
        blockSize = 16;
        break;
    case QRhiTexture::BC7:
        blockSize = 16;
        break;

    case QRhiTexture::ETC2_RGB8:
        blockSize = 8;
        break;
    case QRhiTexture::ETC2_RGB8A1:
        blockSize = 8;
        break;
    case QRhiTexture::ETC2_RGBA8:
        blockSize = 16;
        break;

    case QRhiTexture::ASTC_4x4:
        blockSize = 16;
        break;
    case QRhiTexture::ASTC_5x4:
        blockSize = 16;
        xdim = 5;
        break;
    case QRhiTexture::ASTC_5x5:
        blockSize = 16;
        xdim = ydim = 5;
        break;
    case QRhiTexture::ASTC_6x5:
        blockSize = 16;
        xdim = 6;
        ydim = 5;
        break;
    case QRhiTexture::ASTC_6x6:
        blockSize = 16;
        xdim = ydim = 6;
        break;
    case QRhiTexture::ASTC_8x5:
        blockSize = 16;
        xdim = 8;
        ydim = 5;
        break;
    case QRhiTexture::ASTC_8x6:
        blockSize = 16;
        xdim = 8;
        ydim = 6;
        break;
    case QRhiTexture::ASTC_8x8:
        blockSize = 16;
        xdim = ydim = 8;
        break;
    case QRhiTexture::ASTC_10x5:
        blockSize = 16;
        xdim = 10;
        ydim = 5;
        break;
    case QRhiTexture::ASTC_10x6:
        blockSize = 16;
        xdim = 10;
        ydim = 6;
        break;
    case QRhiTexture::ASTC_10x8:
        blockSize = 16;
        xdim = 10;
        ydim = 8;
        break;
    case QRhiTexture::ASTC_10x10:
        blockSize = 16;
        xdim = ydim = 10;
        break;
    case QRhiTexture::ASTC_12x10:
        blockSize = 16;
        xdim = 12;
        ydim = 10;
        break;
    case QRhiTexture::ASTC_12x12:
        blockSize = 16;
        xdim = ydim = 12;
        break;

    default:
        qWarning("Unhandled compressed texture format %d in QCanvasPainter compressedFormatInfo", int(format));
        break;
    }

    const quint32 wblocks = uint((size.width() + xdim - 1) / xdim);
    const quint32 hblocks = uint((size.height() + ydim - 1) / ydim);

    if (bpl)
        *bpl = wblocks * blockSize;
    if (byteSize)
        *byteSize = wblocks * hblocks * blockSize;
    if (blockDim)
        *blockDim = QSize(xdim, ydim);
}

void QCPainterRhiRenderer::textureFormatInfo(QRhiTexture::Format format, QSize size,
                                             quint32 *bpl, quint32 *byteSize, quint32 *bytesPerPixel)
{
    if (isCompressedFormat(format)) {
        compressedFormatInfo(format, size, bpl, byteSize, nullptr);
        return;
    }

    quint32 bpc = 0;
    switch (format) {
    case QRhiTexture::RGBA8:
        bpc = 4;
        break;
    case QRhiTexture::BGRA8:
        bpc = 4;
        break;
    case QRhiTexture::R8:
        bpc = 1;
        break;
    case QRhiTexture::RG8:
        bpc = 2;
        break;
    case QRhiTexture::R16:
        bpc = 2;
        break;
    case QRhiTexture::RG16:
        bpc = 4;
        break;
    case QRhiTexture::RED_OR_ALPHA8:
        bpc = 1;
        break;

    case QRhiTexture::RGBA16F:
        bpc = 8;
        break;
    case QRhiTexture::RGBA32F:
        bpc = 16;
        break;
    case QRhiTexture::R16F:
        bpc = 2;
        break;
    case QRhiTexture::R32F:
        bpc = 4;
        break;

    case QRhiTexture::RGB10A2:
        bpc = 4;
        break;

    case QRhiTexture::D16:
        bpc = 2;
        break;
    case QRhiTexture::D24:
    case QRhiTexture::D24S8:
    case QRhiTexture::D32F:
        bpc = 4;
        break;

    case QRhiTexture::D32FS8:
        bpc = 8;
        break;

    case QRhiTexture::R8SI:
    case QRhiTexture::R8UI:
        bpc = 1;
        break;
    case QRhiTexture::R32SI:
    case QRhiTexture::R32UI:
        bpc = 4;
        break;
    case QRhiTexture::RG32SI:
    case QRhiTexture::RG32UI:
        bpc = 8;
        break;
    case QRhiTexture::RGBA32SI:
    case QRhiTexture::RGBA32UI:
        bpc = 16;
        break;

    default:
        qWarning("Unhandled texture format %d in QCanvasPainter textureFormatInfo", int(format));
        break;
    }

    if (bpl)
        *bpl = uint(size.width()) * bpc;
    if (byteSize)
        *byteSize = uint(size.width() * size.height()) * bpc;
    if (bytesPerPixel)
        *bytesPerPixel = bpc;
}

bool operator==(const QCRhiCanvas &a, const QCRhiCanvas &b) noexcept
{
    if (a.tex != b.tex
        || a.msaaColorBuffer != b.msaaColorBuffer
        || a.ds != b.ds
        || a.rt != b.rt
        || a.rp != b.rp
        || a.flags != b.flags
        || (a.tex && b.tex && a.tex->globalResourceId() != b.tex->globalResourceId()))
    {
        return false;
    }
    return true;
}

bool operator!=(const QCRhiCanvas &a, const QCRhiCanvas &b) noexcept
{
    return !(a == b);
}

QCanvasOffscreenCanvas QCPainterRhiRenderer::createCanvas(QSize pixelSize, int sampleCount, QCanvasOffscreenCanvas::Flags flags)
{
    QCanvasOffscreenCanvas canvas;
    if (!rhiCtx || !rhiCtx->rhi) {
        qWarning("Cannot create a canvas without a QRhi");
        return canvas;
    }

    if (sampleCount > 1) {
        if (flags.testFlag(QCanvasOffscreenCanvas::Flag::PreserveContents)) {
            qWarning("PreserveContents is not supported for multisample canvas");
            flags.setFlag(QCanvasOffscreenCanvas::Flag::PreserveContents, false);
        }
        if (flags.testFlag(QCanvasOffscreenCanvas::Flag::MipMaps)) {
            qWarning("MipMaps are not supported for multisample canvas");
            flags.setFlag(QCanvasOffscreenCanvas::Flag::MipMaps, false);
        }
    }

    QRhiTexture::Flags textureFlags = QRhiTexture::RenderTarget | QRhiTexture::UsedAsTransferSource;
    if (flags.testFlag(QCanvasOffscreenCanvas::Flag::MipMaps))
        textureFlags |= QRhiTexture::MipMapped | QRhiTexture::UsedWithGenerateMips;

    std::unique_ptr<QRhiTexture> tex(rhiCtx->rhi->newTexture(QRhiTexture::RGBA8, pixelSize, 1, textureFlags));
    if (!tex->create())
        return canvas;

    std::unique_ptr<QRhiRenderBuffer> msaaColorBuffer;
    if (sampleCount > 1) {
        msaaColorBuffer.reset(rhiCtx->rhi->newRenderBuffer(QRhiRenderBuffer::Color, pixelSize, sampleCount));
        if (!msaaColorBuffer->create())
            return canvas;
    }

    std::unique_ptr<QRhiRenderBuffer> ds(rhiCtx->rhi->newRenderBuffer(QRhiRenderBuffer::DepthStencil, pixelSize, sampleCount));
    if (!ds->create())
        return canvas;

    QRhiTextureRenderTargetDescription rtDesc;
    if (sampleCount <= 1) {
        rtDesc.setColorAttachments({ tex.get() });
    } else {
        QRhiColorAttachment att(msaaColorBuffer.get());
        att.setResolveTexture(tex.get());
        rtDesc.setColorAttachments({ att });
    }
    rtDesc.setDepthStencilBuffer(ds.get());

    QRhiTextureRenderTarget::Flags rtFlags;
    if (flags.testFlag(QCanvasOffscreenCanvas::Flag::PreserveContents)) {
        // See PreserveColorContents docs for the downsides. With tiled GPUs
        // this likely has a performance hit. And with MSAA it may not work at
        // all (like if the GLES extension is used so that msaaColorBuffer will
        // not have any actual contents whatsoever; nothing to preserve either...).
        rtFlags |= QRhiTextureRenderTarget::PreserveColorContents;
    }

    std::unique_ptr<QRhiTextureRenderTarget> rt(rhiCtx->rhi->newTextureRenderTarget(rtDesc, rtFlags));
    std::unique_ptr<QRhiRenderPassDescriptor> rp(rt->newCompatibleRenderPassDescriptor());
    rt->setRenderPassDescriptor(rp.get());
    if (!rt->create())
        return canvas;

    QCanvasOffscreenCanvasPrivate *cd = QCanvasOffscreenCanvasPrivate::get(&canvas);
    cd->rhiCanvas.tex = tex.release();
    cd->rhiCanvas.msaaColorBuffer = sampleCount > 1 ? msaaColorBuffer.release() : nullptr;
    cd->rhiCanvas.ds = ds.release();
    cd->rhiCanvas.rt = rt.release();
    cd->rhiCanvas.rp = rp.release();
    cd->rhiCanvas.flags = flags;

    m_canvases.append(cd->rhiCanvas);
    return canvas;
}

void QCRhiCanvas::destroy()
{
    delete rp;
    delete rt;
    delete ds;
    delete msaaColorBuffer;
    delete tex;
}

void QCPainterRhiRenderer::destroyCanvas(QCanvasOffscreenCanvas &canvas)
{
    // no detach!
    QCanvasOffscreenCanvasPrivate *cd = QCanvasOffscreenCanvasPrivate::get(&canvas);

    m_canvases.removeOne(cd->rhiCanvas);

    cd->rhiCanvas.destroy();
    cd->rhiCanvas = {}; // canvas, incl. shared ones, becomes a null canvas
}

QRhiRenderTarget *QCPainterRhiRenderer::canvasRenderTarget(const QCanvasOffscreenCanvas &canvas)
{
    const QCanvasOffscreenCanvasPrivate *cd = QCanvasOffscreenCanvasPrivate::get(&canvas);
    return cd->rhiCanvas.rt;
}

void QCPainterRhiRenderer::recordCanvasRenderPass(QRhiCommandBuffer *cb, const QCanvasOffscreenCanvas &canvas)
{
    cb->debugMarkBegin("QC Canvas render pass"_ba);
    cb->beginPass(canvasRenderTarget(canvas), canvas.fillColor(), { 1.0f, 0 });
    render();
    cb->endPass();
    cb->debugMarkEnd();
}

void QCPainterRhiRenderer::grabCanvas(const QCanvasOffscreenCanvas &canvas, const QObject *context,
                                      QtPrivate::SlotObjUniquePtr callback, QRhiCommandBuffer *maybeCb)
{
    if (canvas.isNull()) {
        qWarning("Cannot grab null canvas");
        return;
    }

    m_canvasGrabs.push_back(std::make_unique<QCRhiCanvasGrab>());
    QCRhiCanvasGrab *grab = m_canvasGrabs.back().get();
    grab->callback = std::move(callback);
    grab->context = context;
    grab->hasContext = context != nullptr;

    auto callbackInvoker = [this, grab] {
        // When a context object was given and it got destroyed in the meantime,
        // the grab is cancelled: the callback is not invoked. The node itself
        // must be kept alive until this point regardless, because the QRhi may
        // still be writing to grab->readbackResult.
        if (!grab->hasContext || !grab->context.isNull()) {
            const QRhiReadbackResult &readbackResult(grab->readbackResult);
            // assume QRhiTexture::RGBA8
            QImage image(reinterpret_cast<const uchar *>(readbackResult.data.constData()),
                            readbackResult.pixelSize.width(),
                            readbackResult.pixelSize.height(),
                            QImage::Format_RGBA8888);
            if (rhiCtx->rhi->isYUpInFramebuffer())
                image.flip();
            void *args[] = { nullptr, &image };
            // image may still reference the readback data, so invoke before dropping the node
            grab->callback->call(const_cast<QObject *>(grab->context.data()), args);
        }
        for (auto it = m_canvasGrabs.begin(); it != m_canvasGrabs.end(); ++it) {
            if (it->get() == grab) {
                m_canvasGrabs.erase(it);
                break;
            }
        }
    };

    QRhi *rhi = rhiCtx->rhi;
    if (maybeCb) {
        // A frame is being recorded already.
        grab->readbackResult.completed = callbackInvoker;
        QRhiResourceUpdateBatch *u = rhi->nextResourceUpdateBatch();
        u->readBackTexture({ canvas.texture() }, &grab->readbackResult);
        maybeCb->resourceUpdate(u);
        // callback might be invoked later. In a future frame, possibly.
    } else {
        // Outside a frame.
        grab->readbackResult.completed = nullptr;
        QRhiCommandBuffer *cb;
        rhi->beginOffscreenFrame(&cb);
        QRhiResourceUpdateBatch *u = rhi->nextResourceUpdateBatch();
        u->readBackTexture({ canvas.texture() }, &grab->readbackResult);
        cb->resourceUpdate(u);
        rhi->endOffscreenFrame();

        // The readback result callback would have been invoked from
        // endOffscreenFrame. We disabled that by leaving 'completed' unset.
        // This is because depending on what the callback does, it might be too
        // early to be invoked then. Consider opening a QFileDialog, which in
        // turn triggers paints on some other window, which in turn start a new
        // frame repainting a widget or Quick window using QRhi, while
        // endOffscreenFrame() is not fully finished. Probably should be
        // improved in qtbase. Until then, invoke the callback manually now that
        // endOffscreenFrame has returned.

        callbackInvoker();
    }
}

void QCPainterRhiRenderer::recordRenderPass(QRhiCommandBuffer *cb, QRhiRenderTarget *rt, QColor clearColor)
{
    cb->debugMarkBegin("QC render pass"_ba);
    cb->beginPass(rt, clearColor, { 1.0f, 0 });
    render();
    cb->endPass();
    cb->debugMarkEnd();
}

bool QCPainterRhiRenderer::isYUpInNDC() const
{
    return rhiCtx->rhi->isYUpInNDC();
}

QT_END_NAMESPACE
