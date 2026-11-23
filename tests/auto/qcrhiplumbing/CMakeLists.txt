# Copyright (C) 2025 The Qt Company Ltd.
# SPDX-License-Identifier: BSD-3-Clause

if(NOT QT_BUILD_STANDALONE_TESTS AND NOT QT_BUILDING_QT)
    cmake_minimum_required(VERSION 3.16)
    project(tst_qcrhiplumbing LANGUAGES CXX)
    find_package(Qt6BuildInternals REQUIRED COMPONENTS STANDALONE_TEST)
endif()

qt_internal_add_test(tst_qcrhiplumbing
    SOURCES
        tst_qcrhiplumbing.cpp
    LIBRARIES
        Qt::Gui
        Qt::GuiPrivate
        Qt::CanvasPainter
        Qt::CanvasPainterPrivate
)

qt_add_canvas_brush(tst_qcrhiplumbing rendertestbrush
    FRAGMENT "shaders/rendertestbrush.frag"
    VERTEX "shaders/rendertestbrush.vert"
    PREFIX "/"
)

qt_add_canvas_brush(tst_qcrhiplumbing FunctionBrush
    FRAGMENT "shaders/functionbrush.frag"
    VERTEX "shaders/functionbrush.vert"
    PREFIX "/brushes"
)

# Moves the vertices inside a vertical band
qt_add_canvas_brush(tst_qcrhiplumbing MoveBrush
    FRAGMENT "shaders/movebrush.frag"
    VERTEX "shaders/movebrush.vert"
    PREFIX "/brushes"
)

qt_add_canvas_brush(tst_qcrhiplumbing CenterBrush
    FRAGMENT "shaders/centerbrush.frag"
    PREFIX "/brushes"
)

qt_add_canvas_brush(tst_qcrhiplumbing MaxTexturesBrush
    FRAGMENT "shaders/maxtexturesbrush.frag"
    PREFIX "/brushes"
)

qt_add_canvas_brush(tst_qcrhiplumbing LocalSpaceBrush
    FRAGMENT "shaders/localspacebrush.frag"
    PREFIX "/brushes"
)

qt_add_canvas_brush(tst_qcrhiplumbing CanvasSpaceBrush
    FRAGMENT "shaders/canvasspacebrush.frag"
    PREFIX "/brushes"
)
