// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only
// Qt-Security score:critical reason:data-parser

#include "qcanvasshaderprogram_p.h"
#include "qcanvasimage_p.h"
#include <QtCore/qfile.h>
#include <QtCore/qfileinfo.h>
#include <QtCore/qhash.h>
#include <QtCore/qjsonarray.h>
#include <QtCore/qjsondocument.h>
#include <QtCore/qjsonobject.h>
#include <QtCore/qloggingcategory.h>
#include <QtCore/qmutex.h>
#include <QtCore/qdebug.h>
#include <QtCore/qelapsedtimer.h>
#include <QtCore/qpoint.h>
#include <QtCore/qrect.h>
#include <QtCore/qsize.h>
#include <QtGui/qcolor.h>
#include <QtGui/qmatrix4x4.h>
#include <QtGui/qtransform.h>
#include <QtGui/qvectornd.h>
#include <algorithm>
#include <optional>

QT_BEGIN_NAMESPACE

using namespace Qt::StringLiterals;

Q_STATIC_LOGGING_CATEGORY(lcCustomShader, "qt.canvaspainter.customshader")

namespace {

struct QCanvasShaderProgramCache
{
    QMutex mutex;
    // Brushes with the same shaders share the program, and so the pipelines.
    // Weak, the renderers keep the programs they use, see
    // QCPainterRhiRenderer::useProgram().
    QHash<std::pair<int, std::pair<QShader, QShader>>, std::weak_ptr<const QCanvasShaderProgram>>
            programs;
    // Shaders loaded from the resource system never change, cache those.
    QHash<QString, QShader> resourceShaders;
    QHash<QString, std::shared_ptr<const QCanvasShaderProgram::ShaderFile>> resourceShaderFiles;
};

static bool isResourcePath(const QString &fileName)
{
    return fileName.startsWith(u':') || fileName.startsWith(u"qrc:");
}

Q_GLOBAL_STATIC(QCanvasShaderProgramCache, programCache)

} // namespace

std::shared_ptr<const QCanvasShaderProgram>
QCanvasShaderProgram::get(Kind kind, const QShader &fragmentShader, const QShader &vertexShader)
{
    if (!fragmentShader.isValid() && !vertexShader.isValid())
        return { };

    QCanvasShaderProgramCache *cache = programCache();
    QMutexLocker locker(&cache->mutex);
    const auto key = std::make_pair(int(kind), std::make_pair(fragmentShader, vertexShader));
    if (auto program = cache->programs.value(key).lock())
        return program;

    // Drop the entries of the programs that are gone
    using Programs = decltype(cache->programs);
    cache->programs.removeIf([](Programs::iterator it) { return it.value().expired(); });
    auto program = std::make_shared<const QCanvasShaderProgram>(kind, fragmentShader, vertexShader);
    cache->programs.insert(key, program);
    return program;
}

QShader QCanvasShaderProgram::loadShader(const QString &fileName, Kind kind)
{
    if (fileName.isEmpty())
        return QShader();

    const bool isResource = isResourcePath(fileName);
    QCanvasShaderProgramCache *cache = programCache();
    if (isResource) {
        QMutexLocker locker(&cache->mutex);
        auto it = cache->resourceShaders.constFind(fileName);
        if (it != cache->resourceShaders.cend())
            return *it;
    }

    QFile f(fileName);
    if (!f.open(QIODevice::ReadOnly)) {
        qWarning().nospace() << className(kind) << ": Unable to load shader: " << fileName;
        return QShader();
    }
    const QShader shader = QShader::fromSerialized(f.readAll());
    if (!shader.isValid()) {
        qWarning().nospace() << className(kind) << ": Not a valid .qsb file: " << fileName;
        return QShader();
    }

    if (isResource) {
        QMutexLocker locker(&cache->mutex);
        cache->resourceShaders.insert(fileName, shader);
    }
    return shader;
}

// Converts a default value from the brush file to what
// QCanvasShaderParameters::writeUniform() accepts.
static QVariant defaultValue(const QString &type, const QJsonValue &value)
{
    if (type == QLatin1StringView("color")) {
        const QJsonArray c = value.toArray();
        if (c.size() != 4)
            return QVariant();
        return QColor::fromRgbF(c.at(0).toDouble(), c.at(1).toDouble(), c.at(2).toDouble(),
                                c.at(3).toDouble());
    }
    if (value.isBool())
        return value.toBool();
    if (value.isDouble()) {
        if (type == QLatin1StringView("int"))
            return value.toInt();
        if (type == QLatin1StringView("uint"))
            return uint(value.toInteger());
        return float(value.toDouble());
    }
    // Vectors and matrices (column-major) as a list of components
    return value.toArray().toVariantList();
}

std::shared_ptr<const QCanvasShaderProgram::ShaderFile>
QCanvasShaderProgram::loadShaderFile(const QString &fileName, Kind kind)
{
    const bool isResource = isResourcePath(fileName);
    QCanvasShaderProgramCache *cache = programCache();
    if (isResource) {
        QMutexLocker locker(&cache->mutex);
        auto it = cache->resourceShaderFiles.constFind(fileName);
        if (it != cache->resourceShaderFiles.cend()) {
            if ((*it)->kind == kind)
                return *it;
            qWarning().nospace().noquote()
                    << className(kind) << ": " << fileName << " is not a brush file";
            return { };
        }
    }

    QFile f(fileName);
    if (!f.open(QIODevice::ReadOnly)) {
        qWarning().nospace() << className(kind) << ": Unable to load file: " << fileName;
        return { };
    }
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &parseError);
    const QJsonObject root = doc.object();
    if (parseError.error != QJsonParseError::NoError) {
        qWarning().nospace() << className(kind) << ": Not a valid file: " << fileName << ' '
                             << parseError.errorString();
        return { };
    }
    if (root.value(u"version").toInt() != 1) {
        qWarning().nospace() << className(kind) << ": Unsupported file version: " << fileName;
        return { };
    }
    // The kind of the shaders, brush by default
    const QString kindName = root.value(u"kind").toString(u"brush"_s);
    if (kindName != u"brush"_s) {
        qWarning().nospace().noquote()
                << className(kind) << ": " << fileName << " is a " << kindName << " file";
        return { };
    }

    // The shaders are relative to the brush file
    const QString dir = QFileInfo(fileName).path() + u'/';
    auto file = std::make_shared<ShaderFile>();
    file->kind = kind;
    file->fragmentShader = loadShader(dir + root.value(u"fragmentShader").toString(), kind);
    if (!file->fragmentShader.isValid())
        return { };
    // A vertex shader named by the file is not optional
    const QString vertexShader = root.value(u"vertexShader").toString();
    if (!vertexShader.isEmpty()) {
        file->vertexShader = loadShader(dir + vertexShader, kind);
        if (!file->vertexShader.isValid())
            return { };
    }
    const QJsonArray uniforms = root.value(u"uniforms").toArray();
    for (const QJsonValue &u : uniforms) {
        const QJsonObject o = u.toObject();
        const QJsonValue value = o.value(u"default");
        if (value.isUndefined())
            continue;
        const QVariant v = defaultValue(o.value(u"type").toString(), value);
        if (v.isValid())
            file->defaults.append({ o.value(u"name").toString().toUtf8(), v });
    }

    if (isResource) {
        QMutexLocker locker(&cache->mutex);
        cache->resourceShaderFiles.insert(fileName, file);
    }
    return file;
}

QCanvasShaderProgram::QCanvasShaderProgram(Kind kind, const QShader &fragmentShader,
                                           const QShader &vertexShader)
    : m_fragmentShader(fragmentShader), m_vertexShader(vertexShader), m_kind(kind)
{
    static QAtomicInteger<quint32> idGenerator = 0;
    m_id = ++idGenerator;

    const char *cls = className(kind);
    // A vertex shader alone is not enough, the built-in fragment shaders
    // do not understand the custom brush uniforms.
    if (m_fragmentShader.isValid() && m_fragmentShader.stage() != QShader::FragmentStage) {
        qWarning("%s: The fragment shader is not a fragment stage shader", cls);
        m_valid = false;
    } else if (m_fragmentShader.isValid()) {
        reflect(m_fragmentShader, "fragment");
    } else {
        m_valid = false;
    }
    if (m_vertexShader.isValid()) {
        if (m_vertexShader.stage() != QShader::VertexStage) {
            qWarning("%s: The vertex shader is not a vertex stage shader", cls);
            m_valid = false;
        } else {
            reflect(m_vertexShader, "vertex");
        }
    }
    if (m_valid && m_vertexShader.isValid()) {
        checkUserUniformBlocks();
        checkVertexOutputs();
    }

    qCDebug(lcCustomShader) << "Created" << className(kind) << "program" << m_id
                            << "valid:" << m_valid
                            << "user uniform block size:" << m_userUniformBlockSize
                            << "uniforms:" << m_uniforms.size() << "textures:" << m_textures.size();
}

// The columns and rows of the uniform types that can be set, scalars and
// vectors have 1 column. Returns false for the other types.
static bool uniformShape(QShaderDescription::VariableType type, int *columns, int *rows)
{
    *columns = 1;
    switch (type) {
    case QShaderDescription::Float:
    case QShaderDescription::Int:
    case QShaderDescription::Uint:
    case QShaderDescription::Bool:
        *rows = 1;
        return true;
    case QShaderDescription::Vec2:
    case QShaderDescription::Int2:
    case QShaderDescription::Uint2:
    case QShaderDescription::Bool2:
        *rows = 2;
        return true;
    case QShaderDescription::Vec3:
    case QShaderDescription::Int3:
    case QShaderDescription::Uint3:
    case QShaderDescription::Bool3:
        *rows = 3;
        return true;
    case QShaderDescription::Vec4:
    case QShaderDescription::Int4:
    case QShaderDescription::Uint4:
    case QShaderDescription::Bool4:
        *rows = 4;
        return true;
    case QShaderDescription::Mat2:
        *columns = *rows = 2;
        return true;
    case QShaderDescription::Mat3:
        *columns = *rows = 3;
        return true;
    case QShaderDescription::Mat4:
        *columns = *rows = 4;
        return true;
    default:
        return false;
    }
}

// Whether the uniform fits in a block of blockSize bytes, so that writing
// and reading it stays inside the uniform data.
static bool isUniformLayoutValid(const QCanvasShaderProgram::Uniform &u, int blockSize)
{
    int columns = 1;
    int rows = 1;
    if (!uniformShape(u.type, &columns, &rows))
        return false;
    if (u.offset < 0 || u.size < 0 || u.offset > blockSize - u.size)
        return false;
    qint64 elementSize = rows * 4;
    if (columns > 1) {
        if (u.matrixStride < rows * 4)
            return false;
        elementSize += qint64(columns - 1) * u.matrixStride;
    }
    if (u.arraySize < 0)
        return false;
    if (u.arraySize == 0)
        return elementSize <= u.size;
    return u.arrayStride >= elementSize
            && qint64(u.arraySize - 1) * u.arrayStride + elementSize <= u.size;
}

void QCanvasShaderProgram::reflect(const QShader &shader, const char *stageName)
{
    const QShaderDescription desc = shader.description();
    const char *cls = className(m_kind);
    // The uniform blocks of the shader includes are versioned
    auto includeBlockName = [](int binding) -> const char * {
        switch (binding) {
        case VertexUniformBinding:
            return VertexUniformBlockName;
        case BrushCommonUniformBinding:
            return BrushCommonUniformBlockName;
        case VertexMatrixUniformBinding:
            return VertexMatrixUniformBlockName;
        default:
            return nullptr;
        }
    };
    // The textures of the shader includes: the image and the glyphs
    const quint32 internalSamplers = 0b1100u;

    for (const QShaderDescription::UniformBlock &block : desc.uniformBlocks()) {
        if (const char *expectedName = includeBlockName(block.binding)) {
            if (block.blockName != expectedName) {
                qWarning("%s: The %s shader was built against an incompatible version of the "
                         "shader interface (uniform block \"%s\", expected \"%s\"). Rebuild the "
                         "shader with qt_add_canvas_brush().",
                         cls, stageName, block.blockName.constData(), expectedName);
                m_valid = false;
            }
        } else if (block.binding == UserUniformBinding) {
            if (block.size <= 0 || block.size > MaxUserUniformBlockSize) {
                qWarning("%s: The uniform block of the %s shader is %d bytes, "
                         "the maximum is %d bytes.",
                         cls, stageName, block.size, MaxUserUniformBlockSize);
                m_valid = false;
                continue;
            }
            m_userUniformBlockSize = std::max(m_userUniformBlockSize, block.size);
            for (const QShaderDescription::BlockVariable &member : block.members) {
                if (uniform(member.name))
                    continue;
                int columns = 1;
                int rows = 1;
                if (!uniformShape(member.type, &columns, &rows) || member.arrayDims.size() > 1) {
                    qWarning("%s: Uniform \"%s\" is not supported, only float, int, uint, "
                             "and bool scalars and vectors, mat2, mat3, mat4, and single "
                             "dimension arrays of those are.",
                             cls, member.name.constData());
                    continue;
                }
                if (member.matrixIsRowMajor) {
                    qWarning("%s: Uniform \"%s\" is not supported, only column-major "
                             "matrices are.", cls, member.name.constData());
                    m_valid = false;
                    continue;
                }
                Uniform u;
                u.name = member.name;
                u.type = member.type;
                u.offset = member.offset;
                u.size = member.size;
                u.arraySize = member.arrayDims.isEmpty() ? 0 : member.arrayDims.first();
                u.arrayStride = member.arrayStride;
                // The reflection does not always provide the stride, the
                // elements of std140 arrays are evenly spaced though.
                if (u.arraySize > 0 && u.arrayStride == 0)
                    u.arrayStride = u.size / u.arraySize;
                u.matrixStride = member.matrixStride;
                // std140 matrix columns are vec4 aligned
                if (columns > 1 && u.matrixStride == 0)
                    u.matrixStride = 16;
                if (!isUniformLayoutValid(u, block.size)) {
                    qWarning("%s: Uniform \"%s\" in the %s shader has an invalid layout.",
                             cls, member.name.constData(), stageName);
                    m_valid = false;
                    continue;
                }
                m_uniforms.append(u);
            }
        }
    }

    // The stroke inputs of customfrag.glsl and customvert.glsl, by name so
    // that other inputs may use their locations. The frame needs the distance.
    for (const QShaderDescription::InOutVariable &input : desc.inputVariables()) {
        const bool frame =
                input.name == "qc_strokeFrameData" || input.name == "qc_strokeFrameInput";
        if (frame || input.name == "qc_strokeData" || input.name == "qc_strokeDistanceInput")
            m_usesStrokeDistance = true;
        if (frame)
            m_usesStrokeFrame = true;
    }

    for (const QShaderDescription::InOutVariable &sampler : desc.combinedImageSamplers()) {
        const int index = sampler.binding - FirstUserTextureBinding;
        if (index >= 0 && index < MaxUserTextures) {
            // The stages share the textures, by index and by name
            const auto other = std::find_if(m_textures.cbegin(), m_textures.cend(),
                                            [&](const Texture &t) {
                return t.index == index || t.name == sampler.name;
            });
            if (other == m_textures.cend()) {
                m_textureMask |= (1u << index);
                m_textures.append({ sampler.name, index });
            } else if (other->index != index || other->name != sampler.name) {
                qWarning("%s: Texture \"%s\" at index %d in the %s shader conflicts with "
                         "texture \"%s\" at index %d.",
                         cls, sampler.name.constData(), index, stageName,
                         other->name.constData(), other->index);
                m_valid = false;
            }
        } else if (sampler.binding < 0 || sampler.binding > 31
                   || !(internalSamplers & (1u << sampler.binding))) {
            qWarning("%s: Texture \"%s\" in the %s shader uses unsupported binding %d. Use "
                     "QC_TEXTURE(index, name) with an index from 0 to %d.",
                     cls, sampler.name.constData(), stageName, sampler.binding,
                     MaxUserTextures - 1);
            m_valid = false;
        }
    }
}

static std::optional<QShaderDescription::UniformBlock> userUniformBlock(const QShader &shader)
{
    const QList<QShaderDescription::UniformBlock> blocks = shader.description().uniformBlocks();
    for (const QShaderDescription::UniformBlock &block : blocks) {
        if (block.binding == QCanvasShaderProgram::UserUniformBinding)
            return block;
    }
    return std::nullopt;
}

// The stages share the uniform data, so the blocks of the brush uniforms must
// have the same layout: the same members, types, offsets and strides.
void QCanvasShaderProgram::checkUserUniformBlocks()
{
    const auto fragment = userUniformBlock(m_fragmentShader);
    const auto vertex = userUniformBlock(m_vertexShader);
    if (!fragment || !vertex)
        return;
    if (fragment->size != vertex->size || fragment->members != vertex->members) {
        qWarning("%s: The vertex and fragment shaders declare different uniform blocks. Use "
                 "the same QC_UNIFORMS block in both shaders.", className(m_kind));
        m_valid = false;
    }
}

static bool hasVariable(const QList<QShaderDescription::InOutVariable> &variables,
                        QByteArrayView name)
{
    return std::any_of(variables.cbegin(), variables.cend(),
                       [name](const auto &v) { return v.name == name; });
}

// A custom vertex shader must forward the inputs that the fragment shader
// reads. It does when the shaders are processed together by
// qt_add_canvas_brush(), but not a vertex shader of another brush.
void QCanvasShaderProgram::checkVertexOutputs()
{
    const QShaderDescription fragment = m_fragmentShader.description();
    const QShaderDescription vertex = m_vertexShader.description();
    if (hasVariable(fragment.inputVariables(), "qc_clipCoord")
        && !hasVariable(vertex.outputVariables(), "qc_clipCoord")) {
        qWarning("%s: The vertex shader does not forward the clipping position. Build the "
                 "shaders with qt_add_canvas_brush().", className(m_kind));
        m_valid = false;
        return;
    }
    for (const char *name : { "qc_strokeData", "qc_strokeFrameData" }) {
        if (hasVariable(fragment.inputVariables(), name)
            && !hasVariable(vertex.outputVariables(), name)) {
            qWarning("%s: The fragment shader uses the stroke inputs, which the vertex shader "
                     "does not forward. Build the shaders together with qt_add_canvas_brush().",
                     className(m_kind));
            m_valid = false;
            return;
        }
    }
}

const QCanvasShaderProgram::Uniform *QCanvasShaderProgram::uniform(QByteArrayView name) const
{
    for (const Uniform &u : m_uniforms) {
        if (u.name == name)
            return &u;
    }
    return nullptr;
}

const QCanvasShaderProgram::Texture *QCanvasShaderProgram::texture(QByteArrayView name) const
{
    for (const Texture &t : m_textures) {
        if (t.name == name)
            return &t;
    }
    return nullptr;
}

void QCanvasShaderProgram::warnNotDrawn() const
{
    // The other reasons were warned about when the program was created
    if (!m_fragmentShader.isValid()
        && !m_warnedNotDrawn.exchange(true, std::memory_order_relaxed)) {
        qWarning("%s: The brush has no fragment shader, and it is not drawn. A vertex shader "
                 "alone is not enough.",
                 className(m_kind));
    }
}

// ***** QCanvasShaderClock *****

qint64 QCanvasShaderClock::nowNs()
{
    // Static timer for all instances; thread-safe one-time initialization.
    static const QElapsedTimer timer = [] {
        QElapsedTimer t;
        t.start();
        return t;
    }();
    return timer.nsecsElapsed();
}

qreal QCanvasShaderClock::advance(qint64 frameNs)
{
    qint64 last = m_lastNs.loadAcquire();
    // Only the first caller with a newer timestamp adds the step, so the clock
    // advances once per frame even when shared by many brushes and renderers.
    while (frameNs > last) {
        if (m_lastNs.testAndSetOrdered(last, frameNs, last)) {
            if (last >= 0)
                m_timeNs.fetchAndAddOrdered(std::min(frameNs - last, MaxStepNs));
            break;
        }
    }
    return position();
}

// The unset textures share one image, so that they compare equal, see
// operator==()
static const QCanvasImage &unsetTexture()
{
    static const QCanvasImage image;
    return image;
}

QCanvasShaderParameters::QCanvasShaderParameters()
{
    std::fill(std::begin(textures), std::end(textures), unsetTexture());
}

void QCanvasShaderParameters::setProgram(std::shared_ptr<const QCanvasShaderProgram> newProgram)
{
    if (newProgram == program)
        return;
    // The uniforms start at zero
    uniformData.assign(newProgram ? newProgram->userUniformBlockSize() : 0, 0);
    std::fill(std::begin(textures), std::end(textures), unsetTexture());
    program = std::move(newProgram);
}

void QCanvasShaderParameters::setShaders(QCanvasShaderProgram::Kind kind,
                                         const QShader &fragmentShader, const QShader &vertexShader)
{
    setProgram(QCanvasShaderProgram::get(kind, fragmentShader, vertexShader));
}

void QCanvasShaderParameters::loadShaderFile(QCanvasShaderProgram::Kind kind,
                                             const QString &fileName)
{
    const auto file = QCanvasShaderProgram::loadShaderFile(fileName, kind);
    if (!file)
        return;
    setShaders(kind, file->fragmentShader, file->vertexShader);
    if (program) {
        for (const auto &[name, value] : file->defaults) {
            const QCanvasShaderProgram::Uniform *u = program->uniform(name);
            if (u && !writeUniform(*u, value)) {
                qWarning().nospace()
                        << QCanvasShaderProgram::className(kind) << ": Invalid default value for "
                        << name << " in " << fileName;
            }
        }
    }
}

void QCanvasShaderParameters::setAnimationRunning(bool running)
{
    if (animationRunning == running)
        return;
    if (running) {
        // A new clock, so that resuming does not affect other copies
        clock = std::make_shared<QCanvasShaderClock>(pausedTime);
    } else {
        pausedTime = animationTime();
        clock.reset();
    }
    animationRunning = running;
}

void QCanvasShaderParameters::setAnimationTime(qreal seconds)
{
    if (animationRunning) {
        // A new clock, so that seeking does not affect other copies
        clock = std::make_shared<QCanvasShaderClock>(seconds);
    } else {
        pausedTime = seconds;
    }
}

void QCanvasShaderParameters::writeRaw(const QCanvasShaderProgram::Uniform &u, const void *src,
                                       int size)
{
    Q_ASSERT(u.offset + size <= uniformData.size());
    memcpy(uniformData.data() + u.offset, src, size);
}

bool QCanvasShaderParameters::operator==(const QCanvasShaderParameters &other) const noexcept
{
    // The time of a running animation is not part of the value, but its clock
    // is, as starting and seeking make a new one
    if (program != other.program || animationRunning != other.animationRunning
        || (animationRunning ? clock != other.clock : pausedTime != other.pausedTime)
        || uniformData.size() != other.uniformData.size()
        || memcmp(uniformData.constData(), other.uniformData.constData(), uniformData.size()) != 0)
        return false;
    for (int i = 0; i < QCanvasShaderProgram::MaxUserTextures; ++i) {
        const QCanvasImage &a = textures[i];
        const QCanvasImage &b = other.textures[i];
        if (a.id() != b.id())
            return false;
        // Images not added to a painter by identity, as they can be
        // placeholders for images resolved later
        if (a.isNull() && QCanvasImagePrivate::get(&a) != QCanvasImagePrivate::get(&b))
            return false;
    }
    return true;
}

static void writeFloats(char *dst, std::initializer_list<float> values)
{
    memcpy(dst, values.begin(), values.size() * sizeof(float));
}

static void writeColumns(char *dst, int matrixStride, int columns, int rows,
                         const float *columnMajor)
{
    for (int c = 0; c < columns; ++c)
        memcpy(dst + c * matrixStride, columnMajor + c * rows, rows * sizeof(float));
}

static void storeTransform(char *dst, const QCanvasShaderProgram::Uniform &u, const QTransform &t)
{
    // GLSL matrices are column-major, a column holds a row of QTransform.
    const float m[9] = { float(t.m11()), float(t.m12()), float(t.m13()),
                         float(t.m21()), float(t.m22()), float(t.m23()),
                         float(t.m31()), float(t.m32()), float(t.m33()) };
    writeColumns(dst, u.matrixStride, 3, 3, m);
}

static void storeMatrix(char *dst, const QCanvasShaderProgram::Uniform &u, const QMatrix4x4 &m)
{
    writeColumns(dst, u.matrixStride, 4, 4, m.constData());
}

// Writes a vector or matrix (column-major) given as a list of components.
static bool writeComponents(char *dst, const QCanvasShaderProgram::Uniform &u,
                            const QVariantList &list)
{
    enum class Base { Float, Int, Uint, Bool };
    Base base = Base::Float;
    switch (u.type) {
    case QShaderDescription::Int:
    case QShaderDescription::Int2:
    case QShaderDescription::Int3:
    case QShaderDescription::Int4:
        base = Base::Int;
        break;
    case QShaderDescription::Uint:
    case QShaderDescription::Uint2:
    case QShaderDescription::Uint3:
    case QShaderDescription::Uint4:
        base = Base::Uint;
        break;
    case QShaderDescription::Bool:
    case QShaderDescription::Bool2:
    case QShaderDescription::Bool3:
    case QShaderDescription::Bool4:
        base = Base::Bool;
        break;
    default:
        break;
    }
    int columns = 1;
    int rows = 1;
    if (!uniformShape(u.type, &columns, &rows) || list.size() != columns * rows)
        return false;
    const int stride = columns > 1 ? u.matrixStride : 0;
    for (int c = 0; c < columns; ++c) {
        for (int r = 0; r < rows; ++r) {
            const QVariant &v = list.at(c * rows + r);
            char *p = dst + c * stride + r * 4;
            bool ok = true;
            switch (base) {
            case Base::Float: {
                const float f = v.toFloat(&ok);
                memcpy(p, &f, 4);
                break;
            }
            case Base::Int: {
                const qint32 i = v.toInt(&ok);
                memcpy(p, &i, 4);
                break;
            }
            case Base::Uint: {
                const quint32 i = v.toUInt(&ok);
                memcpy(p, &i, 4);
                break;
            }
            case Base::Bool: {
                const quint32 b = v.toBool() ? 1 : 0;
                memcpy(p, &b, 4);
                break;
            }
            }
            if (!ok)
                return false;
        }
    }
    return true;
}

// Colors can be given also as names, for example from QML
static QColor toColor(const QVariant &value)
{
    if (value.typeId() == QMetaType::QString)
        return QColor::fromString(value.toString()).toRgb();
    return value.value<QColor>().toRgb();
}

static bool writeElement(char *dst, const QCanvasShaderProgram::Uniform &u, const QVariant &value)
{
    const int typeId = value.typeId();
    if (typeId == QMetaType::QVariantList)
        return writeComponents(dst, u, value.toList());
    bool ok = true;
    switch (u.type) {
    case QShaderDescription::Float: {
        const float f = value.toFloat(&ok);
        if (ok)
            memcpy(dst, &f, sizeof(f));
        return ok;
    }
    case QShaderDescription::Int: {
        const qint32 i = value.toInt(&ok);
        if (ok)
            memcpy(dst, &i, sizeof(i));
        return ok;
    }
    case QShaderDescription::Uint: {
        const quint32 i = value.toUInt(&ok);
        if (ok)
            memcpy(dst, &i, sizeof(i));
        return ok;
    }
    case QShaderDescription::Bool: {
        // std140 bool is 4 bytes
        const quint32 b = value.toBool() ? 1 : 0;
        memcpy(dst, &b, sizeof(b));
        return true;
    }
    case QShaderDescription::Vec2:
        switch (typeId) {
        case QMetaType::QVector2D: {
            const QVector2D v = value.value<QVector2D>();
            writeFloats(dst, { v.x(), v.y() });
            return true;
        }
        case QMetaType::QPointF:
        case QMetaType::QPoint: {
            const QPointF p = value.toPointF();
            writeFloats(dst, { float(p.x()), float(p.y()) });
            return true;
        }
        case QMetaType::QSizeF:
        case QMetaType::QSize: {
            const QSizeF s = value.toSizeF();
            writeFloats(dst, { float(s.width()), float(s.height()) });
            return true;
        }
        default:
            return false;
        }
    case QShaderDescription::Vec3:
        switch (typeId) {
        case QMetaType::QVector3D: {
            const QVector3D v = value.value<QVector3D>();
            writeFloats(dst, { v.x(), v.y(), v.z() });
            return true;
        }
        case QMetaType::QColor:
        case QMetaType::QString: {
            const QColor c = toColor(value);
            if (!c.isValid())
                return false;
            const float a = c.alphaF();
            writeFloats(dst, { c.redF() * a, c.greenF() * a, c.blueF() * a });
            return true;
        }
        default:
            return false;
        }
    case QShaderDescription::Vec4:
        switch (typeId) {
        case QMetaType::QVector4D: {
            const QVector4D v = value.value<QVector4D>();
            writeFloats(dst, { v.x(), v.y(), v.z(), v.w() });
            return true;
        }
        case QMetaType::QColor:
        case QMetaType::QString: {
            const QColor c = toColor(value);
            if (!c.isValid())
                return false;
            const float a = c.alphaF();
            writeFloats(dst, { c.redF() * a, c.greenF() * a, c.blueF() * a, a });
            return true;
        }
        case QMetaType::QRectF:
        case QMetaType::QRect: {
            const QRectF r = value.toRectF();
            writeFloats(dst, { float(r.x()), float(r.y()), float(r.width()), float(r.height()) });
            return true;
        }
        default:
            return false;
        }
    case QShaderDescription::Int2: {
        // The floating point ones, for example from QML, are rounded
        qint32 v[2];
        if (typeId == QMetaType::QPoint || typeId == QMetaType::QPointF) {
            const QPoint p = value.toPoint();
            v[0] = p.x();
            v[1] = p.y();
        } else if (typeId == QMetaType::QSize || typeId == QMetaType::QSizeF) {
            const QSize s = value.toSize();
            v[0] = s.width();
            v[1] = s.height();
        } else {
            return false;
        }
        memcpy(dst, v, sizeof(v));
        return true;
    }
    case QShaderDescription::Mat3: {
        if (typeId != QMetaType::QTransform)
            return false;
        storeTransform(dst, u, value.value<QTransform>());
        return true;
    }
    case QShaderDescription::Mat4: {
        if (typeId != QMetaType::QMatrix4x4)
            return false;
        storeMatrix(dst, u, value.value<QMatrix4x4>());
        return true;
    }
    default:
        return false;
    }
}

static QVariant readElement(const char *src, const QCanvasShaderProgram::Uniform &u)
{
    auto f = [src](int i) {
        float v;
        memcpy(&v, src + i * sizeof(float), sizeof(float));
        return v;
    };
    switch (u.type) {
    case QShaderDescription::Float:
        return f(0);
    case QShaderDescription::Int: {
        qint32 i;
        memcpy(&i, src, sizeof(i));
        return i;
    }
    case QShaderDescription::Uint: {
        quint32 i;
        memcpy(&i, src, sizeof(i));
        return i;
    }
    case QShaderDescription::Bool: {
        quint32 b;
        memcpy(&b, src, sizeof(b));
        return b != 0;
    }
    case QShaderDescription::Vec2:
        return QVector2D(f(0), f(1));
    case QShaderDescription::Vec3:
        return QVector3D(f(0), f(1), f(2));
    case QShaderDescription::Vec4:
        return QVector4D(f(0), f(1), f(2), f(3));
    case QShaderDescription::Int2: {
        qint32 v[2];
        memcpy(v, src, sizeof(v));
        return QPoint(v[0], v[1]);
    }
    case QShaderDescription::Mat2: {
        // As a list of components in column-major order, like writeComponents()
        const int stride = u.matrixStride / int(sizeof(float));
        return QVariantList{ f(0), f(1), f(stride), f(stride + 1) };
    }
    case QShaderDescription::Mat3: {
        const int stride = u.matrixStride / int(sizeof(float));
        return QTransform(f(0), f(1), f(2), f(stride), f(stride + 1), f(stride + 2), f(2 * stride),
                          f(2 * stride + 1), f(2 * stride + 2));
    }
    case QShaderDescription::Mat4: {
        const int stride = u.matrixStride / int(sizeof(float));
        float m[16];
        for (int c = 0; c < 4; ++c) {
            for (int r = 0; r < 4; ++r)
                m[c * 4 + r] = f(c * stride + r);
        }
        // QMatrix4x4 takes the values in row-major order
        return QMatrix4x4(m).transposed();
    }
    case QShaderDescription::Int3:
    case QShaderDescription::Int4:
    case QShaderDescription::Uint2:
    case QShaderDescription::Uint3:
    case QShaderDescription::Uint4:
    case QShaderDescription::Bool2:
    case QShaderDescription::Bool3:
    case QShaderDescription::Bool4: {
        // Other vectors as a list of components
        const bool isInt = u.type >= QShaderDescription::Int3 && u.type <= QShaderDescription::Int4;
        const bool isUint =
                u.type >= QShaderDescription::Uint2 && u.type <= QShaderDescription::Uint4;
        const int count =
                (u.type == QShaderDescription::Uint2 || u.type == QShaderDescription::Bool2) ? 2
                : (u.type == QShaderDescription::Int3 || u.type == QShaderDescription::Uint3
                   || u.type == QShaderDescription::Bool3)
                ? 3
                : 4;
        QVariantList list;
        for (int i = 0; i < count; ++i) {
            quint32 v;
            memcpy(&v, src + i * 4, 4);
            if (isInt)
                list.append(qint32(v));
            else if (isUint)
                list.append(v);
            else
                list.append(v != 0);
        }
        return list;
    }
    default:
        // The reflection skips the other types
        return QVariant();
    }
}

bool QCanvasShaderParameters::writeUniform(const QCanvasShaderProgram::Uniform &u,
                                           const QVariant &value)
{
    Q_ASSERT(u.offset + u.size <= uniformData.size());
    // Written into a copy first, so that a value that fails part way does
    // not change the uniform
    QVarLengthArray<char, 256> staged(uniformData.constData() + u.offset,
                                      uniformData.constData() + u.offset + u.size);
    if (u.arraySize > 0) {
        if (!value.canConvert<QVariantList>())
            return false;
        const QVariantList list = value.value<QVariantList>();
        const qsizetype count = std::min(list.size(), qsizetype(u.arraySize));
        for (qsizetype i = 0; i < count; ++i) {
            if (!writeElement(staged.data() + i * u.arrayStride, u, list.at(i)))
                return false;
        }
    } else if (!writeElement(staged.data(), u, value)) {
        return false;
    }
    memcpy(uniformData.data() + u.offset, staged.constData(), u.size);
    return true;
}

QVariant QCanvasShaderParameters::readUniform(const QCanvasShaderProgram::Uniform &u) const
{
    const char *src = uniformData.constData() + u.offset;
    if (u.arraySize > 0) {
        QVariantList list;
        list.reserve(u.arraySize);
        for (int i = 0; i < u.arraySize; ++i)
            list.append(readElement(src + i * u.arrayStride, u));
        return list;
    }
    return readElement(src, u);
}

QT_END_NAMESPACE
