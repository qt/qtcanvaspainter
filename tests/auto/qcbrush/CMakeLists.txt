# Copyright (C) 2025 The Qt Company Ltd.
# SPDX-License-Identifier: BSD-3-Clause

if(NOT QT_BUILD_STANDALONE_TESTS AND NOT QT_BUILDING_QT)
    cmake_minimum_required(VERSION 3.16)
    project(tst_qcbrush LANGUAGES CXX)
    find_package(Qt6BuildInternals REQUIRED COMPONENTS STANDALONE_TEST)
endif()

qt_internal_add_test(tst_qcbrush
    SOURCES
        tst_qcbrush.cpp
    LIBRARIES
        Qt::Gui
        Qt::GuiPrivate
        Qt::CanvasPainter
        Qt::CanvasPainterPrivate
)

qt_add_canvas_brush(tst_qcbrush uniformbrush
    FRAGMENT "shaders/uniformbrush.frag"
    VERTEX "shaders/uniformbrush.vert"
    PREFIX "/"
)

qt_add_canvas_brush(tst_qcbrush otherbrush
    FRAGMENT "shaders/otherbrush.frag"
    PREFIX "/"
)

qt_add_canvas_brush(tst_qcbrush matrixbrush
    FRAGMENT "shaders/matrixbrush.frag"
    PREFIX "/"
)

# The same uniforms in another order, see testCustomBrushInvalid()
qt_add_canvas_brush(tst_qcbrush layouta
    FRAGMENT "shaders/layouta.frag"
    PREFIX "/"
)

qt_add_canvas_brush(tst_qcbrush texturea
    FRAGMENT "shaders/texturea.frag"
    PREFIX "/"
)

qt_add_canvas_brush(tst_qcbrush textureb
    FRAGMENT "shaders/textureb.frag"
    VERTEX "shaders/textureb.vert"
    PREFIX "/"
)

qt_add_canvas_brush(tst_qcbrush rowmajorbrush
    FRAGMENT "shaders/rowmajorbrush.frag"
    PREFIX "/"
)

qt_add_canvas_brush(tst_qcbrush layoutb
    FRAGMENT "shaders/layoutb.frag"
    VERTEX "shaders/layoutb.vert"
    PREFIX "/"
)

# A brush file naming a vertex shader that does not exist
qt_internal_add_resource(tst_qcbrush "testdata"
    PREFIX
        "/"
    BASE
        "data"
    FILES
        "data/missingvertex.qcb"
)

# Not a custom brush shader on purpose, see oldabi.frag
qt_add_shaders(tst_qcbrush "oldabishaders"
    PREFIX
        "/"
    BASE
        "shaders"
    FILES
        "shaders/oldabi.frag"
        "shaders/oldabi.vert"
)

# Brush with loose uniforms, defaults, and a generated class
qt_add_canvas_brush(tst_qcbrush LooseBrush
    FRAGMENT "shaders/loosebrush.frag"
    VERTEX "shaders/loosebrush.vert"
    PREFIX "/brushes"
    GENERATE_CLASS
)
