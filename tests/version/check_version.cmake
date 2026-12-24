# Version_Banner (GitHub #360): the version a program prints is OPENRENDER_VERSION_STRING and is valid SemVer.
#
#   cmake -DPROGRAMS=<exe>[;<exe>...] -DEXPECTED=<OPENRENDER_VERSION_STRING> -DOVERRIDDEN=ON|OFF -P check_version.cmake
#
# Each program is run with `-v` (through ctest, never by hand), and the version is parsed from its banner line
# `... Open Rendering Tools <version> (Adheres ...)`. It must equal EXPECTED, and must be SemVer 2.0:
# MAJOR.MINOR.PATCH[-PRERELEASE][+BUILD]. In the tracked tree (OVERRIDDEN=OFF) the string is further limited to
# MAJOR.MINOR.PATCH[-dev.S.F] (S and F non-negative integers: the spec and fix counts); when the marker or the build metadata is overridden any SemVer
# form passes. An unreadable input fails (CLAUDE.md gotcha 43): no programs, no banner line, a program that exits non-zero.
cmake_minimum_required(VERSION 3.19)

foreach(_v PROGRAMS EXPECTED)
    if(NOT DEFINED ${_v} OR "${${_v}}" STREQUAL "")
        message(FATAL_ERROR "check_version: ${_v} is not set")
    endif()
endforeach()

set(_semver "^(0|[1-9][0-9]*)\\.(0|[1-9][0-9]*)\\.(0|[1-9][0-9]*)(-[0-9A-Za-z.-]+)?(\\+[0-9A-Za-z.-]+)?$")
set(_tracked "^[0-9]+\\.[0-9]+\\.[0-9]+(-dev\\.[0-9]+\\.[0-9]+)?$")

if(NOT "${EXPECTED}" MATCHES "${_semver}")
    message(FATAL_ERROR "check_version: OPENRENDER_VERSION_STRING '${EXPECTED}' is not SemVer")
endif()
if(NOT OVERRIDDEN AND NOT "${EXPECTED}" MATCHES "${_tracked}")
    message(FATAL_ERROR "check_version: '${EXPECTED}' does not match ${_tracked} (the tracked marker is dev.S.F)")
endif()

foreach(_exe IN LISTS PROGRAMS)
    if(NOT EXISTS "${_exe}")
        message(FATAL_ERROR "check_version: ${_exe} does not exist: build the tree first")
    endif()
    execute_process(COMMAND "${_exe}" -v RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err TIMEOUT 60)
    if(NOT _rc EQUAL 0)
        message(FATAL_ERROR "check_version: ${_exe} -v exited ${_rc}\n${_out}${_err}")
    endif()
    if(NOT "${_out}" MATCHES "Open Rendering Tools ([^ ]+) \\(Adheres")
        message(FATAL_ERROR "check_version: no banner line in the output of ${_exe} -v:\n${_out}")
    endif()
    set(_printed "${CMAKE_MATCH_1}")
    if(NOT _printed STREQUAL EXPECTED)
        message(FATAL_ERROR "check_version: ${_exe} -v prints '${_printed}', OPENRENDER_VERSION_STRING is '${EXPECTED}'")
    endif()
    if(NOT "${_printed}" MATCHES "${_semver}")
        message(FATAL_ERROR "check_version: '${_printed}' (${_exe}) is not SemVer")
    endif()
    if(NOT OVERRIDDEN AND NOT "${_printed}" MATCHES "${_tracked}")
        message(FATAL_ERROR "check_version: '${_printed}' (${_exe}) does not match ${_tracked}")
    endif()
    message(STATUS "${_exe} -v prints ${_printed}")
endforeach()
