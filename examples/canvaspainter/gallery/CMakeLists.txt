# Copyright (C) 2025 The Qt Company Ltd.
# SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

cmake_minimum_required(VERSION 3.16)
project(qcgallery LANGUAGES CXX)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Qml Quick ShaderTools CanvasPainter)

qt_standard_project_setup(REQUIRES 6.11)

qt_add_executable(qcgalleryexample
    WIN32
    MACOSX_BUNDLE

    main.cpp
    galleryitem.cpp galleryitem.h
    galleryitemrenderer.cpp galleryitemrenderer.h
)

qt_add_qml_module(qcgalleryexample
    URI
        GalleryExample
    QML_FILES
        main.qml
        TopBar.qml
    RESOURCE_PREFIX
        /
    RESOURCES
        images/pattern1.png
        images/pattern2.png
        fonts/Pacifico.ttf
        images/pattern3.png
        images/qt_development_white.png
        images/face-smile-bw.png
        images/tiger.json
        images/gradient1.png
        images/gradient2.png
        images/gradient3.png
        images/flamenoise.png
    NO_RESOURCE_TARGET_PATH
)

target_link_libraries(qcgalleryexample PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::CanvasPainter
)

#! [brushes]
# Each brush gets a generated C++ class, for example ElectricCloudsBrush
# in electriccloudsbrush.h, with setters for the uniforms of the shaders.
qt_add_canvas_brush(qcgalleryexample ElectricCloudsBrush
    FRAGMENT electricclouds.frag
    PREFIX /qcgalleryexample
    GENERATE_CLASS
)
#! [brushes]
qt_add_canvas_brush(qcgalleryexample FlameBrush
    FRAGMENT flame.frag
    PREFIX /qcgalleryexample
    GENERATE_CLASS
)
qt_add_canvas_brush(qcgalleryexample WobbleTextBrush
    FRAGMENT wobbletext.frag
    VERTEX wobbletext.vert
    PREFIX /qcgalleryexample
    GENERATE_CLASS
)
qt_add_canvas_brush(qcgalleryexample GlowTextBrush
    FRAGMENT glowtext.frag
    PREFIX /qcgalleryexample
    GENERATE_CLASS
)
qt_add_canvas_brush(qcgalleryexample ChargeStrokeBrush
    FRAGMENT chargestroke.frag
    PREFIX /qcgalleryexample
    GENERATE_CLASS
)
qt_add_canvas_brush(qcgalleryexample LiquidBrush
    FRAGMENT liquid.frag
    PREFIX /qcgalleryexample
    GENERATE_CLASS
)
qt_add_canvas_brush(qcgalleryexample PulseLineBrush
    FRAGMENT pulseline.frag
    PREFIX /qcgalleryexample
    GENERATE_CLASS
)
qt_add_canvas_brush(qcgalleryexample ArrowsBrush
    FRAGMENT arrows.frag
    PREFIX /qcgalleryexample
    GENERATE_CLASS
)

install(TARGETS qcgalleryexample
    BUNDLE  DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

qt_generate_deploy_qml_app_script(
    TARGET qcgalleryexample
    OUTPUT_SCRIPT deploy_script
    MACOS_BUNDLE_POST_BUILD
    NO_UNSUPPORTED_PLATFORM_ERROR
    DEPLOY_USER_QML_MODULES_ON_UNSUPPORTED_PLATFORM
)
install(SCRIPT ${deploy_script})
