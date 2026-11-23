# Copyright (C) 2026 The Qt Company Ltd.
# SPDX-License-Identifier: BSD-3-Clause

include_guard(GLOBAL)

# Preprocesses and bakes the built-in shaders, one by one. The implementation
# comes from the installed Qt6CanvasPainterMacros.cmake file.
function(qt_internal_add_custom_canvas_shaders)
    _qt_internal_add_custom_canvas_shaders_impl(${ARGV})
    cmake_parse_arguments(PARSE_ARGV 2 arg "" "OUTPUT_TARGETS" "")
    if (arg_OUTPUT_TARGETS)
        set(${arg_OUTPUT_TARGETS} ${${arg_OUTPUT_TARGETS}} PARENT_SCOPE)
    endif()
endfunction()
