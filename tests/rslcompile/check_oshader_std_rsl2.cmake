# Oshader_StdOptionRsl2 (spec 043, FR-014, US5, O-23, tasks.md T110). Hand-written expectations: no captured reference exists. It adds the RSL 2.0 cases
# of -std= in a test of its own, so that the Phase 4 test Oshader_StdOption (approved) is left as it was.
#
#   cmake -DOSHADER=<oshader> -DCLASS_SHADER=<fixtures/rsl2/class.sl> -DRSL1_SOURCE=<an RSL 1 source> -DWORK=<scratch dir> -P check_oshader_std_rsl2.cmake
#
# * the class-shader fixture in auto: the refusal line (FR-021 text naming the construct, the spec that adds it and its line) and exit 3, no object;
# * the same with -std=rsl1: the RSL 1 parser's own error lines (a "Parse error") and exit 3, no refusal line, no object;
# * -std=rsl2 on an RSL 1 source: compiles (FR-020): exit 0, one object, no error line on stderr (the forced level stamps nothing).
cmake_minimum_required(VERSION 3.19)
foreach(_v OSHADER CLASS_SHADER RSL1_SOURCE WORK)
    if(NOT DEFINED ${_v} OR "${${_v}}" STREQUAL "")
        message(FATAL_ERROR "Oshader_StdOptionRsl2: ${_v} is not set")
    endif()
endforeach()
foreach(_f "${OSHADER}" "${CLASS_SHADER}" "${RSL1_SOURCE}")
    if(NOT EXISTS "${_f}")
        message(FATAL_ERROR "Oshader_StdOptionRsl2: ${_f} does not exist")
    endif()
endforeach()
unset(ENV{SHADERS_INCLUDE})
unset(ENV{PPINC})
unset(ENV{OPENRENDER_DUMP_IR})

function(run label source)
    set(dir "${WORK}/${label}")
    file(REMOVE_RECURSE "${dir}")
    file(MAKE_DIRECTORY "${dir}")
    get_filename_component(_name "${source}" NAME)
    file(COPY "${source}" DESTINATION "${dir}")
    execute_process(COMMAND "${OSHADER}" ${ARGN} "${_name}" WORKING_DIRECTORY "${dir}"
        RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err TIMEOUT 120)
    file(GLOB objects RELATIVE "${dir}" "${dir}/*.rslo" "${dir}/*.slo")
    set(${label}_rc "${rc}" PARENT_SCOPE)
    set(${label}_err "${err}" PARENT_SCOPE)
    set(${label}_objects "${objects}" PARENT_SCOPE)
endfunction()

run(auto "${CLASS_SHADER}")
run(rsl1 "${CLASS_SHADER}" -std=rsl1)
run(forced "${RSL1_SOURCE}" -std=rsl2)

set(_problems "")
if(NOT auto_rc EQUAL 3 OR NOT "${auto_objects}" STREQUAL "" OR NOT auto_err MATCHES "class\\.sl\\(3\\) Error: not supported by this library version yet: a class shader \\(planned for spec 045\\)\n")
    string(APPEND _problems "\n  auto on the class shader: exit ${auto_rc} (expected 3), objects '${auto_objects}', stderr:\n${auto_err}")
endif()
if(NOT rsl1_rc EQUAL 3 OR NOT "${rsl1_objects}" STREQUAL "" OR NOT rsl1_err MATCHES "Parse error" OR rsl1_err MATCHES "RSL 2\\.0 not supported")
    string(APPEND _problems "\n  -std=rsl1 on the class shader: exit ${rsl1_rc} (expected 3), objects '${rsl1_objects}', stderr (expected the RSL 1 parser's Parse error, no refusal line):\n${rsl1_err}")
endif()
get_filename_component(_n "${RSL1_SOURCE}" NAME)
get_filename_component(_stem "${RSL1_SOURCE}" NAME_WE)
if(NOT forced_rc EQUAL 0 OR NOT "${forced_objects}" STREQUAL "${_stem}.rslo" OR forced_err MATCHES "Error|not supported")
    string(APPEND _problems "\n  -std=rsl2 on an RSL 1 source: exit ${forced_rc} (expected 0), objects '${forced_objects}' (expected ${_stem}.rslo), stderr (expected no error line):\n${forced_err}")
endif()
if(_problems)
    message(FATAL_ERROR "Oshader_StdOptionRsl2:${_problems}")
endif()
message(STATUS "Oshader_StdOptionRsl2: auto refuses the class shader, -std=rsl1 reports the RSL 1 parser's error, -std=rsl2 compiles an RSL 1 source")
