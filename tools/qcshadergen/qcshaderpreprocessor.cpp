// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only WITH Qt-GPL-exception-1.0
// Qt-Security score:insignificant reason:build-tool

#include "qcshaderpreprocessor.h"
#include "qcshaderbuiltins.h"
#include <QtCore/qfileinfo.h>
#include <QtCore/qjsonarray.h>
#include <algorithm>
#include <limits>
#include <optional>

QT_BEGIN_NAMESPACE

using namespace Qt::StringLiterals;

// Binding points, these must match with QCanvasShaderProgram.
static constexpr int UserUniformBinding = 5;
static constexpr int FirstUserTextureBinding = 6;
static constexpr int MaxUserTextures = 4;

static bool isIdentChar(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}

// Whether the line ending at the '\n' at pos continues on the next line
static bool continuesLine(QByteArrayView s, qsizetype pos)
{
    qsizetype prev = pos - 1;
    if (prev >= 0 && s.at(prev) == '\r')
        --prev;
    return prev >= 0 && s.at(prev) == '\\';
}

// The start of the logical line at pos, which includes the lines that end
// with a backslash before it
static qsizetype logicalLineStart(QByteArrayView s, qsizetype pos)
{
    qsizetype start = pos;
    while (start > 0 && (s.at(start - 1) != '\n' || continuesLine(s, start - 1)))
        --start;
    return start;
}

// The end of the logical line at pos: its '\n', or the end of s
static qsizetype logicalLineEnd(QByteArrayView s, qsizetype pos)
{
    qsizetype end = pos;
    while (end < s.size() && (s.at(end) != '\n' || continuesLine(s, end)))
        ++end;
    return end;
}

// The '#' of the preprocessor directive on the logical line at pos, or -1
static qsizetype directiveStart(QByteArrayView s, qsizetype pos)
{
    qsizetype i = logicalLineStart(s, pos);
    while (i < s.size() && (s.at(i) == ' ' || s.at(i) == '\t'))
        ++i;
    return i < s.size() && s.at(i) == '#' ? i : -1;
}

static QString builtinNameError(QByteArrayView name)
{
    return u"%1 is the name of a GLSL built-in function, which does not work with OpenGL. "
           "Use another name."_s.arg(QString::fromUtf8(name));
}

// Returns a copy of the source with the comments replaced by spaces, keeping
// the positions and line breaks, so that it can be searched without matching
// commented-out code.
static QByteArray stripComments(const QByteArray &source)
{
    QByteArray result = source;
    const qsizetype size = result.size();
    for (qsizetype i = 0; i < size; ++i) {
        if (result[i] == '"') {
            for (++i; i < size && result[i] != '"' && result[i] != '\n'; ++i) { }
        } else if (result[i] == '/' && i + 1 < size && result[i + 1] == '/') {
            for (; i < size && result[i] != '\n'; ++i)
                result[i] = ' ';
        } else if (result[i] == '/' && i + 1 < size && result[i + 1] == '*') {
            for (; i < size && !(result[i] == '*' && i + 1 < size && result[i + 1] == '/'); ++i) {
                if (result[i] != '\n')
                    result[i] = ' ';
            }
            if (i + 1 < size) {
                result[i] = ' ';
                result[i + 1] = ' ';
                ++i;
            }
        }
    }
    return result;
}

static int lineOf(const QByteArray &source, qsizetype pos)
{
    return int(QByteArrayView(source).first(std::min(pos, source.size())).count('\n')) + 1;
}

static qsizetype findWord(const QByteArray &text, QByteArrayView word, qsizetype from = 0)
{
    for (qsizetype pos = text.indexOf(word, from); pos >= 0; pos = text.indexOf(word, pos + 1)) {
        const bool startOk = pos == 0 || !isIdentChar(text.at(pos - 1));
        const qsizetype end = pos + word.size();
        const bool endOk = end >= text.size() || !isIdentChar(text.at(end));
        if (startOk && endOk)
            return pos;
    }
    return -1;
}

static bool hasIncludeDirective(const QByteArray &text)
{
    for (qsizetype pos = findWord(text, "include"); pos >= 0;
         pos = findWord(text, "include", pos + 1)) {
        qsizetype prev = pos - 1;
        while (prev >= 0 && (text.at(prev) == ' ' || text.at(prev) == '\t'))
            --prev;
        if (prev < 0 || text.at(prev) != '#')
            continue;
        --prev;
        while (prev >= 0 && (text.at(prev) == ' ' || text.at(prev) == '\t'))
            --prev;
        if (prev < 0 || text.at(prev) == '\n')
            return true;
    }
    return false;
}

// Returns the first name of QC_TEXTURE(index, name) or of a member of the
// QC_UNIFORMS block that is a GLSL built-in function name, and its position
static QByteArray findExplicitBuiltinName(const QByteArray &text, qsizetype *pos)
{
    for (qsizetype p = findWord(text, "QC_TEXTURE"); p >= 0;
         p = findWord(text, "QC_TEXTURE", p + 1)) {
        const qsizetype comma = text.indexOf(',', p);
        const qsizetype close = text.indexOf(')', p);
        if (comma < 0 || close < comma)
            continue;
        const QByteArray name = text.mid(comma + 1, close - comma - 1).trimmed();
        if (isRenamedGlslName(name)) {
            *pos = p;
            return name;
        }
    }
    for (qsizetype p = findWord(text, "QC_UNIFORMS"); p >= 0;
         p = findWord(text, "QC_UNIFORMS", p + 1)) {
        const qsizetype open = text.indexOf('{', p);
        const qsizetype close = open < 0 ? -1 : text.indexOf('}', open);
        if (close < 0)
            continue;
        // The member declarations, such as "vec4 color;" and "float weights[4];"
        for (QByteArray member : text.mid(open + 1, close - open - 1).split(';')) {
            if (const qsizetype bracket = member.indexOf('['); bracket >= 0)
                member.truncate(bracket);
            member = member.trimmed();
            qsizetype start = member.size();
            while (start > 0 && isIdentChar(member.at(start - 1)))
                --start;
            const QByteArray name = member.mid(start);
            if (isRenamedGlslName(name)) {
                *pos = p;
                return name;
            }
        }
    }
    return { };
}

static bool isSpace(char c)
{
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

// Returns the position of the name in "void main(", -1 when there is none,
// and -2 when there are several
static qsizetype findMain(const QByteArray &text)
{
    qsizetype found = -1;
    for (qsizetype pos = findWord(text, "main"); pos >= 0; pos = findWord(text, "main", pos + 1)) {
        qsizetype next = pos + 4;
        while (next < text.size() && isSpace(text.at(next)))
            ++next;
        if (next >= text.size() || text.at(next) != '(')
            continue;
        qsizetype prev = pos - 1;
        while (prev >= 0 && isSpace(text.at(prev)))
            --prev;
        if (prev < 3 || QByteArrayView(text).sliced(prev - 3, 4) != "void"
            || (prev >= 4 && isIdentChar(text.at(prev - 4)))) {
            continue;
        }
        if (found >= 0)
            return -2;
        found = pos;
    }
    return found;
}

static int vectorSize(const QByteArray &type)
{
    if (type.endsWith('2'))
        return 2;
    if (type.endsWith('3'))
        return 3;
    if (type.endsWith('4'))
        return 4;
    return 1;
}

static bool isSupportedType(const QByteArray &type)
{
    static const QList<QByteArray> types = { "float", "int",   "uint",  "bool",  "vec2",
                                             "vec3",  "vec4",  "ivec2", "ivec3", "ivec4",
                                             "uvec2", "uvec3", "uvec4", "bvec2", "bvec3",
                                             "bvec4", "mat2",  "mat3",  "mat4",  "color" };
    return types.contains(type);
}

enum class ScalarType { Float, Int, Uint, Bool };

static ScalarType scalarType(const QByteArray &type)
{
    if (type.startsWith("bool") || type.startsWith("bvec"))
        return ScalarType::Bool;
    if (type.startsWith("int") || type.startsWith("ivec"))
        return ScalarType::Int;
    if (type.startsWith("uint") || type.startsWith("uvec"))
        return ScalarType::Uint;
    return ScalarType::Float;
}

static std::optional<QJsonValue> parseScalar(QByteArray token, ScalarType scalar)
{
    token = token.trimmed();
    switch (scalar) {
    case ScalarType::Bool:
        if (token == "true")
            return QJsonValue(true);
        if (token == "false")
            return QJsonValue(false);
        return std::nullopt;
    case ScalarType::Int:
    case ScalarType::Uint: {
        // Integer literals only, the declaration is not compiled as GLSL
        if (token.endsWith('u') || token.endsWith('U'))
            token.chop(1);
        bool ok = false;
        const qlonglong value = token.toLongLong(&ok, 0);
        const bool inRange = scalar == ScalarType::Int
                ? value >= std::numeric_limits<qint32>::min()
                        && value <= std::numeric_limits<qint32>::max()
                : value >= 0 && value <= std::numeric_limits<quint32>::max();
        if (!ok || !inRange)
            return std::nullopt;
        return QJsonValue(value);
    }
    case ScalarType::Float:
        break;
    }
    if (token.endsWith('f') || token.endsWith('F'))
        token.chop(1);
    bool ok = false;
    const double value = token.toDouble(&ok);
    if (!ok)
        return std::nullopt;
    return QJsonValue(value);
}

// Parses "#RRGGBB" or "#AARRGGBB" into [r, g, b, a].
static std::optional<QJsonValue> parseColorString(const QByteArray &token)
{
    if (!token.startsWith("\"#") || !token.endsWith('"'))
        return std::nullopt;
    const QByteArray hex = token.mid(2, token.size() - 3);
    if (hex.size() != 6 && hex.size() != 8)
        return std::nullopt;
    bool ok = false;
    const uint value = hex.toUInt(&ok, 16);
    if (!ok)
        return std::nullopt;
    const double a = hex.size() == 8 ? ((value >> 24) & 0xff) / 255.0 : 1.0;
    return QJsonArray{ ((value >> 16) & 0xff) / 255.0, ((value >> 8) & 0xff) / 255.0,
                       (value & 0xff) / 255.0, a };
}

// Parses the initializer of a uniform into the JSON representation used in
// the metadata: a number, a bool, or an array of them. Colors are arrays of
// non-premultiplied [r, g, b, a], matrices are column-major.
static std::optional<QJsonValue> parseDefault(const QByteArray &type, const QByteArray &initializer)
{
    const QByteArray init = initializer.trimmed();
    const ScalarType scalar = scalarType(type);

    if (type == "float" || type == "int" || type == "uint" || type == "bool")
        return parseScalar(init, scalar);

    if (type == "color") {
        if (auto c = parseColorString(init))
            return c;
    }

    // Constructor form: vec4(1.0, 0.5, 0.0, 1.0) or vec4(1.0)
    const qsizetype open = init.indexOf('(');
    if (open <= 0 || !init.endsWith(')'))
        return std::nullopt;
    const QByteArray args = init.mid(open + 1, init.size() - open - 2);
    if (args.contains('('))
        return std::nullopt;
    QList<QJsonValue> values;
    for (const QByteArray &arg : args.split(',')) {
        auto v = parseScalar(arg, scalar);
        if (!v)
            return std::nullopt;
        values.append(*v);
    }

    int count;
    bool isMatrix = type.startsWith("mat");
    if (type == "color")
        count = 4;
    else if (isMatrix)
        count = vectorSize(type) * vectorSize(type);
    else
        count = vectorSize(type);

    QJsonArray result;
    if (values.size() == 1) {
        for (int i = 0; i < count; ++i) {
            if (isMatrix) // a scalar constructs a diagonal matrix
                result.append(i % (vectorSize(type) + 1) == 0 ? values.first() : QJsonValue(0.0));
            else
                result.append(values.first());
        }
    } else if (type == "color" && values.size() == 3) {
        for (const QJsonValue &v : values)
            result.append(v);
        result.append(1.0);
    } else if (values.size() == count) {
        for (const QJsonValue &v : values)
            result.append(v);
    } else {
        return std::nullopt;
    }
    return QJsonValue(result);
}

bool QCShaderPreprocessor::error(const StageData &stage, qsizetype pos, const QString &message)
{
    m_errorString =
            u"%1:%2: error: %3"_s.arg(stage.fileName).arg(lineOf(stage.source, pos)).arg(message);
    return false;
}

void QCShaderPreprocessor::setDefines(const QByteArrayList &defines)
{
    m_defineValues.clear();
    for (const QByteArray &define : defines) {
        const qsizetype equals = define.indexOf('=');
        if (equals >= 0)
            m_defineValues += define.sliced(equals + 1) + '\n';
    }
}

bool QCShaderPreprocessor::addStage(Stage stageType, const QString &fileName,
                                    const QByteArray &source)
{
    StageData stage;
    stage.stage = stageType;
    stage.fileName = fileName;
    stage.source = source;
    const QByteArray stripped = stripComments(source);

    // The interface include: QC_BRUSH. The built-in shaders use
    // QC_INTERNAL_INCLUDE "name".
    const qsizetype brushPos = findWord(stripped, "QC_BRUSH");
    const qsizetype includePos = findWord(stripped, "QC_INTERNAL_INCLUDE");
    if (brushPos >= 0 && includePos >= 0)
        return error(stage, includePos, u"Use either QC_BRUSH or QC_INTERNAL_INCLUDE, not both."_s);
    if (brushPos >= 0) {
        if (findWord(stripped, "QC_BRUSH", brushPos + 1) >= 0)
            return error(stage, brushPos, u"Only one QC_BRUSH statement is allowed."_s);
        stage.includeStart = brushPos;
        stage.includeEnd = brushPos + qsizetype(qstrlen("QC_BRUSH"));
        stage.includeName = stageType == Stage::Fragment ? "customfrag.glsl" : "customvert.glsl";
    } else if (includePos >= 0) {
        if (findWord(stripped, "QC_INTERNAL_INCLUDE", includePos + 1) >= 0)
            return error(stage, includePos,
                         u"Only one QC_INTERNAL_INCLUDE statement is allowed."_s);
        const qsizetype openQuote = stripped.indexOf('"', includePos);
        const qsizetype closeQuote = openQuote >= 0 ? stripped.indexOf('"', openQuote + 1) : -1;
        if (closeQuote < 0)
            return error(stage, includePos, u"Expected QC_INTERNAL_INCLUDE \"name\"."_s);
        stage.includeStart = includePos;
        stage.includeEnd = closeQuote + 1;
        stage.includeName = stripped.mid(openQuote + 1, closeQuote - openQuote - 1);
    } else {
        // Plain GLSL, such as the internal shaders, is passed through
        stage.passThrough = true;
        m_stages.append(stage);
        return true;
    }
    if (m_snippets(stage.includeName).isEmpty()) {
        return error(stage, stage.includeStart,
                     u"Unrecognized name in QC_INTERNAL_INCLUDE statement: %1"_s.arg(
                             QString::fromUtf8(stage.includeName)));
    }
    stage.includeLine = lineOf(source, stage.includeStart);

    const bool usesExplicitDeclarations =
            findWord(stripped, "QC_UNIFORMS") >= 0 || findWord(stripped, "QC_TEXTURE") >= 0;

    // The source without comments and the include statement, for finding
    // where statements start.
    QByteArray scan = stripped;
    for (qsizetype j = stage.includeStart; j < stage.includeEnd; ++j)
        scan[j] = ' ';
    auto startsStatement = [&scan](qsizetype pos) {
        qsizetype prev = pos - 1;
        while (prev >= 0
               && (scan.at(prev) == ' ' || scan.at(prev) == '\t' || scan.at(prev) == '\r'
                   || scan.at(prev) == '\n')) {
            --prev;
        }
        if (prev < 0 || scan.at(prev) == ';' || scan.at(prev) == '{' || scan.at(prev) == '}')
            return true;
        // Preceded by a preprocessor directive, such as #version or #endif.
        // Otherwise qualified, such as layout(...) uniform.
        return directiveStart(scan, prev) >= 0;
    };

    // Loose uniform declarations at the global scope
    int braceDepth = 0;
    int parenDepth = 0;
    int conditionalDepth = 0; // of #if, #ifdef and #ifndef
    for (qsizetype i = 0; i < stripped.size(); ++i) {
        const char c = stripped.at(i);
        if (c == '#') {
            if (directiveStart(stripped, i) != i)
                continue;
            qsizetype start = i + 1;
            while (start < stripped.size() && (stripped.at(start) == ' ' || stripped.at(start) == '\t'))
                ++start;
            qsizetype end = start;
            while (end < stripped.size() && isIdentChar(stripped.at(end)))
                ++end;
            const QByteArrayView directive = QByteArrayView(stripped).sliced(start, end - start);
            if (directive == "if" || directive == "ifdef" || directive == "ifndef")
                ++conditionalDepth;
            else if (directive == "endif")
                --conditionalDepth;
            // Not scanned for declarations
            i = logicalLineEnd(stripped, i);
        } else if (c == '{') {
            ++braceDepth;
        } else if (c == '}') {
            --braceDepth;
        } else if (c == '(') {
            ++parenDepth;
        } else if (c == ')') {
            --parenDepth;
        } else if (c == 'u' && braceDepth == 0 && parenDepth == 0
                   && (i == 0 || !isIdentChar(stripped.at(i - 1)))
                   && QByteArrayView(stripped).sliced(i).startsWith("uniform")
                   && (i + 7 >= stripped.size() || !isIdentChar(stripped.at(i + 7)))) {
            // Skip qualified declarations such as layout(...) uniform
            if (!startsStatement(i))
                continue;
            const qsizetype end = stripped.indexOf(';', i);
            if (end < 0)
                return error(stage, i, u"Missing ';' after the uniform declaration."_s);
            const qsizetype block = stripped.indexOf('{', i);
            if (block >= 0 && block < end)
                continue; // An interface block, not handled here
            // The collection doesn't evaluate the preprocessor conditions
            if (conditionalDepth > 0) {
                return error(stage, i,
                             u"Uniform declarations inside #if blocks are not supported. "
                             "Declare the uniform unconditionally."_s);
            }
            if (!parseUniform(stage, stripped, i, end))
                return false;
            if (stage.firstLooseDeclaration < 0)
                stage.firstLooseDeclaration = i;
            // Blank out the declaration, keeping the line numbers
            for (qsizetype j = i; j <= end; ++j) {
                if (stage.source[j] != '\n')
                    stage.source[j] = ' ';
            }
            i = end;
        }
    }
    // The collected uniforms go to all the stages
    m_hasLooseDeclarations |= stage.firstLooseDeclaration >= 0;
    m_hasExplicitDeclarations |= usesExplicitDeclarations;
    if (usesExplicitDeclarations) {
        qsizetype pos = -1;
        const QByteArray name = findExplicitBuiltinName(stripped, &pos);
        if (!name.isEmpty())
            return error(stage, pos, builtinNameError(name));
    }
    if (m_hasLooseDeclarations && m_hasExplicitDeclarations)
        return error(stage, 0,
                     u"Do not mix QC_UNIFORMS/QC_TEXTURE with loose uniform declarations."_s);

    // The main() of a brush is renamed to qc_main(), the include provides
    // main() calling it
    if (brushPos >= 0) {
        stage.mainPos = findMain(stripped);
        if (stage.mainPos == -1)
            return error(stage, 0, u"Implement void main()."_s);
        if (stage.mainPos == -2)
            return error(stage, 0, u"Implement only one void main()."_s);
        if (stage.mainPos < stage.includeEnd)
            return error(stage, stage.mainPos, u"QC_BRUSH must come before main()."_s);
    }

    // The stroke distance and frame are passed to the shaders only when they
    // use them, also through the values of the defines. Included files and
    // token pasting are not scanned, so they may use them.
    const QByteArray uses = stripped + '\n' + m_defineValues;
    const bool unscanned = uses.contains("##") || hasIncludeDirective(stripped);
    if (unscanned || findWord(uses, "qc_strokeDistance") >= 0
        || findWord(uses, "qc_strokeLength") >= 0) {
        m_usesStrokeDistance = true;
    }
    if (unscanned || findWord(uses, "qc_strokeTangent") >= 0
        || findWord(uses, "qc_strokeNormal") >= 0 || findWord(uses, "qc_strokeAcross") >= 0) {
        m_usesStrokeFrame = true;
    }

    m_stages.append(stage);
    return true;
}

bool QCShaderPreprocessor::parseUniform(StageData &stage, const QByteArray &stripped,
                                        qsizetype start, qsizetype end)
{
    // uniform <type> <name> ['[' <size> ']'] ['=' <initializer>]
    QByteArray statement = stripped.mid(start + 7, end - start - 7);
    QByteArray initializer;
    const qsizetype assign = statement.indexOf('=');
    if (assign >= 0) {
        initializer = statement.mid(assign + 1).trimmed();
        statement.truncate(assign);
    }
    statement = statement.simplified();
    if (statement.contains(','))
        return error(stage, start, u"Declare one uniform per statement."_s);

    QByteArray type;
    QByteArray name;
    int arraySize = 0;
    const qsizetype space = statement.indexOf(' ');
    if (space < 0)
        return error(stage, start, u"Invalid uniform declaration."_s);
    type = statement.left(space);
    name = statement.mid(space + 1).replace(' ', "");
    if (const qsizetype bracket = name.indexOf('['); bracket >= 0) {
        if (!name.endsWith(']'))
            return error(stage, start, u"Invalid array declaration."_s);
        bool ok = false;
        arraySize = name.mid(bracket + 1, name.size() - bracket - 2).toInt(&ok);
        if (!ok || arraySize <= 0)
            return error(stage, start, u"The array size must be a positive integer literal."_s);
        name.truncate(bracket);
    }
    if (name.isEmpty() || !std::all_of(name.cbegin(), name.cend(), isIdentChar)
        || !isIdentChar(name.at(0)))
        return error(stage, start, u"Invalid uniform name."_s);
    if (name.startsWith("qc_") || name.startsWith("gl_"))
        return error(stage, start, u"Uniform names starting with qc_ and gl_ are reserved."_s);
    if (isRenamedGlslName(name))
        return error(stage, start, builtinNameError(name));

    if (type == "sampler2D") {
        if (arraySize > 0 || !initializer.isEmpty())
            return error(stage, start, u"Texture arrays and default textures are not supported."_s);
        return addTexture(stage, start, name);
    }
    if (!isSupportedType(type))
        return error(stage, start, u"Unsupported uniform type %1."_s.arg(QString::fromUtf8(type)));

    Uniform uniform;
    uniform.name = name;
    uniform.type = type;
    uniform.arraySize = arraySize;
    if (!initializer.isEmpty()) {
        if (arraySize > 0)
            return error(stage, start, u"Default values are not supported for arrays."_s);
        const auto value = parseDefault(type, initializer);
        if (!value) {
            return error(stage, start,
                         u"Unsupported default value %1 for %2. Use a literal or a "
                         "constructor with literals, for example vec2(1.0, 2.0)."_s.arg(
                                 QString::fromUtf8(initializer), QString::fromUtf8(type)));
        }
        uniform.defaultValue = *value;
    }

    // A trailing comment on the same line documents the uniform
    const qsizetype lineEnd = stage.source.indexOf('\n', end);
    const QByteArray rest =
            stage.source.mid(end + 1, (lineEnd < 0 ? stage.source.size() : lineEnd) - end - 1);
    if (const qsizetype comment = rest.indexOf("//"); comment >= 0)
        uniform.description = rest.mid(comment + 2).trimmed();

    return addUniform(stage, start, uniform);
}

bool QCShaderPreprocessor::addUniform(StageData &stage, qsizetype pos, const Uniform &uniform)
{
    for (const Texture &t : std::as_const(m_textures)) {
        if (t.name == uniform.name)
            return error(
                    stage, pos,
                    u"%1 is already declared as a texture."_s.arg(QString::fromUtf8(uniform.name)));
    }
    for (Uniform &existing : m_uniforms) {
        if (existing.name != uniform.name)
            continue;
        // Declared also in another stage
        if (existing.type != uniform.type || existing.arraySize != uniform.arraySize) {
            return error(stage, pos,
                         u"%1 is declared with a different type in another shader."_s.arg(
                                 QString::fromUtf8(uniform.name)));
        }
        if (!uniform.defaultValue.isUndefined()) {
            if (!existing.defaultValue.isUndefined()
                && existing.defaultValue != uniform.defaultValue) {
                return error(stage, pos,
                             u"%1 has a different default value in another shader."_s.arg(
                                     QString::fromUtf8(uniform.name)));
            }
            existing.defaultValue = uniform.defaultValue;
        }
        if (existing.description.isEmpty())
            existing.description = uniform.description;
        return true;
    }
    m_uniforms.append(uniform);
    return true;
}

bool QCShaderPreprocessor::addTexture(StageData &stage, qsizetype pos, const QByteArray &name)
{
    for (const Uniform &u : std::as_const(m_uniforms)) {
        if (u.name == name)
            return error(stage, pos,
                         u"%1 is already declared as a uniform."_s.arg(QString::fromUtf8(name)));
    }
    for (const Texture &t : std::as_const(m_textures)) {
        if (t.name == name)
            return true;
    }
    if (m_textures.size() >= MaxUserTextures)
        return error(stage, pos, u"A brush can have at most %1 textures."_s.arg(MaxUserTextures));
    m_textures.append({ name, int(m_textures.size()) });
    return true;
}

QByteArray QCShaderPreprocessor::declarations() const
{
    QByteArray result;
    if (!m_uniforms.isEmpty()) {
        result += "// Brush uniforms, collected by qcshadergen\n";
        result += "layout(std140, binding = " + QByteArray::number(UserUniformBinding)
                + ") uniform qcUserUniforms {\n";
        for (const Uniform &u : m_uniforms) {
            result += "    " + (u.type == "color" ? QByteArray("vec4") : u.type) + ' ' + u.name;
            if (u.arraySize > 0)
                result += '[' + QByteArray::number(u.arraySize) + ']';
            result += ";\n";
        }
        result += "};\n";
    }
    for (const Texture &t : m_textures) {
        result += "layout(binding = " + QByteArray::number(FirstUserTextureBinding + t.index)
                + ") uniform sampler2D " + t.name + ";\n";
    }
    return result;
}

QByteArray QCShaderPreprocessor::generate(Stage stageType) const
{
    for (const StageData &stage : m_stages) {
        if (stage.stage != stageType)
            continue;
        if (stage.passThrough)
            return stage.source;
        QByteArray result = stage.source.left(stage.includeStart);
        // In all the stages, so that the vertex shader forwards them. The
        // frame includes the distance.
        if (m_usesStrokeDistance || m_usesStrokeFrame)
            result += "#define QC_STROKE_DISTANCE\n";
        if (m_usesStrokeFrame)
            result += "#define QC_STROKE_FRAME\n";
        result += m_snippets(stage.includeName);
        result += '\n';
        result += declarations();
        result += "#line " + QByteArray::number(stage.includeLine) + '\n';
        if (stage.mainPos >= 0) {
            result += stage.source.mid(stage.includeEnd, stage.mainPos - stage.includeEnd);
            result += "qc_main";
            result += stage.source.mid(stage.mainPos + 4);
        } else {
            result += stage.source.mid(stage.includeEnd);
        }
        return result;
    }
    return { };
}

QJsonObject QCShaderPreprocessor::metadata(const QString &name, const QString &fragmentQsb,
                                           const QString &vertexQsb) const
{
    QJsonObject root;
    root.insert("version"_L1, 1);
    root.insert("kind"_L1, "brush"_L1);
    root.insert("name"_L1, name);
    root.insert("fragmentShader"_L1, fragmentQsb);
    if (!vertexQsb.isEmpty())
        root.insert("vertexShader"_L1, vertexQsb);
    QJsonArray uniforms;
    for (const Uniform &u : m_uniforms) {
        QJsonObject o;
        o.insert("name"_L1, QString::fromUtf8(u.name));
        o.insert("type"_L1, QString::fromUtf8(u.type));
        if (u.arraySize > 0)
            o.insert("arraySize"_L1, u.arraySize);
        if (!u.defaultValue.isUndefined())
            o.insert("default"_L1, u.defaultValue);
        if (!u.description.isEmpty())
            o.insert("description"_L1, QString::fromUtf8(u.description));
        uniforms.append(o);
    }
    root.insert("uniforms"_L1, uniforms);
    QJsonArray textures;
    for (const Texture &t : m_textures)
        textures.append(
                QJsonObject{ { "name"_L1, QString::fromUtf8(t.name) }, { "index"_L1, t.index } });
    root.insert("textures"_L1, textures);
    return root;
}

// C++ parameter type of the generated setter
static QByteArray cppType(const QByteArray &glslType)
{
    static const std::pair<const char *, const char *> types[] = {
        { "float", "float" },         { "int", "int" },          { "uint", "uint" },
        { "bool", "bool" },           { "vec2", "QVector2D" },   { "vec3", "QVector3D" },
        { "vec4", "QVector4D" },      { "color", "QColor" },     { "ivec2", "QPoint" },
        { "mat3", "QTransform" },     { "mat4", "QMatrix4x4" },
    };
    for (const auto &[glsl, cpp] : types) {
        if (glslType == glsl)
            return cpp;
    }
    return "QVariant";
}

// Qt types in the generated class, which must work also with Qt built in a
// namespace.
static QByteArray qtType(const QByteArray &type)
{
    if (!type.startsWith('Q'))
        return type;
    return "QT_PREPEND_NAMESPACE(" + type + ')';
}

bool QCShaderPreprocessor::checkClassNames()
{
    // The setters that would hide functions of QCanvasCustomBrush
    static const QList<QByteArray> reserved = { "fragmentShader",   "vertexShader",
                                                "animationRunning", "animationTime",
                                                "uniformValue",     "texture" };
    QList<QByteArray> names;
    for (const Uniform &u : std::as_const(m_uniforms))
        names.append(u.name);
    for (const Texture &t : std::as_const(m_textures))
        names.append(t.name);
    for (const QByteArray &name : std::as_const(names)) {
        const QByteArray lower = name.left(1).toLower() + name.mid(1);
        if (reserved.contains(lower)) {
            m_errorString = u"error: The setter of %1 would hide a QCanvasCustomBrush function, "
                            "rename the uniform."_s.arg(QString::fromUtf8(name));
            return false;
        }
    }
    return true;
}

bool QCShaderPreprocessor::checkNoLooseDeclarations()
{
    for (const StageData &stage : std::as_const(m_stages)) {
        if (stage.firstLooseDeclaration >= 0) {
            return error(stage, stage.firstLooseDeclaration,
                         u"Loose uniform declarations need qt_add_canvas_brush(). Use it, "
                         "or declare the uniforms with QC_UNIFORMS and QC_TEXTURE."_s);
        }
    }
    return true;
}

QByteArray QCShaderPreprocessor::classHeader(const QString &className,
                                             const QString &resourcePath) const
{
    const QByteArray cls = className.toUtf8();
    const QByteArray guard = cls.toUpper() + "_H";
    QByteArray h;
    h += "// This file was generated by qcshadergen from the shaders of the " + cls
            + " brush.\n"
              "// Do not edit, changes will be overwritten.\n\n"
              "#ifndef "
            + guard + "\n#define " + guard
            + "\n\n"
              "#include <QtCanvasPainter/qcanvascustombrush.h>\n"
              "#include <QtCanvasPainter/qcanvasimage.h>\n"
              "#include <QtCore/qlist.h>\n"
              "#include <QtCore/qpoint.h>\n"
              "#include <QtGui/qcolor.h>\n"
              "#include <QtGui/qmatrix4x4.h>\n"
              "#include <QtGui/qtransform.h>\n"
              "#include <QtGui/qvectornd.h>\n\n"
              "class "
            + cls
            + " : public QT_PREPEND_NAMESPACE(QCanvasCustomBrush)\n"
              "{\n"
              "    Q_CANVAS_CUSTOM_BRUSH("
            + cls
            + ")\n"
              "public:\n"
              "    "
            + cls
            + "()\n"
              "        : QCanvasCustomBrush([] { QT_USE_NAMESPACE return QStringLiteral(\""
            + resourcePath.toUtf8()
            + "\"); }())\n"
              "    {\n"
              "    }\n";

    auto setterName = [](const QByteArray &name) {
        return "set" + name.left(1).toUpper() + name.mid(1);
    };
    for (const Uniform &u : m_uniforms) {
        const QByteArray type = cppType(u.type);
        QByteArray param;
        QByteArray value = qtType("QVariant") + "::fromValue(value)";
        if (u.arraySize > 0) {
            param = "const " + qtType("QList") + '<' + qtType(type) + "> &value";
        } else if (type == "float" || type == "int" || type == "uint" || type == "bool"
                   || type.startsWith("QVector")) {
            param = qtType(type) + " value";
        } else if (type == "QVariant") {
            param = "const " + qtType(type) + " &value";
            value = "value";
        } else {
            param = "const " + qtType(type) + " &value";
        }
        h += '\n';
        if (!u.description.isEmpty())
            h += "    // " + u.description + '\n';
        h += "    void " + setterName(u.name) + '(' + param
                + ")\n"
                  "    {\n"
                  "        setUniformValue(\""
                + u.name + "\", " + value
                + ");\n"
                  "    }\n";
    }
    for (const Texture &t : m_textures) {
        h += "\n    void " + setterName(t.name) + "(const " + qtType("QCanvasImage")
                + " &image)\n"
                  "    {\n"
                  "        setTexture(\""
                + t.name
                + "\", image);\n"
                  "    }\n";
    }
    h += "};\n\n#endif // " + guard + '\n';
    return h;
}

QT_END_NAMESPACE
