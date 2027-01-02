# GitHub #541: gather() takes its sample count from the first active point, not from element 0 of its operand. Inside a branch that point 0 does not
# enter (`u > 0.2` on a patch whose first corner has u = 0) element 0 of the count's varying temporary is never written, so the gather ran 0 passes.
# Every case renders a 4 x 4 bilinear patch as .rslo and as .slo on reyes, raytrace (camerahits "cells", the default) and raytrace (camerahits "hits")
# and reads one pixel back against counts worked out by hand (Ci = (misses, hits, 0) of gcount541.sl: `samples` passes, all misses with no sheet, all
# hits with a sheet at z = 3 behind the patch).
#  * GatherCount541_<case>_<hider>_<format>   the pixel probes.
# The test shader lives in tests/gather_count541, never in shaders/ or tests/shaders/probes/, so the 138-shader checks do not move.

set(GATHERCOUNT541_DIR ${CMAKE_BINARY_DIR}/tests/gather_count541)
file(MAKE_DIRECTORY ${GATHERCOUNT541_DIR}/rslo ${GATHERCOUNT541_DIR}/slo ${GATHERCOUNT541_DIR}/scenes)

set(_gathercount541_formats rslo)
if(OPENRENDER_HAVE_LLVM)
    list(APPEND _gathercount541_formats slo)
endif()

set(_gathercount541_outputs "")
foreach(_fmt ${_gathercount541_formats})
    set(_jit "")
    if("${_fmt}" STREQUAL "slo")
        set(_jit -DJIT=ON)
    endif()
    set(_sl ${CMAKE_CURRENT_SOURCE_DIR}/shaders/gcount541.sl)
    add_custom_command(
        OUTPUT ${GATHERCOUNT541_DIR}/${_fmt}/gcount541.${_fmt}
        COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${_sl} -DOUT=${GATHERCOUNT541_DIR}/${_fmt}/gcount541.${_fmt}
                -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes ${_jit} -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
        DEPENDS ${_sl} oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
        WORKING_DIRECTORY ${GATHERCOUNT541_DIR}/${_fmt}
        COMMENT ""
        VERBATIM)
    list(APPEND _gathercount541_outputs ${GATHERCOUNT541_DIR}/${_fmt}/gcount541.${_fmt})
endforeach()
add_custom_target(gathercount541_shaders ALL DEPENDS ${_gathercount541_outputs})
add_dependencies(gathercount541_shaders openrender_shaders)

# case: name | parameters (RIB text) | sheet | pixel x | pixel y | r | g | b
set(_gathercount541_cases
    "uniform_miss|\"float samples\" [3]|0|3|1|3|0|0"
    "uniform_hit|\"float samples\" [3]|1|3|1|0|3|0"
    "uniform_two|\"float samples\" [2]|0|3|2|2|0|0"
    "computed_miss|\"float variant\" [1]|0|3|1|3|0|0"
    "computed_hit|\"float variant\" [1]|1|3|1|0|3|0"
    "control_every_point|\"float thresh\" [-1]|0|0|1|3|0|0"
    "outside_branch|\"float thresh\" [-1] \"float variant\" [1]|0|3|2|3|0|0")

foreach(_h raytrace raytracehits reyes)
    set(_hider ${_h})
    set(_hits_rib "")
    if(_h STREQUAL "raytracehits")
        set(_hider raytrace)
        set(_hits_rib "Option \"shadingrate\" \"string camerahits\" [\"hits\"]\n")
    endif()
    foreach(_f ${_gathercount541_formats})
        foreach(_c ${_gathercount541_cases})
            string(REPLACE "|" ";" _p "${_c}")
            list(GET _p 0 _name)
            list(GET _p 1 _params)
            list(GET _p 2 _sheet)
            list(GET _p 3 _x)
            list(GET _p 4 _y)
            list(GET _p 5 _r)
            list(GET _p 6 _g)
            list(GET _p 7 _b)
            set(_scene ${_name}_${_h}_${_f})
            set(_sheet_rib "")
            if(_sheet)
                set(_sheet_rib "  AttributeBegin
    Attribute \"visibility\" \"int diffuse\" [1] \"int specular\" [1]
    Color 0.25 0.25 0.25
    Surface \"constant\"
    Polygon \"P\" [-30 -30 3  30 -30 3  30 30 3  -30 30 3]
  AttributeEnd")
            endif()
            file(WRITE ${GATHERCOUNT541_DIR}/scenes/${_scene}.rib
"##RenderMan RIB-Structure 1.0
# GitHub #541, written by tests/gather_count541/CMakeLists.txt (do not edit).
version 3.03
Hider \"${_hider}\" \"jitter\" [0]
PixelSamples 1 1
PixelFilter \"box\" 1 1
Option \"shaderformat\" \"default\" [\"${_f}\"]
${_hits_rib}Option \"limits\" \"numthreads\" [1]
Quantize \"rgba\" 0 0 0 0
Display \"${_scene}.tif\" \"file\" \"rgba\"
Format 4 4 1
Projection \"orthographic\"
Clipping 0.1 100
Translate 0 0 5
WorldBegin
  AttributeBegin
    Surface \"gcount541\" ${_params}
    Patch \"bilinear\" \"P\" [-1 -1 0  1 -1 0  -1 1 0  1 1 0]
  AttributeEnd
${_sheet_rib}
WorldEnd
")
            set(_scratch ${GATHERCOUNT541_DIR}/scratch/${_scene})
            file(MAKE_DIRECTORY ${_scratch})
            add_test(NAME GatherCount541_${_name}_${_h}_${_f}
                COMMAND test_pixel_probe $<TARGET_FILE:orender> ${GATHERCOUNT541_DIR}/scenes/${_scene}.rib ${_scene}.tif ${_x} ${_y} 0.0001 ${_r} ${_g} ${_b}
                WORKING_DIRECTORY ${_scratch})
            set_tests_properties(GatherCount541_${_name}_${_h}_${_f} PROPERTIES TIMEOUT 120 LABELS "gather_count541;shading_parity" DEPENDS orender
                ENVIRONMENT "SHADERS=${GATHERCOUNT541_DIR}/${_f}:${OPENRENDER_TEST_SHADERPATH};ORENDERHOME=${CMAKE_BINARY_DIR}/tests/visual/_home;DISPLAYS=$<TARGET_FILE_DIR:file>:$<TARGET_FILE_DIR:rgbe>:$<TARGET_FILE_DIR:framebuffer>;GEOMETRIES=${CMAKE_SOURCE_DIR}/geometry")
        endforeach()
    endforeach()
endforeach()
