# Copyright (C) 2026 The Qt Company Ltd.
# SPDX-License-Identifier: BSD-3-Clause

if(NOT QT_BUILD_STANDALONE_TESTS AND NOT QT_BUILDING_QT)
    cmake_minimum_required(VERSION 3.16)
    project(canvaspainter_qmlscenegrabber LANGUAGES CXX)
    find_package(Qt6BuildInternals REQUIRED COMPONENTS STANDALONE_TEST)
endif()

qt_internal_add_executable(canvaspainter_qmlscenegrabber
    OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/.." # special case
    SOURCES
        main.cpp
    LIBRARIES
        Qt::CorePrivate
        Qt::Gui
        Qt::Quick
        Qt::CanvasPainter
)

# Turn it into a QML module which has no plugin (i.e. just a backing target)
qt6_add_qml_module(canvaspainter_qmlscenegrabber
    URI "QtCanvasPainter.Lancelot"
    VERSION "${PROJECT_VERSION}"
    NO_GENERATE_PLUGIN_SOURCE
    RESOURCE_PREFIX "/"
)

# The brushes of data/canvas2d/custombrushes.qml, the same as in the C++ tests
set(shaders_dir "${CMAKE_CURRENT_SOURCE_DIR}/../canvaspainting/shaders")
qt_add_canvas_brush(canvaspainter_qmlscenegrabber glowbrush
    FRAGMENT "${shaders_dir}/glowbrush.frag"
    PREFIX "/"
)
qt_add_canvas_brush(canvaspainter_qmlscenegrabber stripebrush
    FRAGMENT "${shaders_dir}/stripebrush.frag"
    PREFIX "/brushes"
)
qt_add_canvas_brush(canvaspainter_qmlscenegrabber texturebrush
    FRAGMENT "${shaders_dir}/texturebrush.frag"
    PREFIX "/brushes"
)
qt_add_canvas_brush(canvaspainter_qmlscenegrabber canvasbrush
    FRAGMENT "${shaders_dir}/canvasbrush.frag"
    PREFIX "/brushes"
)
qt_add_canvas_brush(canvaspainter_qmlscenegrabber wavebrush
    FRAGMENT "${shaders_dir}/wavebrush.frag"
    VERTEX "${shaders_dir}/wavebrush.vert"
    PREFIX "/brushes"
)
