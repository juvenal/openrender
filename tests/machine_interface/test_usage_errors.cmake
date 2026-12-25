# MachineInterface_UsageErrors (spec 067, T059; FR-019, D4): the usage errors of the options that exist after phase 4.
#
#   `--capabilities` with a scene file          status 1, a message that names --capabilities on stderr, nothing on stdout
#   `--json` without `--capabilities`           status 1, a message that names --json on stderr, nothing on stdout
# each with and without -q (the message is printed also with -q: a usage error is not a diagnostic), and each renders nothing and writes no
# file. The controls: `--capabilities` alone and `--capabilities --json` alone still succeed (a check that refused both options always would
# pass the cases above). The `--events` cases of FR-019 are the test MachineInterface_UsageErrors_events of phase 7.
#
#   cmake -DORENDER=<exe> -DSCENES=<dir> -DWORK=<dir> -DSHADERS=<path> -DORENDERHOME=<dir> -DDISPLAYS=<dir> -P test_usage_errors.cmake
cmake_minimum_required(VERSION 3.19)
include("${CMAKE_CURRENT_LIST_DIR}/capabilities_common.cmake")

foreach(_v ORENDER SCENES WORK SHADERS ORENDERHOME DISPLAYS)
    if(NOT DEFINED ${_v} OR "${${_v}}" STREQUAL "")
        message(FATAL_ERROR "UsageErrors: ${_v} is not set")
    endif()
endforeach()
foreach(_v ORENDER SCENES)
    if(NOT EXISTS "${${_v}}")
        message(FATAL_ERROR "UsageErrors: ${${_v}} does not exist")
    endif()
endforeach()

mi_clear_directory("${WORK}")
file(COPY "${SCENES}/one_frame.rib" DESTINATION "${WORK}")
file(GLOB before RELATIVE "${WORK}" "${WORK}/*")
set(environment "SHADERS=${SHADERS}" "ORENDERHOME=${ORENDERHOME}" "DISPLAYS=${DISPLAYS}")

# usage_case(<case> <option the message names> <arguments...>)
function(usage_case what option)
    string(MAKE_C_IDENTIFIER "${what}" label)
    caps_run(${label} "${environment}" ${ARGN})
    caps_check("${what}: status" "${${label}_RC}" "1")
    caps_contains("${what}: stderr names ${option}" "${${label}_ERR}" "${option}")
    caps_check("${what}: stdout" "${${label}_OUT}" "")
    file(GLOB after RELATIVE "${WORK}" "${WORK}/*")
    caps_check("${what}: no file written" "${after}" "${before}")
endfunction()

usage_case("capabilities with a scene" "--capabilities" --capabilities one_frame.rib)
usage_case("capabilities with a scene, quiet" "--capabilities" -q --capabilities one_frame.rib)
usage_case("capabilities and json with a scene" "--capabilities" --capabilities --json one_frame.rib)
usage_case("scene before the option" "--capabilities" one_frame.rib --capabilities)
usage_case("json without capabilities" "--json" --json one_frame.rib)
usage_case("json without capabilities, quiet" "--json" -q --json one_frame.rib)

# the controls
caps_run(control_text "${environment}" --capabilities)
caps_check("control: --capabilities alone, status" "${control_text_RC}" "0")
caps_run(control_json "${environment}" --capabilities --json)
caps_check("control: --capabilities --json alone, status" "${control_json_RC}" "0")
caps_run(control_render "${environment}" one_frame.rib)
caps_check("control: a scene alone renders" "${control_render_RC}" "0")

caps_finish()
