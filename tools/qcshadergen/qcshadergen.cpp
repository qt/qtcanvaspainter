// Copyright (C) 2025 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only WITH Qt-GPL-exception-1.0
// Qt-Security score:insignificant reason:build-tool

#include "qcshaderpreprocessor.h"
#include <QtCore/qcoreapplication.h>
#include <QtCore/qcommandlineparser.h>
#include <QtCore/qfile.h>
#include <QtCore/qfileinfo.h>
#include <QtCore/qdir.h>
#include <QtCore/qscopeguard.h>
#include <QtCore/qjsondocument.h>
#include <cstdarg>
#include <cstdio>

using namespace Qt::StringLiterals;

static void printError(const char *msg, ...)
{
    va_list arglist;
    va_start(arglist, msg);
    vfprintf(stderr, msg, arglist);
    fputs("\n", stderr);
    va_end(arglist);
}

// Returns the include, with the QC_INTERNAL_INCLUDE statements of the include
// replaced by the includes they name
static QByteArray getSnippet(const QByteArray &name)
{
    // The includes being expanded, to stop at an include including itself
    static QList<QByteArray> expanding;
    if (expanding.contains(name)) {
        printError("QC_INTERNAL_INCLUDE \"%s\" includes itself", name.constData());
        return {};
    }
    expanding.append(name);
    const auto guard = qScopeGuard([] { expanding.removeLast(); });
    const QString fileName = ":/"_L1 + QString::fromUtf8(name);
    QFile f(fileName);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    QByteArray content = f.readAll();
    qsizetype pos = 0;
    while ((pos = content.indexOf("QC_INTERNAL_INCLUDE \"", pos)) >= 0) {
        const qsizetype nameStart = pos + qsizetype(qstrlen("QC_INTERNAL_INCLUDE \""));
        const qsizetype nameEnd = content.indexOf('"', nameStart);
        if (nameEnd < 0)
            return {};
        const QByteArray nested = getSnippet(content.mid(nameStart, nameEnd - nameStart));
        if (nested.isEmpty())
            return {};
        content.replace(pos, nameEnd + 1 - pos, nested);
        pos += nested.size();
    }
    return content;
}

static bool readFile(const QString &fileName, QByteArray *content)
{
    QFile f(fileName);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        printError("Failed to open %s", qPrintable(fileName));
        return false;
    }
    *content = f.readAll();
    return true;
}

static bool writeFile(const QString &fileName, const QByteArray &content)
{
    QDir().mkpath(QFileInfo(fileName).path());
    QFile f(fileName);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate)) {
        printError("Failed to create %s", qPrintable(fileName));
        return false;
    }
    f.write(content);
    return true;
}

static QCShaderPreprocessor::Stage stageForFile(const QString &fileName)
{
    return fileName.endsWith(".vert"_L1) ? QCShaderPreprocessor::Stage::Vertex
                                         : QCShaderPreprocessor::Stage::Fragment;
}

static bool addStage(QCShaderPreprocessor &preprocessor, QCShaderPreprocessor::Stage stage,
                     const QString &fileName)
{
    QByteArray source;
    if (!readFile(fileName, &source))
        return false;
    if (!preprocessor.addStage(stage, QDir::toNativeSeparators(fileName), source)) {
        printError("%s", qPrintable(preprocessor.errorString()));
        return false;
    }
    return true;
}

// Preprocesses a single shader, used for the built-in shaders
static bool processFile(const QString &inputFile, const QString &outputFile)
{
    QCShaderPreprocessor preprocessor(getSnippet);
    const QCShaderPreprocessor::Stage stage = stageForFile(inputFile);
    if (!addStage(preprocessor, stage, inputFile))
        return false;
    // Each stage would get its own uniform block, with clashing offsets
    if (!preprocessor.checkNoLooseDeclarations()) {
        printError("%s", qPrintable(preprocessor.errorString()));
        return false;
    }
    return writeFile(outputFile, preprocessor.generate(stage));
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);

    QCommandLineParser cmdLineParser;
    const QString appDesc = "Qt Canvas Painter Shader Generator"_L1;
    cmdLineParser.setApplicationDescription(appDesc);
    app.setApplicationVersion(QLatin1String(QT_VERSION_STR));
    cmdLineParser.addHelpOption();
    cmdLineParser.addVersionOption();

    cmdLineParser.addPositionalArgument(QLatin1String("file"),
                                    QObject::tr("Vulkan GLSL source file to preprocess. QC_BRUSH statements will get replaced with the appropriate source code. "
                                                "The file extension must be .vert or .frag."
                                                ),
                                    QObject::tr("[file]"));

    QCommandLineOption outputOption({ "o", "output" },
                                     QObject::tr("Output file."),
                                     QObject::tr("filename"));
    cmdLineParser.addOption(outputOption);

    // Brush mode, processing the shaders of a brush together
    QCommandLineOption nameOption("name"_L1, QObject::tr("Name of the brush."), QObject::tr("name"));
    QCommandLineOption fragmentOption("fragment"_L1, QObject::tr("Fragment shader of the brush."), QObject::tr("filename"));
    QCommandLineOption fragmentOutputOption("fragment-output"_L1, QObject::tr("Preprocessed fragment shader."), QObject::tr("filename"));
    QCommandLineOption vertexOption("vertex"_L1, QObject::tr("Vertex shader of the brush."), QObject::tr("filename"));
    QCommandLineOption vertexOutputOption("vertex-output"_L1, QObject::tr("Preprocessed vertex shader."), QObject::tr("filename"));
    QCommandLineOption metadataOutputOption("metadata-output"_L1, QObject::tr("Brush file (.qcb) to generate."), QObject::tr("filename"));
    QCommandLineOption headerOutputOption("header-output"_L1, QObject::tr("C++ brush class header to generate."), QObject::tr("filename"));
    QCommandLineOption defineOption("define"_L1, QObject::tr("Define that the shaders are compiled with, NAME=value."), QObject::tr("define"));
    QCommandLineOption resourcePathOption("resource-path"_L1, QObject::tr("Resource path of the brush file, used by the generated class."), QObject::tr("path"));
    cmdLineParser.addOptions({ nameOption, fragmentOption, fragmentOutputOption, vertexOption,
                               vertexOutputOption, metadataOutputOption, headerOutputOption,
                               resourcePathOption, defineOption });

    cmdLineParser.process(app);

    if (cmdLineParser.isSet(nameOption)) {
        const QString name = cmdLineParser.value(nameOption);
        if (!cmdLineParser.isSet(fragmentOption) || !cmdLineParser.isSet(fragmentOutputOption)
                || !cmdLineParser.isSet(metadataOutputOption)) {
            printError("--name requires --fragment, --fragment-output, and --metadata-output");
            return 1;
        }
        const bool hasVertex = cmdLineParser.isSet(vertexOption);
        if (hasVertex && !cmdLineParser.isSet(vertexOutputOption)) {
            printError("--vertex requires --vertex-output");
            return 1;
        }

        QCShaderPreprocessor preprocessor(getSnippet);
        QByteArrayList defines;
        for (const QString &define : cmdLineParser.values(defineOption))
            defines.append(define.toUtf8());
        preprocessor.setDefines(defines);
        if (!addStage(preprocessor, QCShaderPreprocessor::Stage::Fragment, cmdLineParser.value(fragmentOption)))
            return 1;
        if (hasVertex && !addStage(preprocessor, QCShaderPreprocessor::Stage::Vertex, cmdLineParser.value(vertexOption)))
            return 1;

        if (!writeFile(cmdLineParser.value(fragmentOutputOption),
                       preprocessor.generate(QCShaderPreprocessor::Stage::Fragment))) {
            return 1;
        }
        if (hasVertex && !writeFile(cmdLineParser.value(vertexOutputOption),
                                    preprocessor.generate(QCShaderPreprocessor::Stage::Vertex))) {
            return 1;
        }

        // The shaders are next to the brush file
        const QJsonObject metadata = preprocessor.metadata(name, name + ".frag.qsb"_L1,
                                                           hasVertex ? name + ".vert.qsb"_L1 : QString());
        if (!writeFile(cmdLineParser.value(metadataOutputOption),
                       QJsonDocument(metadata).toJson(QJsonDocument::Indented))) {
            return 1;
        }

        if (cmdLineParser.isSet(headerOutputOption)) {
            if (!preprocessor.checkClassNames()) {
                printError("%s", qPrintable(preprocessor.errorString()));
                return 1;
            }
            const QString resourcePath = cmdLineParser.value(resourcePathOption);
            if (!writeFile(cmdLineParser.value(headerOutputOption),
                           preprocessor.classHeader(name, resourcePath))) {
                return 1;
            }
        }
        return 0;
    }

    if (cmdLineParser.positionalArguments().isEmpty()) {
        cmdLineParser.showHelp();
        return 0;
    }

    if (cmdLineParser.isSet(outputOption)) {
        const QString inputFile = cmdLineParser.positionalArguments().first();
        const QString outputFile = cmdLineParser.value(outputOption);
        if (!processFile(inputFile, outputFile))
            return 1;
    } else {
        printError("No output file specified");
        return 1;
    }

    return 0;
}
