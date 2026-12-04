# Copyright (C) 2026 The Qt Company Ltd.
# SPDX-License-Identifier: BSD-3-Clause

if(NOT QT_BUILD_STANDALONE_TESTS AND NOT QT_BUILDING_QT)
    cmake_minimum_required(VERSION 3.16)
    project(tst_qcshadergen LANGUAGES CXX)
    find_package(Qt6BuildInternals REQUIRED COMPONENTS STANDALONE_TEST)
endif()

# Tests the preprocessor of qcshadergen, built into the test
qt_internal_add_test(tst_qcshadergen
    SOURCES
        tst_qcshadergen.cpp
        ../../../tools/qcshadergen/qcshaderpreprocessor.cpp
    INCLUDE_DIRECTORIES
        ../../../tools/qcshadergen
    LIBRARIES
        Qt::Core
)
