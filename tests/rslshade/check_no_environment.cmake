# Shade_NoEnvironment (spec 052, FR-024, tasks.md T071): the library reads no environment variable.
#
#   cmake -DSOURCE_DIR=<repo root> -DEXE=<rslshade_test_api> [-DMUTATE_FILE=<scratch source with a getenv call>] -P check_no_environment.cmake
#
# Two halves:
#   1. no getenv, secure_getenv or environ in the library's sources (src/libshader/shade, every .c, .cpp, .h and .hpp), outside whole-line
#      comments. A scan that reads nothing is a FATAL_ERROR (gotcha 43). -DMUTATE_FILE adds a scratch file to the scan: the check must FAIL.
#   2. the first public surface answers the same with the environment and with none: `rslshade_test_api noenv` prints what orRslsApiVersion,
#      orRslsCapabilities and a few session creations answer, and this script runs it normally and under `env -i` and compares the two texts.
#      (The Phase 7 corpus has its own empty-environment run, T093.)
# The engine's two documented developer switches (ORENDER_INSTR_LEVEL, OPENRENDER_DUMP_JIT_IR, O-6) live in the engine's sources and are
# named in the developer guide, not here.
cmake_minimum_required(VERSION 3.19)
foreach(_v SOURCE_DIR EXE)
    if(NOT DEFINED ${_v} OR "${${_v}}" STREQUAL "")
        message(FATAL_ERROR "check_no_environment: ${_v} is not set")
    endif()
endforeach()

# ---- 1: the sources -------------------------------------------------------------------------------------------------------------------------
file(GLOB_RECURSE _sources "${SOURCE_DIR}/src/libshader/shade/*.c" "${SOURCE_DIR}/src/libshader/shade/*.cpp" "${SOURCE_DIR}/src/libshader/shade/*.h"
    "${SOURCE_DIR}/src/libshader/shade/*.hpp")
if(MUTATE_FILE)
    list(APPEND _sources "${MUTATE_FILE}")
endif()
list(LENGTH _sources _n)
if(_n EQUAL 0)
    message(FATAL_ERROR "check_no_environment: no source under ${SOURCE_DIR}/src/libshader/shade: an empty scan proves nothing")
endif()
set(_hits "")
foreach(_f IN LISTS _sources)
    file(STRINGS "${_f}" _lines)
    set(_i 0)
    foreach(_line IN LISTS _lines)
        math(EXPR _i "${_i} + 1")
        if(_line MATCHES "^[ \t]*(//|/\\*|\\*)")
            continue()
        endif()
        if(_line MATCHES "(^|[^A-Za-z0-9_])(getenv|secure_getenv|environ)([^A-Za-z0-9_]|$)")
            list(APPEND _hits "${_f}:${_i}: ${_line}")
        endif()
    endforeach()
endforeach()
if(_hits)
    string(REPLACE ";" "\n  " _text "${_hits}")
    message(FATAL_ERROR "check_no_environment: the library reads the environment:\n  ${_text}")
endif()

# ---- 2: the same answers with and without an environment --------------------------------------------------------------------------------
if(NOT EXISTS "${EXE}")
    message(FATAL_ERROR "check_no_environment: ${EXE} does not exist: build the tree first")
endif()
find_program(_env env)
if(NOT _env)
    message(FATAL_ERROR "check_no_environment: no env program to run the executable with an empty environment")
endif()
execute_process(COMMAND "${EXE}" noenv RESULT_VARIABLE _rc1 OUTPUT_VARIABLE _with ERROR_VARIABLE _e1)
execute_process(COMMAND "${_env}" -i "${EXE}" noenv RESULT_VARIABLE _rc2 OUTPUT_VARIABLE _without ERROR_VARIABLE _e2)
if(NOT _rc1 EQUAL 0 OR NOT _rc2 EQUAL 0)
    message(FATAL_ERROR "check_no_environment: the program failed (with environment: ${_rc1}, without: ${_rc2}):\n${_e1}${_e2}")
endif()
if("${_with}" STREQUAL "")
    message(FATAL_ERROR "check_no_environment: the program printed nothing: a comparison of nothing proves nothing")
endif()
if(NOT "${_with}" STREQUAL "${_without}")
    message(FATAL_ERROR "check_no_environment: the answers differ with an empty environment:\n--- with ---\n${_with}\n--- without ---\n${_without}")
endif()
message(STATUS "check_no_environment: ${_n} source files read no environment variable; the answers are the same with none")
