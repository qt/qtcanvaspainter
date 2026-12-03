// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only WITH Qt-GPL-exception-1.0
// Qt-Security score:insignificant reason:build-tool

#ifndef QCSHADERPREPROCESSOR_H
#define QCSHADERPREPROCESSOR_H

#include <QtCore/qbytearray.h>
#include <QtCore/qjsonobject.h>
#include <QtCore/qjsonvalue.h>
#include <QtCore/qlist.h>
#include <QtCore/qstring.h>
#include <QtCore/qstringlist.h>

QT_BEGIN_NAMESPACE

// Preprocesses the shaders of a custom brush:
// - Replaces QC_BRUSH and QC_INTERNAL_INCLUDE statements with the shader interface.
// - Collects the loose "uniform <type> <name> [= <default>];" declarations of
//   all the stages into a single uniform block and texture bindings, which are
//   emitted identically to every stage.
// - Renames main() to qc_main(), for the main() of the include.
// - Produces the brush metadata (.qcb) and optionally a C++ brush class.
class QCShaderPreprocessor
{
public:
    enum class Stage { Vertex, Fragment };

    struct Uniform
    {
        QByteArray name;
        QByteArray type; // GLSL type, or "color"
        int arraySize = 0;
        QJsonValue defaultValue = QJsonValue(QJsonValue::Undefined); // when there is no default
        QByteArray description;
    };

    struct Texture
    {
        QByteArray name;
        int index = 0;
    };

    // Returns the shader interface include for QC_INTERNAL_INCLUDE "name"
    using SnippetProvider = QByteArray (*)(const QByteArray &name);
    explicit QCShaderPreprocessor(SnippetProvider snippets) : m_snippets(snippets) { }

    // Adds a shader stage, parsing its brush uniforms. Returns false on error.
    // The values of the defines that the shaders are compiled with, NAME=value
    void setDefines(const QByteArrayList &defines);
    bool addStage(Stage stage, const QString &fileName, const QByteArray &source);
    // Returns the preprocessed GLSL of a stage added with addStage(), after
    // all the stages have been added.
    QByteArray generate(Stage stage) const;

    // Metadata of the brush, the contents of the .qcb file.
    QJsonObject metadata(const QString &name, const QString &fragmentQsb,
                         const QString &vertexQsb) const;
    // C++ class providing a typed API for the brush.
    QByteArray classHeader(const QString &className, const QString &resourcePath) const;
    // Returns false, with errorString() set, if the generated setters would
    // hide QCanvasCustomBrush functions.
    bool checkClassNames();
    // Returns false, with errorString() set, if a stage has loose uniform
    // declarations.
    bool checkNoLooseDeclarations();

    const QList<Uniform> &uniforms() const { return m_uniforms; }
    const QList<Texture> &textures() const { return m_textures; }
    QString errorString() const { return m_errorString; }

private:
    struct StageData
    {
        Stage stage;
        QString fileName;
        QByteArray source; // loose uniform declarations blanked out
        qsizetype includeStart = -1;
        qsizetype includeEnd = -1;
        QByteArray includeName;
        int includeLine = 0;
        qsizetype firstLooseDeclaration = -1;
        qsizetype mainPos = -1; // of "main" in the main() of a brush
        bool passThrough = false; // no QC_BRUSH or QC_INTERNAL_INCLUDE
    };

    bool error(const StageData &stage, qsizetype pos, const QString &message);
    bool parseUniform(StageData &stage, const QByteArray &stripped, qsizetype start, qsizetype end);
    bool addUniform(StageData &stage, qsizetype pos, const Uniform &uniform);
    bool addTexture(StageData &stage, qsizetype pos, const QByteArray &name);
    QByteArray declarations() const;

    SnippetProvider m_snippets;
    QList<StageData> m_stages;
    QList<Uniform> m_uniforms;
    QList<Texture> m_textures;
    bool m_hasLooseDeclarations = false;
    bool m_hasExplicitDeclarations = false;
    QByteArray m_defineValues;
    bool m_usesStrokeDistance = false;
    bool m_usesStrokeFrame = false;
    QString m_errorString;
};

QT_END_NAMESPACE

#endif // QCSHADERPREPROCESSOR_H
