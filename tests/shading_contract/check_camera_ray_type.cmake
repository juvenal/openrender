# Spec 058 (#267): CameraRayType_SourceScan and CameraRayType_SourceScan_Fixture.
#
# After spec 058 the camera ray type is stated by the producer, so no code decides "a camera batch" by testing `rayType == None || rayType == Camera`
# (the inference the renderer made before: a grid was None, a raytrace camera hit Camera). This script scans a directory for that form of test, in
# either order and either spelling of the enumerators, and fails (FATAL_ERROR) on a match.
#
#   -DSCAN_DIR=<directory>   scanned recursively for *.cpp, *.cc, *.h, *.hpp and *.inl (and for *.txt when -DFIXTURE=ON)
#   -DFIXTURE=ON             the run over the fixture directory: the fixture holds the old test, so the script must fail there (WILL_FAIL)
#
# No git (a tarball build has none): file(GLOB_RECURSE) only. An unreadable or empty file list is itself a FATAL_ERROR: a scan that reads nothing
# passes on anything (GitHub gotcha 43).
if(NOT SCAN_DIR OR NOT IS_DIRECTORY "${SCAN_DIR}")
    message(FATAL_ERROR "check_camera_ray_type: SCAN_DIR '${SCAN_DIR}' is not a directory")
endif()
set(_patterns "${SCAN_DIR}/*.cpp" "${SCAN_DIR}/*.cc" "${SCAN_DIR}/*.h" "${SCAN_DIR}/*.hpp" "${SCAN_DIR}/*.inl")
if(FIXTURE)
    list(APPEND _patterns "${SCAN_DIR}/*.txt")
endif()
file(GLOB_RECURSE _files ${_patterns})
list(LENGTH _files _count)
if(_count EQUAL 0)
    message(FATAL_ERROR "check_camera_ray_type: no file to scan under '${SCAN_DIR}' (a scan that reads nothing proves nothing)")
endif()

# `rayType == [ns::]RayType::None || [x.]rayType == [ns::]RayType::Camera`, and the reverse order. CMake's regex has no \s, \w or \|: a literal
# bar is [|], blanks are [ \t]*.
set(_none "[A-Za-z_:]*RayType::None")
set(_camera "[A-Za-z_:]*RayType::Camera")
set(_lhs "rayType[ \t]*==[ \t]*")
set(_or "[ \t]*[|][|][ \t]*[A-Za-z_.>()-]*")
set(_forms
    "${_lhs}${_none}${_or}${_lhs}${_camera}"
    "${_lhs}${_camera}${_or}${_lhs}${_none}")

set(_matches "")
foreach(_f IN LISTS _files)
    file(READ "${_f}" _text)
    foreach(_re IN LISTS _forms)
        string(REGEX MATCHALL "${_re}" _hits "${_text}")
        list(LENGTH _hits _n)
        if(_n GREATER 0)
            list(APPEND _matches "${_f} (${_n} match(es) of the form `${_re}`)")
        endif()
    endforeach()
endforeach()

if(_matches)
    list(JOIN _matches "\n  " _list)
    message(FATAL_ERROR "check_camera_ray_type: the old camera test `rayType == None || rayType == Camera` remains in:\n  ${_list}")
endif()
message(STATUS "check_camera_ray_type: ${_count} file(s) scanned under ${SCAN_DIR}, no match")
