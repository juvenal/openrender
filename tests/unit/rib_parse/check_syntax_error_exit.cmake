# GitHub #369: a RIB syntax error is an error (RISpec 3.2 Appendix C.2.2, RIE_SYNTAX), not a warning.
#
# Usage: cmake -DORENDER=<orender> -DDISPLAYS=<dir of file.dsply> -DWORKDIR=<scratch dir> -P check_syntax_error_exit.cmake
#
# Runs orender on a good scene and on two malformed ones and checks, for each:
#
#   scene                       exit  stderr has the message  stdout has it  image written
#   good                        0     no                      no             yes
#   unterminated array          255   yes                     no             yes
#   statement with a bad token  255   yes                     no             yes
#
# The image is written for a malformed scene because the default handler ("print") reports and
# goes on: the parser resynchronises on the next request (RISpec 3.2 Appendix C.2.2).

cmake_policy(VERSION 3.19)

foreach(var ORENDER DISPLAYS WORKDIR)
    if(NOT DEFINED ${var})
        message(FATAL_ERROR "check_syntax_error_exit: -D${var}=... is required")
    endif()
endforeach()

file(REMOVE_RECURSE "${WORKDIR}")
file(MAKE_DIRECTORY "${WORKDIR}")

set(header "Display \"@NAME@.tif\" \"file\" \"rgb\"\nFormat 16 16 1\nProjection \"orthographic\"\nWorldBegin\n")
set(footer "Color [1 0 0]\nPolygon \"P\" [-1 -1 1  1 -1 1  1 1 1  -1 1 1]\nWorldEnd\n")

set(good_body "")
# An array that is never closed: the next request token is read as part of it.
set(unterminated_body "Polygon \"P\" [0 0 0  1 0 0  1 1 0\nSphere 1 -1 1 360\n")
# A request name the grammar does not know.
set(badtoken_body "FooBar 1 2 3\n")

set(failures "")
foreach(scene good unterminated badtoken)
    string(REPLACE "@NAME@" "${scene}" hdr "${header}")
    file(WRITE "${WORKDIR}/${scene}.rib" "${hdr}${${scene}_body}${footer}")

    execute_process(COMMAND "${CMAKE_COMMAND}" -E env
            "SHADERS=${SHADERS}" "ORENDERHOME=${ORENDERHOME}" "DISPLAYS=${DISPLAYS}"
            "${ORENDER}" "${scene}.rib"
        WORKING_DIRECTORY "${WORKDIR}"
        OUTPUT_VARIABLE out ERROR_VARIABLE err RESULT_VARIABLE rc)

    string(FIND "${out}" "RIB Parse error" in_out)
    string(FIND "${err}" "RIB Parse error" in_err)
    if(EXISTS "${WORKDIR}/${scene}.tif")
        set(image TRUE)
    else()
        set(image FALSE)
    endif()

    if(scene STREQUAL "good")
        set(want_rc 0)
        set(want_err FALSE)
    else()
        set(want_rc 255)
        set(want_err TRUE)
    endif()

    if(NOT rc EQUAL want_rc)
        string(APPEND failures "  ${scene}: exit status ${rc}, expected ${want_rc}\n")
    endif()
    if(want_err AND in_err EQUAL -1)
        string(APPEND failures "  ${scene}: the message is not on stderr\n")
    endif()
    if(NOT want_err AND NOT in_err EQUAL -1)
        string(APPEND failures "  ${scene}: unexpected message on stderr\n")
    endif()
    if(NOT in_out EQUAL -1)
        string(APPEND failures "  ${scene}: the message went to stdout\n")
    endif()
    if(NOT image)
        string(APPEND failures "  ${scene}: no image written\n")
    endif()
    message(STATUS "${scene}: exit=${rc} stderr_has_message=${want_err}:${in_err} stdout_pos=${in_out} image=${image}")
endforeach()

if(failures)
    message(FATAL_ERROR "A RIB syntax error is not reported as an error (GitHub #369):\n${failures}")
endif()
