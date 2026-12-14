# Shade_NoGit (spec 052, FR-031, tasks.md T072; model: tests/rslcompile/check_no_git.cmake): no CMake file this spec adds runs git. Tarball
# builds have no .git, so a test or a build step that called it would fail there. The scan covers tests/rslshade (every .cmake file and
# CMakeLists.txt) and the library's own src/libshader/shade/CMakeLists.txt.
#
#   cmake -DSOURCE_DIR=<repo root> [-DMUTATE_FILE=<scratch file with a git call>] -P check_no_git.cmake
#
# An empty or unreadable file list, fewer than four files, and a missing file are a FATAL_ERROR (gotcha 43). -DMUTATE_FILE adds a scratch
# file to the scan: the check must FAIL on it.
cmake_minimum_required(VERSION 3.19)
if(NOT DEFINED SOURCE_DIR OR "${SOURCE_DIR}" STREQUAL "")
    message(FATAL_ERROR "check_no_git: SOURCE_DIR is not set")
endif()
file(GLOB_RECURSE _files "${SOURCE_DIR}/tests/rslshade/*.cmake" "${SOURCE_DIR}/tests/rslshade/CMakeLists.txt")
list(APPEND _files "${SOURCE_DIR}/src/libshader/shade/CMakeLists.txt")
if(MUTATE_FILE)
    list(APPEND _files "${MUTATE_FILE}")
endif()
list(LENGTH _files _n)
if(_n LESS 4)
    message(FATAL_ERROR "check_no_git: only ${_n} files to scan under ${SOURCE_DIR}: an empty scan proves nothing")
endif()
# the patterns are spelled with a split so that this file does not match itself
set(_g "g")
set(_patterns "COMMAND ${_g}it" "find_package\\(${_g}it" "execute_process\\([^)]*${_g}it ")
set(_hits "")
foreach(_f IN LISTS _files)
    if(NOT EXISTS "${_f}")
        message(FATAL_ERROR "check_no_git: ${_f} does not exist")
    endif()
    if(_f MATCHES "check_no_git\\.cmake$")
        continue()
    endif()
    file(READ "${_f}" _text)
    foreach(_p IN LISTS _patterns)
        if(_text MATCHES "${_p}")
            list(APPEND _hits "${_f}: ${_p}")
        endif()
    endforeach()
endforeach()
if(_hits)
    message(FATAL_ERROR "check_no_git: a CMake file of this spec runs git:\n  ${_hits}")
endif()
message(STATUS "check_no_git: ${_n} files scanned, none runs git")
