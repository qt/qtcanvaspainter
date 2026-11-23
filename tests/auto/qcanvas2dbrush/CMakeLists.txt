# Copyright (C) 2026 The Qt Company Ltd.
# SPDX-License-Identifier: BSD-3-Clause

if(NOT QT_BUILD_STANDALONE_TESTS AND NOT QT_BUILDING_QT)
    cmake_minimum_required(VERSION 3.16)
    project(tst_qcanvas2dbrush LANGUAGES CXX)
    find_package(Qt6BuildInternals REQUIRED COMPONENTS STANDALONE_TEST)
endif()

qt_internal_add_test(tst_qcanvas2dbrush
    SOURCES
        tst_qcanvas2dbrush.cpp
    LIBRARIES
        Qt::Gui
        Qt::Qml
        Qt::Quick
        Qt::CanvasPainter
)

qt_internal_add_resource(tst_qcanvas2dbrush "qml"
    PREFIX
        "/"
    FILES
        "data/brushes.qml"
)

qt_add_canvas_brush(tst_qcanvas2dbrush SolidBrush
    FRAGMENT "shaders/solidbrush.frag"
    PREFIX "/brushes"
)

qt_add_canvas_brush(tst_qcanvas2dbrush TextureBrush
    FRAGMENT "shaders/texturebrush.frag"
    PREFIX "/brushes"
)

qt_add_canvas_brush(tst_qcanvas2dbrush TimeBrush
    FRAGMENT "shaders/timebrush.frag"
    PREFIX "/brushes"
)

qt_add_canvas_brush(tst_qcanvas2dbrush FrameBrush
    FRAGMENT "shaders/framebrush.frag"
    PREFIX "/brushes"
)

qt_add_canvas_brush(tst_qcanvas2dbrush CenterBrush
    FRAGMENT "shaders/centerbrush.frag"
    PREFIX "/brushes"
)
