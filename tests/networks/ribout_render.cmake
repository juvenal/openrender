# Spec 034 (tasks.md T115, Pattern_RibOutRender): SC-005's "the same render". For each scene the in-process writer (test_pattern_ribout Write) reads
# it and writes it back through CRibOut into the working directory under a name of its own (its Display names its own image), then
# render_pair.cmake renders the original and the written scene and passes only when the two images are byte-identical (EXPECT=EQUAL).
#
#   cmake -DWRITER=<test_pattern_ribout> -DORENDER=<orender> -DSCENES="<a.rib>,<b.rib>" [-DREQUIRE_SHADERFORMAT=<rslo|slo>] -P ribout_render.cmake
#
# REQUIRE_SHADERFORMAT (the `-slo` twin): the scene names its shader format with `Option "shaderformat" "default" ["<format>"]`, and the writer
# must keep that line (GitHub #298: it used to drop the option, so a written `-slo` scene rendered as `.rslo`). The two formats render
# bit-identical images, so the byte comparison alone cannot tell them apart: the line in the written text is the assertion that the
# written scene still asks for the format. The check reads the scene and the written file only (no git).
#
# The environment (SHADERS, ORENDERHOME, DISPLAYS) comes from the test. This script calls no git (tests never do).

foreach(_v WRITER ORENDER SCENES)
    if(NOT DEFINED ${_v})
        message(FATAL_ERROR "ribout_render.cmake: ${_v} is not set")
    endif()
endforeach()

string(REPLACE "," ";" SCENES "${SCENES}")
set(_here ${CMAKE_CURRENT_LIST_DIR})
set(PAIRS "")
foreach(_scene IN LISTS SCENES)
    get_filename_component(_stem "${_scene}" NAME_WE)
    set(_written "${CMAKE_CURRENT_BINARY_DIR}/${_stem}-written.rib")
    file(REMOVE "${_written}")
    execute_process(COMMAND "${WRITER}" Write "${_scene}" "${_written}"
        RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err)
    if(NOT _rc EQUAL 0 OR NOT EXISTS "${_written}")
        message(FATAL_ERROR "the writer failed (${_rc}) on ${_scene}\n${_out}${_err}")
    endif()
    if(DEFINED REQUIRE_SHADERFORMAT)
        set(_line "Option \"shaderformat\" \"default\" [\"${REQUIRE_SHADERFORMAT}\"]")
        file(READ "${_scene}" _in_text)
        file(READ "${_written}" _out_text)
        string(FIND "${_in_text}" "${_line}" _in_at)
        string(FIND "${_out_text}" "${_line}" _out_at)
        if(_in_at EQUAL -1)
            message(FATAL_ERROR "${_scene} has no line: ${_line}")
        endif()
        if(_out_at EQUAL -1)
            message(FATAL_ERROR "the written scene ${_written} lost the line: ${_line}")
        endif()
        message("${_written}: keeps ${_line}")
    endif()
    list(APPEND PAIRS "${_scene}|${_written}")
endforeach()
string(REPLACE ";" "," PAIRS "${PAIRS}")
set(EXPECT EQUAL)
include(${_here}/render_pair.cmake)
