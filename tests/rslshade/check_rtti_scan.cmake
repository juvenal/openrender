# Shade_RttiBoundary_Scan (spec 052, research R18 item 6, task T139).
#
#   cmake -DDIR=<directory> [-DEXPECT_HIT=ON] -P check_rtti_scan.cmake
#
# The facade's own sources (src/libshader/shade) contain no dynamic_cast and no typeid: a cast on an engine type must be made by the engine, on its side of the
# hidden-visibility boundary, never here. An unreadable directory and a directory that holds no source are FATAL_ERROR, never a pass (gotcha 43). The mutation run
# gives it a fixture that has one (-DEXPECT_HIT=ON) and the scan must find it.
cmake_minimum_required(VERSION 3.19)
if(NOT DEFINED DIR OR NOT IS_DIRECTORY "${DIR}")
    message(FATAL_ERROR "Shade_RttiBoundary_Scan: DIR is not a directory: '${DIR}'")
endif()
file(GLOB_RECURSE _sources "${DIR}/*.cpp" "${DIR}/*.h" "${DIR}/*.hpp" "${DIR}/*.cc")
list(LENGTH _sources _count)
if(_count EQUAL 0)
    message(FATAL_ERROR "Shade_RttiBoundary_Scan: no source file under ${DIR}")
endif()
set(_hits "")
foreach(_f IN LISTS _sources)
    file(READ "${_f}" _text)
    # comments are not code: strip // and /* */ before looking
    string(REGEX REPLACE "/\\*[^*]*\\*+([^/*][^*]*\\*+)*/" "" _text "${_text}")
    string(REGEX REPLACE "//[^\n]*" "" _text "${_text}")
    if(_text MATCHES "dynamic_cast[ \t]*<" OR _text MATCHES "[^A-Za-z_]typeid[ \t]*\\(")
        list(APPEND _hits "${_f}")
    endif()
endforeach()
if(EXPECT_HIT)
    if(NOT _hits)
        message(FATAL_ERROR "Shade_RttiBoundary_Scan: the mutation fixture was not found by the scan (the scan reads nothing useful)")
    endif()
    message(STATUS "Shade_RttiBoundary_Scan: the fixture's dynamic_cast or typeid was found, as it must be: ${_hits}")
else()
    if(_hits)
        message(FATAL_ERROR "Shade_RttiBoundary_Scan: dynamic_cast or typeid in the facade's sources (a cast on an engine type belongs to the engine):\n  ${_hits}")
    endif()
    message(STATUS "Shade_RttiBoundary_Scan: ${_count} sources under ${DIR}, no dynamic_cast, no typeid")
endif()
