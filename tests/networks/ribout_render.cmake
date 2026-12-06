# Spec 034 (tasks.md T115, Pattern_RibOutRender): SC-005's "the same render". For each scene the in-process writer (test_pattern_ribout Write) reads
# it and writes it back through CRibOut into the working directory under a name of its own (its Display names its own image), then
# render_pair.cmake renders the original and the written scene and passes only when the two images are byte-identical (EXPECT=EQUAL).
#
#   cmake -DWRITER=<test_pattern_ribout> -DORENDER=<orender> -DSCENES="<a.rib>,<b.rib>" -P ribout_render.cmake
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
    list(APPEND PAIRS "${_scene}|${_written}")
endforeach()
string(REPLACE ";" "," PAIRS "${PAIRS}")
set(EXPECT EQUAL)
include(${_here}/render_pair.cmake)
