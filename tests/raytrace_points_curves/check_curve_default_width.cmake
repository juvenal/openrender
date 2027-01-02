# GitHub #258: a Curves primitive with neither "width" nor "constantwidth" has the width 1 (RISpec 3.2, RiCurves), so it must render
# (it used to crash) and give exactly the image of the same scene with "constantwidth" [1].
# Arguments: -DORENDER=<orender> -DWORK=<directory> -DHIDER=<reyes|zbuffer|raytrace> -DSHAPE=<linear|cubic>
file(MAKE_DIRECTORY ${WORK})

if(SHAPE STREQUAL "linear")
    set(basis "")
    set(curves "Curves \"linear\" [2 3] \"nonperiodic\" \"P\" [-1 0 0  1 0 0  -1 -0.5 0  0 -0.8 0  1 -0.5 0]")
else()
    set(basis "Basis \"bezier\" 3 \"bezier\" 3\n")
    set(curves "Curves \"cubic\" [4] \"nonperiodic\" \"P\" [-1 0 0  -0.5 0.8 0  0.5 -0.8 0  1 0 0]")
endif()

foreach(variant nowidth constantwidth)
    if(variant STREQUAL "constantwidth")
        set(extra " \"constantwidth\" [1]")
    else()
        set(extra "")
    endif()
    file(WRITE ${WORK}/${variant}.rib
"Format 64 64 1
Hider \"${HIDER}\"
PixelSamples 1 1
Display \"${variant}.tif\" \"file\" \"rgb\"
Projection \"perspective\" \"fov\" 40
Translate 0 0 5
WorldBegin
Surface \"constant\"
${basis}${curves}${extra}
WorldEnd
")
    execute_process(COMMAND ${ORENDER} ${variant}.rib
        WORKING_DIRECTORY ${WORK} RESULT_VARIABLE rc OUTPUT_VARIABLE out ERROR_VARIABLE err)
    if(NOT rc EQUAL 0)
        message(FATAL_ERROR "orender ${variant} (${HIDER}, ${SHAPE}) exited with ${rc}\n${out}\n${err}")
    endif()
    if(NOT EXISTS ${WORK}/${variant}.tif)
        message(FATAL_ERROR "orender ${variant} (${HIDER}, ${SHAPE}) wrote no image")
    endif()
endforeach()

execute_process(COMMAND ${CMAKE_COMMAND} -E compare_files ${WORK}/nowidth.tif ${WORK}/constantwidth.tif RESULT_VARIABLE same)
if(NOT same EQUAL 0)
    message(FATAL_ERROR "${HIDER} ${SHAPE}: the image with no width differs from the one with \"constantwidth\" [1]")
endif()
# The image must show the curve: it differs from the same scene with no curve
file(WRITE ${WORK}/nocurve.rib
"Format 64 64 1
Hider \"${HIDER}\"
PixelSamples 1 1
Display \"nocurve.tif\" \"file\" \"rgb\"
Projection \"perspective\" \"fov\" 40
Translate 0 0 5
WorldBegin
Surface \"constant\"
WorldEnd
")
execute_process(COMMAND ${ORENDER} nocurve.rib WORKING_DIRECTORY ${WORK} RESULT_VARIABLE rc)
if(NOT rc EQUAL 0)
    message(FATAL_ERROR "orender nocurve (${HIDER}) exited with ${rc}")
endif()
execute_process(COMMAND ${CMAKE_COMMAND} -E compare_files ${WORK}/nowidth.tif ${WORK}/nocurve.tif RESULT_VARIABLE empty)
if(empty EQUAL 0)
    message(FATAL_ERROR "${HIDER} ${SHAPE}: the image shows no curve")
endif()
