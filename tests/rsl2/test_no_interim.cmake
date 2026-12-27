# Spec 044, Phase 11 (T146): Rsl2_NoInterimRefusals. The refusals of constructs a phase of the plan had not built yet (contracts/diagnostics.md section 4) are
# interim: the final tree has none. This script scans a source directory for the marks of one and fails when it finds any:
#   "planned for spec 044"      the wording of an interim refusal (spec 045's refusals are a permanent kind: their number is built at run time, never written here)
#   "not available in .slo yet" the wording of a construct the JIT did not run yet (Phases 5 to 10)
#   "layer1Compiled"            the table of the layer-1 constructs this build compiles (detect.cpp): with every construct built there is no table
#   "reportInterimRefusal"      the helper that wrote an interim refusal
# Comments count: a mark left in a comment is a mark left. The run reads at least one file, or it fails (a scan that reads nothing passes on any tree: CLAUDE.md
# gotcha 43).
#
# Usage: cmake -DSCAN_DIR=<directory> -P test_no_interim.cmake
# Rsl2_NoInterimRefusals scans src/libshader; Rsl2_NoInterimRefusals_Fixture scans no_interim_fixture/ (one file with a mark), registered WILL_FAIL.

if(NOT SCAN_DIR OR NOT IS_DIRECTORY "${SCAN_DIR}")
    message(FATAL_ERROR "test_no_interim.cmake: SCAN_DIR is not a directory: '${SCAN_DIR}'")
endif()

set(_marks "planned for spec 044" "not available in .slo yet" "layer1Compiled" "reportInterimRefusal")
file(GLOB_RECURSE _files "${SCAN_DIR}/*.cpp" "${SCAN_DIR}/*.h" "${SCAN_DIR}/*.hpp" "${SCAN_DIR}/*.c" "${SCAN_DIR}/*.y" "${SCAN_DIR}/*.l"
     "${SCAN_DIR}/*.cmake" "${SCAN_DIR}/*.txt" "${SCAN_DIR}/*.inc")
list(LENGTH _files _count)
if(_count EQUAL 0)
    message(FATAL_ERROR "test_no_interim.cmake: no source file under ${SCAN_DIR}")
endif()

set(_found "")
foreach(_f ${_files})
    file(READ "${_f}" _text)
    foreach(_m ${_marks})
        string(FIND "${_text}" "${_m}" _pos)
        if(NOT _pos EQUAL -1)
            list(APPEND _found "${_f}: \"${_m}\"")
        endif()
    endforeach()
endforeach()

if(_found)
    string(REPLACE ";" "\n  " _list "${_found}")
    message(FATAL_ERROR "interim refusals left in ${SCAN_DIR} (${_count} files read):\n  ${_list}")
endif()
message(STATUS "no interim refusal in ${_count} files under ${SCAN_DIR}")
