# Spec 042 (adapted from tests/cellshading/render_pair.cmake, which this script does not edit): render one complete scene twice with orender and compare the two
# images byte for byte, then require the image to be lit (an image of nothing is equal to itself).
#
#   cmake -DORENDER=<orender> -DSCENE=<scene.rib> -DTHREADS_A=<n> -DTHREADS_B=<n|P:n> -DSTATS=<test_thread_identity_raytrace> -DMIN_LIT=<fraction> -DMIN_LEVELS=<n> -P render_identity.cmake
#
# The scene's Display writes "<scene file name without .rib>.tif" into the working directory. A thread count is `-t:<n>`; `P:<n>` is `-P:<n>`, <n> network servers on
# this host. Both renders must exit 0 (a refused frame is a failure here, not a skipped test). The environment (SHADERS, ORENDERHOME, DISPLAYS) comes from the test.
# This script calls no git.

foreach(_v ORENDER SCENE THREADS_A THREADS_B STATS MIN_LIT MIN_LEVELS)
    if(NOT DEFINED ${_v})
        message(FATAL_ERROR "render_identity.cmake: ${_v} is not set")
    endif()
endforeach()

get_filename_component(_stem "${SCENE}" NAME_WE)

function(render_one threads tag out_var)
    if(threads MATCHES "^P:[0-9]+$")
        set(_flag "-${threads}")
    else()
        set(_flag "-t:${threads}")
    endif()
    file(REMOVE "${_stem}.tif")
    message("render ${_stem} (${tag}): orender ${_flag}")
    execute_process(COMMAND "${ORENDER}" ${_flag} "${SCENE}" RESULT_VARIABLE _rc OUTPUT_VARIABLE _out ERROR_VARIABLE _err)
    if(NOT _rc EQUAL 0)
        message(FATAL_ERROR "orender failed (${_rc}) on ${SCENE} with ${_flag}\n${_out}${_err}")
    endif()
    if(NOT EXISTS "${_stem}.tif")
        message(FATAL_ERROR "orender wrote no ${_stem}.tif for ${SCENE} with ${_flag}\n${_out}${_err}")
    endif()
    file(RENAME "${_stem}.tif" "${_stem}.${tag}.tif")
    set(${out_var} "${CMAKE_CURRENT_BINARY_DIR}/${_stem}.${tag}.tif" PARENT_SCOPE)
endfunction()

render_one("${THREADS_A}" a _imga)
render_one("${THREADS_B}" b _imgb)

execute_process(COMMAND "${STATS}" "${_imga}" "${MIN_LIT}" "${MIN_LEVELS}" RESULT_VARIABLE _lit OUTPUT_VARIABLE _litout)
message("${_litout}")
if(NOT _lit EQUAL 0)
    message(FATAL_ERROR "the image of ${THREADS_A} is not lit: the comparison below would prove nothing")
endif()

execute_process(COMMAND ${CMAKE_COMMAND} -E compare_files "${_imga}" "${_imgb}" RESULT_VARIABLE _same)
if(NOT _same EQUAL 0)
    message(FATAL_ERROR "${_stem}: the images of ${THREADS_A} and ${THREADS_B} differ")
endif()
message("${_stem}: ${THREADS_A} and ${THREADS_B} are byte for byte identical")
