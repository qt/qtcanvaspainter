# Copyright (C) 2026 The Qt Company Ltd.
# SPDX-License-Identifier: BSD-3-Clause

if(NOT QT_BUILD_STANDALONE_TESTS AND NOT QT_BUILDING_QT)
    cmake_minimum_required(VERSION 3.16)
    project(tst_qcanvas2ditem LANGUAGES CXX)
    find_package(Qt6BuildInternals REQUIRED COMPONENTS STANDALONE_TEST)
endif()

qt_internal_add_test(tst_qcanvas2ditem
    SOURCES
        tst_qcanvas2ditem.cpp
    LIBRARIES
        Qt::Gui
        Qt::Qml
        Qt::Quick
)

qt_internal_add_resource(tst_qcanvas2ditem "qml"
    PREFIX
        "/"
    FILES
        "data/texturesize.qml"
)
