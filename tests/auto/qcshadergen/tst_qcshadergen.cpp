// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only

#include <QTest>

#include "qcshaderpreprocessor.h"

using namespace Qt::StringLiterals;

class tst_QCShaderGen : public QObject
{
    Q_OBJECT

private slots:
    void conditionalUniforms_data();
    void conditionalUniforms();
};

static QByteArray snippet(const QByteArray &)
{
    return "// The shader interface\n"_ba;
}

void tst_QCShaderGen::conditionalUniforms_data()
{
    QTest::addColumn<QByteArray>("declarations");
    QTest::addColumn<bool>("valid");

    QTest::newRow("unconditional") << "uniform float gain;"_ba << true;
    QTest::newRow("after #endif") << "#ifdef A\n#endif\nuniform float gain;"_ba << true;
    QTest::newRow("after a continued #define")
            << "#define SUM 1.0 + \\\n    2.0\nuniform float gain;"_ba << true;
    QTest::newRow("in #if") << "#if defined(A)\nuniform float gain;\n#endif"_ba << false;
    QTest::newRow("in #ifdef") << "#ifdef A\nuniform float gain;\n#endif"_ba << false;
    QTest::newRow("in a continued #if")
            << "#if defined(A) || \\\n    defined(B)\nuniform float gain;\n#endif"_ba << false;
    QTest::newRow("in a continued #if, CRLF")
            << "#if defined(A) || \\\r\n    defined(B)\r\nuniform float gain;\r\n#endif"_ba << false;
}

// The loose uniforms are collected without evaluating the preprocessor
// conditions, so they cannot be declared conditionally
void tst_QCShaderGen::conditionalUniforms()
{
    QFETCH(QByteArray, declarations);
    QFETCH(bool, valid);

    const QByteArray source = "#version 440\n\nQC_BRUSH\n\n"_ba + declarations
            + "\n\nvoid main()\n{\n    fragColor = vec4(1.0);\n}\n"_ba;
    QCShaderPreprocessor preprocessor(snippet);
    const bool added = preprocessor.addStage(QCShaderPreprocessor::Stage::Fragment,
                                             u"brush.frag"_s, source);
    QVERIFY2(added == valid, qPrintable(preprocessor.errorString()));
    if (valid) {
        QCOMPARE(preprocessor.uniforms().size(), 1);
        QCOMPARE(preprocessor.uniforms().first().name, "gain"_ba);
    } else {
        QVERIFY2(preprocessor.errorString().contains(u"#if blocks"_s),
                 qPrintable(preprocessor.errorString()));
    }
}

QTEST_APPLESS_MAIN(tst_QCShaderGen)

#include "tst_qcshadergen.moc"
