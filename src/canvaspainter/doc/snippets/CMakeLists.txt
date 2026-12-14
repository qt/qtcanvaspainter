# Copyright (C) 2025 The Qt Company Ltd.
# SPDX-License-Identifier: LicenseRef-Qt-Commercial OR BSD-3-Clause

add_library(canvaspainter_snippets OBJECT
    paintdriver-ex-1.cpp
)

if(TARGET Qt::Quick)
    target_sources(canvaspainter_snippets PRIVATE
        item-ex-1.cpp
        renderer-ex-1.cpp
    )
endif()

if(TARGET Qt::Widgets)
    target_sources(canvaspainter_snippets PRIVATE
        widget-canvas-ex-1.cpp
        widget-ex-1.cpp
    )
endif()

target_link_libraries(canvaspainter_snippets PRIVATE
    Qt::CanvasPainter
    Qt::Gui
    Qt::GuiPrivate
)
