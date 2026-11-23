// Copyright (C) 2026 The Qt Company Ltd.
// SPDX-License-Identifier: LicenseRef-Qt-Commercial OR GPL-3.0-only WITH Qt-GPL-exception-1.0
// Qt-Security score:insignificant reason:build-tool

#ifndef QCSHADERBUILTINS_H
#define QCSHADERBUILTINS_H

#include <QtCore/qbytearrayview.h>
#include <algorithm>
#include <iterator>

QT_BEGIN_NAMESPACE

// Whether name is a GLSL built-in function name that SPIRV-Cross renames
// in the OpenGL shaders by prefixing it with _. The reflection keeps the
// original name, and the OpenGL backend of QRhi finds the uniforms and
// samplers by those names, so such uniforms and textures cannot be set with
// OpenGL.
// The list comes from replace_illegal_names() in
// src/3rdparty/SPIRV-Cross/spirv_glsl.cpp of qtshadertools, keep it in sync.
// The other names of that list are reserved words that the shaders cannot
// use anyway.
inline bool isRenamedGlslName(QByteArrayView name)
{
    // Sorted, for the binary search
    // clang-format off
    static constexpr const char *names[] = {
        "EmitStreamVertex", "EmitVertex", "EndPrimitive", "EndStreamPrimitive",
        "abs", "acos", "acosh", "all", "any", "asin", "asinh", "atan", "atanh",
        "atomicAdd", "atomicCompSwap", "atomicCounter", "atomicCounterDecrement",
        "atomicCounterIncrement", "atomicExchange", "atomicMax", "atomicMin", "atomicOr",
        "atomicXor", "bitCount", "bitfieldExtract", "bitfieldInsert", "bitfieldReverse",
        "ceil", "cos", "cosh", "cross", "dFdx", "dFdxCoarse", "dFdxFine", "dFdy",
        "dFdyCoarse", "dFdyFine", "degrees", "distance", "dot", "equal", "exp", "exp2",
        "faceforward", "findLSB", "findMSB", "float16BitsToInt16", "float16BitsToUint16",
        "floatBitsToInt", "floatBitsToUint", "floor", "fma", "fract", "frexp", "fwidth",
        "fwidthCoarse", "fwidthFine", "greaterThan", "greaterThanEqual",
        "groupMemoryBarrier", "imageAtomicAdd", "imageAtomicAnd", "imageAtomicCompSwap",
        "imageAtomicExchange", "imageAtomicMax", "imageAtomicMin", "imageAtomicOr",
        "imageAtomicXor", "imageLoad", "imageSamples", "imageSize", "imageStore",
        "imulExtended", "int16BitsToFloat16", "intBitsToFloat", "interpolateAtCentroid",
        "interpolateAtOffset", "interpolateAtSample", "inverse", "inversesqrt", "isinf",
        "isnan", "ldexp", "length", "lessThan", "lessThanEqual", "log", "log2",
        "matrixCompMult", "max", "memoryBarrier", "memoryBarrierAtomicCounter",
        "memoryBarrierBuffer", "memoryBarrierImage", "memoryBarrierShared", "min", "mix",
        "mod", "modf", "noise", "noise1", "noise2", "noise3", "noise4", "normalize", "not",
        "notEqual", "outerProduct", "packDouble2x32", "packHalf2x16", "packInt2x16",
        "packInt4x16", "packSnorm2x16", "packSnorm4x8", "packUint2x16", "packUint4x16",
        "packUnorm2x16", "packUnorm4x8", "pow", "radians", "reflect", "refract", "round",
        "roundEven", "sign", "sin", "sinh", "smoothstep", "sqrt", "step", "tan", "tanh",
        "texelFetch", "texelFetchOffset", "texture", "textureGather", "textureGatherOffset",
        "textureGatherOffsets", "textureGrad", "textureGradOffset", "textureLod",
        "textureLodOffset", "textureOffset", "textureProj", "textureProjGrad",
        "textureProjGradOffset", "textureProjLod", "textureProjLodOffset",
        "textureProjOffset", "textureQueryLevels", "textureQueryLod", "textureSamples",
        "textureSize", "transpose", "trunc", "uaddCarry", "uint16BitsToFloat16",
        "uintBitsToFloat", "umulExtended", "unpackDouble2x32", "unpackHalf2x16",
        "unpackInt2x16", "unpackInt4x16", "unpackSnorm2x16", "unpackSnorm4x8",
        "unpackUint2x16", "unpackUint4x16", "unpackUnorm2x16", "unpackUnorm4x8",
        "usubBorrow",
    };
    // clang-format on
    return std::binary_search(std::begin(names), std::end(names), name,
                              [](QByteArrayView a, QByteArrayView b) { return a < b; });
}

QT_END_NAMESPACE

#endif // QCSHADERBUILTINS_H
