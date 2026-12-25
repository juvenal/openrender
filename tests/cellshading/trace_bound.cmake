# GitHub #279: the rays a scene traces with `cells` against `hits` (cmake -P script).
#
#   cmake -DORENDER=<orender> -DSCENE=<scene.rib> -DMAX_RATIO=<n> [-DMAX_REQUIRED_RATIO=...] -P trace_bound.cmake
#
# The scene prints its own statistics (Option "statistics" "int endofframe"). It is rendered at -t:1 once with `hits` and once with `cells` (the line is
# put after the version statement of a copy, never of the tracked scene); "Total Traced" of each is read from the statistics. The test passes when
# cells <= MAX_RATIO * hits. `hits` shades only the rays the camera sends, so its count is the number a camera hit needs; `cells` may trace from the
# vertices of the quads its hits lie in and no more. This script calls no git.

foreach(_v ORENDER SCENE MAX_RATIO)
    if(NOT DEFINED ${_v})
        message(FATAL_ERROR "trace_bound.cmake: ${_v} is not set")
    endif()
endforeach()

function(traced_rays mode out_var)
    get_filename_component(_stem "${SCENE}" NAME_WE)
    file(READ "${SCENE}" _body)
    string(REGEX REPLACE "((^|\n)version [^\n]*\n)" "\\1Option \"shadingrate\" \"string camerahits\" [\"${mode}\"]\n" _body "${_body}")
    set(_src "${CMAKE_CURRENT_BINARY_DIR}/${_stem}.${mode}.rib")
    file(WRITE "${_src}" "${_body}")
    file(REMOVE "${_stem}.tif")
    execute_process(COMMAND "${ORENDER}" -x 3 -t -t:1 "${_src}" RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err)
    if(NOT _rc EQUAL 0)
        message(FATAL_ERROR "orender failed (${_rc}) on ${_src}\n${_out}${_err}")
    endif()
    set(_all "${_out}${_err}")
    if(NOT _all MATCHES "Total Traced: ([0-9]+)")
        message(FATAL_ERROR "no 'Total Traced' in the statistics of ${_src}\n${_all}")
    endif()
    set(${out_var} "${CMAKE_MATCH_1}" PARENT_SCOPE)
endfunction()

traced_rays(hits _hits)
traced_rays(cells _cells)
math(EXPR _limit "${MAX_RATIO} * ${_hits}")
message("rays traced: hits ${_hits}, cells ${_cells}, limit (${MAX_RATIO} x hits) ${_limit}")
if(_hits LESS 1)
    message(FATAL_ERROR "the scene traces no ray with hits: it tests nothing")
endif()
if(_cells GREATER _limit)
    message(FATAL_ERROR "FAIL: ${_cells} rays traced with cells, more than ${MAX_RATIO} x the ${_hits} of hits")
endif()
