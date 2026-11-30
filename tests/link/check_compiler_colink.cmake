# Link_CompilerCoLink (spec 043, FR-026, contracts/targets-and-package.md "Link checks"; tasks.md T063).
#
#   cmake -DRUNTIME_EXE=<program linking libRSLCompile and libRSLRuntime> -DINFO_EXE=<program linking libRSLCompile and libRSLInfo>
#         -DSHADER=<a shipped .sl> -DINCLUDE_DIR=<shaders/includes> -DPROBE=<probe .sl> -DWORK=<scratch dir> -P check_compiler_colink.cmake
#
# Each program compiles a source with the library's C API and reads the object back through the other library; here each is run
# (it must succeed) and its dependencies are read with otool -L (macOS) or readelf -d (Linux NEEDED) to prove that BOTH owners are
# loaded: under Ubuntu's --as-needed a program that referenced nothing of libRSLCompile would lose it from NEEDED and pass while
# testing nothing (gotcha 43). A missing program, a program that fails, and an empty dependency listing are errors.
#
# A mutation run points RUNTIME_EXE or INFO_EXE at a program that does not link the library (e.g. /usr/bin/true): the check must FAIL.
cmake_minimum_required(VERSION 3.19)
foreach(_v RUNTIME_EXE INFO_EXE SHADER INCLUDE_DIR PROBE WORK)
    if(NOT DEFINED ${_v} OR "${${_v}}" STREQUAL "")
        message(FATAL_ERROR "Link_CompilerCoLink: ${_v} is not set")
    endif()
    if(NOT EXISTS "${${_v}}" AND NOT _v STREQUAL "WORK")
        message(FATAL_ERROR "Link_CompilerCoLink: ${${_v}} does not exist")
    endif()
endforeach()
file(MAKE_DIRECTORY "${WORK}")

function(deps exe out)
    if(CMAKE_HOST_APPLE)
        execute_process(COMMAND otool -L "${exe}" OUTPUT_VARIABLE _o RESULT_VARIABLE _rc)
    else()
        execute_process(COMMAND readelf -d "${exe}" OUTPUT_VARIABLE _o RESULT_VARIABLE _rc)
    endif()
    if(NOT _rc EQUAL 0 OR "${_o}" STREQUAL "")
        message(FATAL_ERROR "Link_CompilerCoLink: could not read the dependencies of ${exe}")
    endif()
    set(${out} "${_o}" PARENT_SCOPE)
endfunction()

set(_problems "")
foreach(_case "runtime|${RUNTIME_EXE}|libRSLRuntime" "info|${INFO_EXE}|libRSLInfo")
    string(REPLACE "|" ";" _parts "${_case}")
    list(GET _parts 0 _name)
    list(GET _parts 1 _exe)
    list(GET _parts 2 _other)
    if(NOT MUTATE_SKIP_RUN)
        if(_name STREQUAL "runtime")
            execute_process(COMMAND "${_exe}" "${PROBE}" "${WORK}/colink-runtime.rslo" WORKING_DIRECTORY "${WORK}"
                RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err TIMEOUT 120)
        else()
            execute_process(COMMAND "${_exe}" "${SHADER}" "${INCLUDE_DIR}" "${WORK}/colink-info.rslo" WORKING_DIRECTORY "${WORK}"
                RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err TIMEOUT 120)
        endif()
        if(NOT _rc EQUAL 0)
            string(APPEND _problems "\n  ${_name}: ${_exe} failed (${_rc}): ${_out}${_err}")
            continue()
        endif()
    endif()
    deps("${_exe}" _d)
    if(NOT _d MATCHES "libRSLCompile")
        string(APPEND _problems "\n  ${_name}: ${_exe} does not load libRSLCompile (it calls nothing of it, so the check proves nothing)")
    endif()
    if(NOT _d MATCHES "${_other}")
        string(APPEND _problems "\n  ${_name}: ${_exe} does not load ${_other}")
    endif()
endforeach()
if(NOT "${_problems}" STREQUAL "")
    message(FATAL_ERROR "Link_CompilerCoLink:${_problems}")
endif()
message(STATUS "Link_CompilerCoLink: libRSLCompile loads with libRSLRuntime and with libRSLInfo, and both programs ran")
