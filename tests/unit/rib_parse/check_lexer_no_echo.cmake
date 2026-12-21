# GitHub #373: the RIB lexer prints nothing of its own for text that matches none of its rules.
#
# Usage: cmake -DORENDER=<orender> -DDISPLAYS=<dir of file.dsply> -DWORKDIR=<scratch dir> -P check_lexer_no_echo.cmake
#
# flex's default rule copies unmatched input to stdout (ECHO). Each scene below holds text the lexer has no rule for, and the
# test requires that stdout holds none of it: the text reaches the parser as a bad token and is reported once, on stderr, by
# the error handler (GitHub #369).
#
#   scene          text no rule matches
#   unknown        an unknown request name: FooBar
#   symbols        characters that start no token: @ ^ ~ { } |
#   inarray        the same inside an open array
#
# The message must still be on stderr and stdout must equal the stdout of a good scene (empty today).

cmake_policy(VERSION 3.19)

foreach(var ORENDER DISPLAYS WORKDIR)
    if(NOT DEFINED ${var})
        message(FATAL_ERROR "check_lexer_no_echo: -D${var}=... is required")
    endif()
endforeach()

file(REMOVE_RECURSE "${WORKDIR}")
file(MAKE_DIRECTORY "${WORKDIR}")

set(header "Display \"@NAME@.tif\" \"file\" \"rgb\"\nFormat 16 16 1\nProjection \"orthographic\"\nWorldBegin\n")
set(footer "Color [1 0 0]\nPolygon \"P\" [-1 -1 1  1 -1 1  1 1 1  -1 1 1]\nWorldEnd\n")

set(good_body "")
set(unknown_body "FooBar 1 2 3\n")
set(symbols_body "@ ^ ~ { } |\n")
set(inarray_body "Polygon \"P\" [0 0 0  1 0 0  @ 1 1 0]\n")
set(unknown_text "FooBar")
set(symbols_text "@")
set(inarray_text "@")

set(failures "")
set(good_out "")
foreach(scene good unknown symbols inarray)
    string(REPLACE "@NAME@" "${scene}" hdr "${header}")
    file(WRITE "${WORKDIR}/${scene}.rib" "${hdr}${${scene}_body}${footer}")

    execute_process(COMMAND "${CMAKE_COMMAND}" -E env
            "SHADERS=${SHADERS}" "ORENDERHOME=${ORENDERHOME}" "DISPLAYS=${DISPLAYS}"
            "${ORENDER}" "${scene}.rib"
        WORKING_DIRECTORY "${WORKDIR}"
        OUTPUT_VARIABLE out ERROR_VARIABLE err RESULT_VARIABLE rc)

    if(scene STREQUAL "good")
        set(good_out "${out}")
        message(STATUS "good: exit=${rc} stdout_bytes=[${out}]")
        continue()
    endif()

    string(FIND "${err}" "RIB Parse error" in_err)
    if(in_err EQUAL -1)
        string(APPEND failures "  ${scene}: the parse error is not on stderr\n")
    endif()
    if(NOT out STREQUAL good_out)
        string(APPEND failures "  ${scene}: stdout is not that of a good scene: [${out}]\n")
    endif()
    string(FIND "${out}" "${${scene}_text}" in_out)
    if(NOT in_out EQUAL -1)
        string(APPEND failures "  ${scene}: the lexer echoed \"${${scene}_text}\" to stdout\n")
    endif()
    message(STATUS "${scene}: exit=${rc} stdout=[${out}]")
endforeach()

if(failures)
    message(FATAL_ERROR "The RIB lexer wrote to stdout (GitHub #373):\n${failures}")
endif()
