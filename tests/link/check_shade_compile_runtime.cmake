# Link_ShadeCompileRuntime (spec 052, FR-003, SC-008, tasks.md T098).
#
#   cmake -DEXE=<program linking libRSLCompile and libRSLShade> -DSHADE_LIB=<libRSLShade> -DCOMPILE_LIB=<libRSLCompile> -DWORK=<scratch dir>
#         -P check_shade_compile_runtime.cmake
#
# The program compiles a shader in memory with libRSLCompile, loads it and runs it through libRSLShade (it calls both: under Ubuntu's
# --as-needed a program that referenced nothing of a library would lose it from NEEDED and pass while testing nothing, gotcha 43). The check
# runs it (it must succeed) and reads the dependencies with otool -L (macOS) or readelf -d (Linux NEEDED):
#   the program needs libRSLCompile and libRSLShade;
#   libRSLShade needs libRSLRuntime (the engine);
#   none of the three needs libRSLInfo (the inspection library the engine's loader parser must never meet: gotcha 42).
# A missing program, a program that fails and an empty listing are errors. A mutation run points EXE at a program that does not link the
# libraries (e.g. /usr/bin/true) with -DMUTATE_SKIP_RUN=ON: the check must FAIL.
cmake_minimum_required(VERSION 3.19)
foreach(_v EXE SHADE_LIB COMPILE_LIB WORK)
    if(NOT DEFINED ${_v} OR "${${_v}}" STREQUAL "")
        message(FATAL_ERROR "Link_ShadeCompileRuntime: ${_v} is not set")
    endif()
    if(NOT EXISTS "${${_v}}" AND NOT _v STREQUAL "WORK")
        message(FATAL_ERROR "Link_ShadeCompileRuntime: ${${_v}} does not exist")
    endif()
endforeach()
file(MAKE_DIRECTORY "${WORK}")

function(deps file out)
    if(CMAKE_HOST_APPLE)
        execute_process(COMMAND otool -L "${file}" OUTPUT_VARIABLE _o RESULT_VARIABLE _rc)
    else()
        execute_process(COMMAND readelf -d "${file}" OUTPUT_VARIABLE _o RESULT_VARIABLE _rc)
    endif()
    if(NOT _rc EQUAL 0 OR "${_o}" STREQUAL "")
        message(FATAL_ERROR "Link_ShadeCompileRuntime: could not read the dependencies of ${file}")
    endif()
    set(${out} "${_o}" PARENT_SCOPE)
endfunction()

set(_problems "")
if(NOT MUTATE_SKIP_RUN)
    execute_process(COMMAND "${EXE}" WORKING_DIRECTORY "${WORK}" RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err TIMEOUT 120)
    if(NOT _rc EQUAL 0)
        string(APPEND _problems "\n  ${EXE} failed (${_rc}): ${_out}${_err}")
    endif()
endif()

deps("${EXE}" _exe_deps)
deps("${SHADE_LIB}" _shade_deps)
deps("${COMPILE_LIB}" _compile_deps)
foreach(_need libRSLCompile libRSLShade)
    if(NOT "${_exe_deps}" MATCHES "${_need}")
        string(APPEND _problems "\n  the program does not load ${_need}:\n${_exe_deps}")
    endif()
endforeach()
if(NOT "${_shade_deps}" MATCHES "libRSLRuntime")
    string(APPEND _problems "\n  libRSLShade does not load libRSLRuntime:\n${_shade_deps}")
endif()
foreach(_set exe shade compile)
    if("${_${_set}_deps}" MATCHES "libRSLInfo")
        string(APPEND _problems "\n  the ${_set} listing names libRSLInfo:\n${_${_set}_deps}")
    endif()
endforeach()

if(_problems)
    message(FATAL_ERROR "Link_ShadeCompileRuntime failed:${_problems}")
endif()
message(STATUS "Link_ShadeCompileRuntime: the program ran and loads libRSLCompile and libRSLShade, libRSLShade loads libRSLRuntime, no libRSLInfo")
