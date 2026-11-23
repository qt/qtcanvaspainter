# Copyright (C) 2026 The Qt Company Ltd.
# SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

cmake_minimum_required(VERSION 3.16)
project(orbit LANGUAGES CXX)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2 ShaderTools CanvasPainter)

qt_standard_project_setup(REQUIRES 6.13)

qt_add_executable(orbitexample
    WIN32
    MACOSX_BUNDLE

    main.cpp
    orbititem.cpp orbititem.h
    orbitrenderer.cpp orbitrenderer.h
    orbitstate.cpp orbitstate.h
)

target_link_libraries(orbitexample PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::CanvasPainter
)

qt_add_qml_module(orbitexample
    URI
        Orbit
    QML_FILES
        Main.qml
    RESOURCES
        images/background_dark_bw.webp
        images/background_light_bw.webp
        images/clouds.webp
        images/fog.webp
        images/rain.webp
    RESOURCE_PREFIX
        /
    NO_RESOURCE_TARGET_PATH
)

# The custom brushes, each with a C++ class such as NebulaBrush in nebulabrush.h
#! [brushes]
foreach(brush Nebula PulseLine DotFill LiquidBar WatchFace NodeLink NodeOrb)
    string(TOLOWER ${brush} file)
    qt_add_canvas_brush(orbitexample ${brush}Brush
        FRAGMENT brushes/${file}.frag
        PREFIX /brushes
        GENERATE_CLASS
    )
endforeach()
#! [brushes]

# The activity rings, a straight stroke bent into a ring in the vertex shader
#! [vertex brush]
qt_add_canvas_brush(orbitexample CircleBarBrush
    FRAGMENT brushes/circlebar.frag
    VERTEX brushes/circlebar.vert
    PREFIX /brushes
    GENERATE_CLASS
)
#! [vertex brush]

install(TARGETS orbitexample
    BUNDLE  DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

qt_generate_deploy_qml_app_script(
    TARGET orbitexample
    OUTPUT_SCRIPT deploy_script
    MACOS_BUNDLE_POST_BUILD
    NO_UNSUPPORTED_PLATFORM_ERROR
    DEPLOY_USER_QML_MODULES_ON_UNSUPPORTED_PLATFORM
)
install(SCRIPT ${deploy_script})
