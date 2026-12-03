# Copyright (C) 2025 The Qt Company Ltd.
# SPDX-License-Identifier: BSD-3-Clause

# Preprocesses and bakes the built-in shaders of Qt Canvas Painter one by
# one, see qt_internal_add_custom_canvas_shaders().
function(_qt_internal_add_custom_canvas_shaders_impl target resourcename)
    cmake_parse_arguments(PARSE_ARGV 2 arg
        ""
        "PREFIX;BASE;OUTPUT_TARGETS"
        "FILES;OUTPUTS;DEFINES"
    )
    _qt_internal_validate_all_args_are_parsed(arg)

    set(qsb_outputs ${arg_OUTPUTS})
    set(processed_files "")

    math(EXPR file_index "0")
    foreach(file IN LISTS arg_FILES)
        get_filename_component(input_file_absolute ${file} ABSOLUTE)
        get_filename_component(input_file_ext ${file} LAST_EXT)

        set(output_file "${file}.qsb")
        if(arg_OUTPUTS)
            list(GET arg_OUTPUTS ${file_index} output_file)
        else()
            if(arg_BASE)
                get_filename_component(abs_base "${arg_BASE}" ABSOLUTE)
                get_filename_component(abs_output_file "${output_file}" ABSOLUTE)
                file(RELATIVE_PATH output_file "${abs_base}" "${abs_output_file}")
            endif()
            list(APPEND qsb_outputs ${output_file})
        endif()

        # Now output_file ends in .qsb, but it must end with the original .vert
        # or .frag extension since that is required by qsb. The processed file
        # is named after OUTPUTS, so that variants of the same file do not clash.
        set(output_file "${output_file}.qcpre${input_file_ext}")
        set(processed_file "${CMAKE_CURRENT_BINARY_DIR}/.qctempshaders/${output_file}")
        list(APPEND processed_files "${processed_file}")

        set(shadergen_args "")

        list(APPEND shadergen_args "-o")
        list(APPEND shadergen_args "${processed_file}")

        list(APPEND shadergen_args "${input_file_absolute}")

        _qt_internal_get_tool_wrapper_script_path(tool_wrapper)
        set(qcshadergen_executable "$<TARGET_FILE:${QT_CMAKE_EXPORT_NAMESPACE}::qcshadergen>")
        if(CMAKE_GENERATOR STREQUAL "Ninja Multi-Config"
                AND CMAKE_VERSION VERSION_GREATER_EQUAL "3.20")
            set(qcshadergen_executable "$<COMMAND_CONFIG:${qcshadergen_executable}>")
        endif()
        if("$ENV{AXIVION_ANALYSIS}" STREQUAL "1")
            message(STATUS "Skipping qcshadergen executable (Axivion)")
        else()
            add_custom_command(
                OUTPUT
                    ${processed_file}
                COMMAND
                    ${tool_wrapper}
                    ${qcshadergen_executable}
                    ${shadergen_args}
                DEPENDS
                    ${qcshadergen_executable}
                    "${file}"
                VERBATIM
            )
        endif()

        math(EXPR file_index "${file_index}+1")
    endforeach()

    add_custom_target(${target}_${resourcename}_qcpre DEPENDS "${processed_files}")
    add_dependencies(${target} ${target}_${resourcename}_qcpre)

    # GLES 3.0+ and GL 3.2+, and 130 (GL 3.0) for old llvmpipe versions
    set(opengl_glsl_versions "300es,150,130")

    qt_internal_add_shaders(${target} ${resourcename}
        GLSL
            ${opengl_glsl_versions}
        PREFIX
            ${arg_PREFIX}
        FILES
            ${processed_files}
        ORIGINAL_FILES
            ${arg_FILES}
        OUTPUTS
            ${qsb_outputs}
        DEFINES
            ${arg_DEFINES}
        OUTPUT_TARGETS
            output_targets
    )

    if(arg_OUTPUT_TARGETS)
        set(${arg_OUTPUT_TARGETS} "${output_targets}" PARENT_SCOPE)
    endif()
endfunction()

# Processes the shaders of a custom brush together, bakes them, generates the
# brush file (.qcb), and optionally a C++ class. kind is "brush".
function(_qt_internal_add_canvas_shader_impl kind target name)
    cmake_parse_arguments(PARSE_ARGV 3 arg
        "_QT_INTERNAL;GENERATE_CLASS"
        "FRAGMENT;VERTEX;PREFIX;OUTPUT_TARGETS"
        "DEFINES"
    )
    _qt_internal_validate_all_args_are_parsed(arg)

    set(command "qt_add_canvas_${kind}")
    set(extension "qcb")
    if(NOT arg_FRAGMENT)
        message(FATAL_ERROR "${command}: FRAGMENT is required.")
    endif()
    if(NOT name MATCHES "^[A-Za-z_][A-Za-z0-9_]*$")
        message(FATAL_ERROR "${command}: The ${kind} name \"${name}\" must be a valid C++ identifier.")
    endif()

    # Normalize the prefix to start with a slash and not end with one
    set(prefix "${arg_PREFIX}")
    if(NOT prefix MATCHES "^/")
        set(prefix "/${prefix}")
    endif()
    string(REGEX REPLACE "/+$" "" prefix "${prefix}")
    if(prefix STREQUAL "")
        set(resource_path ":/${name}.${extension}")
        set(prefix "/")
    else()
        set(resource_path ":${prefix}/${name}.${extension}")
    endif()

    set(work_dir "${CMAKE_CURRENT_BINARY_DIR}/.qcshaders/${target}/${name}")
    get_filename_component(fragment_abs "${arg_FRAGMENT}" ABSOLUTE)
    set(fragment_out "${work_dir}/${name}.frag")
    set(metadata_out "${work_dir}/${name}.${extension}")
    set(outputs "${fragment_out}" "${metadata_out}")
    set(depends "${fragment_abs}")
    set(shader_files "${fragment_out}")
    set(original_files "${arg_FRAGMENT}")
    set(qsb_outputs "${name}.frag.qsb")
    set(shadergen_args
        --name "${name}"
        --fragment "${fragment_abs}"
        --fragment-output "${fragment_out}"
        --metadata-output "${metadata_out}"
    )
    if(arg_VERTEX)
        get_filename_component(vertex_abs "${arg_VERTEX}" ABSOLUTE)
        set(vertex_out "${work_dir}/${name}.vert")
        list(APPEND outputs "${vertex_out}")
        list(APPEND depends "${vertex_abs}")
        list(APPEND shader_files "${vertex_out}")
        list(APPEND original_files "${arg_VERTEX}")
        list(APPEND qsb_outputs "${name}.vert.qsb")
        list(APPEND shadergen_args --vertex "${vertex_abs}" --vertex-output "${vertex_out}")
    endif()
    if(arg_GENERATE_CLASS)
        set(include_dir "${CMAKE_CURRENT_BINARY_DIR}/.qcshaders/${target}/include")
        string(TOLOWER "${name}" header_base)
        set(header_out "${include_dir}/${header_base}.h")
        list(APPEND outputs "${header_out}")
        list(APPEND shadergen_args --header-output "${header_out}" --resource-path "${resource_path}")
    endif()
    # The defines can use the stroke inputs, see QCShaderPreprocessor::setDefines()
    foreach(define IN LISTS arg_DEFINES)
        list(APPEND shadergen_args --define "${define}")
    endforeach()

    _qt_internal_get_tool_wrapper_script_path(tool_wrapper)
    set(qcshadergen_executable "$<TARGET_FILE:${QT_CMAKE_EXPORT_NAMESPACE}::qcshadergen>")
    if(CMAKE_GENERATOR STREQUAL "Ninja Multi-Config"
            AND CMAKE_VERSION VERSION_GREATER_EQUAL "3.20")
        set(qcshadergen_executable "$<COMMAND_CONFIG:${qcshadergen_executable}>")
    endif()
    if("$ENV{AXIVION_ANALYSIS}" STREQUAL "1")
        message(STATUS "Skipping qcshadergen executable (Axivion)")
    else()
        add_custom_command(
            OUTPUT
                ${outputs}
            COMMAND
                ${tool_wrapper}
                ${qcshadergen_executable}
                ${shadergen_args}
            DEPENDS
                ${qcshadergen_executable}
                ${depends}
            VERBATIM
        )
    endif()

    add_custom_target(${target}_${name}_qc${kind} DEPENDS ${outputs})
    add_dependencies(${target} ${target}_${name}_qc${kind})

    # See _qt_internal_add_custom_canvas_shaders_impl() for the GLSL versions
    set(opengl_glsl_versions "300es,150,130")
    set_source_files_properties("${metadata_out}" PROPERTIES QT_RESOURCE_ALIAS "${name}.${extension}")

    if(arg__QT_INTERNAL)
        qt_internal_add_shaders(${target} "${target}_${name}_qc${kind}_shaders"
            GLSL ${opengl_glsl_versions}
            PREFIX "${prefix}"
            FILES ${shader_files}
            ORIGINAL_FILES ${original_files}
            OUTPUTS ${qsb_outputs}
            DEFINES ${arg_DEFINES}
            OUTPUT_TARGETS shader_targets
        )
        qt_internal_add_resource(${target} "${target}_${name}_qc${kind}_file"
            PREFIX "${prefix}"
            FILES "${metadata_out}"
            OUTPUT_TARGETS resource_targets
        )
    else()
        qt6_add_shaders(${target} "${target}_${name}_qc${kind}_shaders"
            GLSL ${opengl_glsl_versions}
            PREFIX "${prefix}"
            FILES ${shader_files}
            ORIGINAL_FILES ${original_files}
            OUTPUTS ${qsb_outputs}
            DEFINES ${arg_DEFINES}
            OUTPUT_TARGETS shader_targets
        )
        qt6_add_resources(${target} "${target}_${name}_qc${kind}_file"
            PREFIX "${prefix}"
            FILES "${metadata_out}"
            OUTPUT_TARGETS resource_targets
        )
    endif()

    if(arg_GENERATE_CLASS)
        target_sources(${target} PRIVATE "${header_out}")
        target_include_directories(${target} PRIVATE "${include_dir}")
    endif()

    if(arg_OUTPUT_TARGETS)
        set(${arg_OUTPUT_TARGETS} ${shader_targets} ${resource_targets} PARENT_SCOPE)
    endif()
endfunction()

function(qt6_add_canvas_brush)
    _qt_internal_add_canvas_shader_impl(brush ${ARGV})
    cmake_parse_arguments(PARSE_ARGV 2 arg "" "OUTPUT_TARGETS" "")
    if(arg_OUTPUT_TARGETS)
        set(${arg_OUTPUT_TARGETS} ${${arg_OUTPUT_TARGETS}} PARENT_SCOPE)
    endif()
endfunction()

if(NOT QT_NO_CREATE_VERSIONLESS_FUNCTIONS)
    function(qt_add_canvas_brush)
        qt6_add_canvas_brush(${ARGV})
        cmake_parse_arguments(PARSE_ARGV 2 arg "" "OUTPUT_TARGETS" "")
        if(arg_OUTPUT_TARGETS)
            set(${arg_OUTPUT_TARGETS} ${${arg_OUTPUT_TARGETS}} PARENT_SCOPE)
        endif()
    endfunction()
endif()
