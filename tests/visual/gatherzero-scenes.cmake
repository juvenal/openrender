# GitHub #257: gather() with a sample count of 0 or less ran one pass (and divided by zero for the ray time). The count is the
# number of passes: 0, a negative count and a fraction below 1 run neither the hit block nor the else block, trace no ray and
# leave the output variables alone. Included from CMakeLists.txt after zerodir-scenes.cmake. The probe shader is test-only
# (compiled into the build tree for both formats, found through a SHADERS path that lists its directory first) and the scenes
# are written into the build tree.
#
#   GatherZero257_<case>_<hider>_<fmt>   an 8 x 8 orthographic frame, pixel (4,4), float RGB = (hits, misses, c.r): see the probe.
#       zero, negative, fractional (0.5), zero-nosheet, zero-motion (MotionBegin)   0 0 7   (1 0 0.25, 1 0 0.25, 1 0 0.25, 0 1 7, 1 0 0.25 on the starting tree)
#       control-hit (4 samples, an occluder sheet)  4 0 0.25     control-miss (4 samples, none)  0 4 7     control-one (1 sample)  1 0 0.25

set(GZ257_DIR ${CMAKE_CURRENT_BINARY_DIR}/gatherzero257)
file(MAKE_DIRECTORY ${GZ257_DIR})
set(_g_formats rslo)
if(OPENRENDER_HAVE_LLVM)
    list(APPEND _g_formats slo)
endif()
set(_g_outputs "")
set(_g_sl ${CMAKE_CURRENT_SOURCE_DIR}/shaders/gatherzero257_probe.sl)
foreach(_g_fmt ${_g_formats})
    set(_g_jit "")
    if(_g_fmt STREQUAL "slo")
        set(_g_jit -DJIT=ON)
    endif()
    add_custom_command(
        OUTPUT ${GZ257_DIR}/gatherzero257_probe.${_g_fmt}
        COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${_g_sl} -DOUT=${GZ257_DIR}/gatherzero257_probe.${_g_fmt}
                -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes ${_g_jit}
                -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
        DEPENDS ${_g_sl} oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
        WORKING_DIRECTORY ${GZ257_DIR}
        COMMENT ""
        VERBATIM)
    list(APPEND _g_outputs ${GZ257_DIR}/gatherzero257_probe.${_g_fmt})
endforeach()
add_custom_target(gatherzero257_shaders ALL DEPENDS ${_g_outputs})
add_dependencies(gatherzero257_shaders openrender_shaders)

set(_g_env "${VISUAL_ENV}")
list(TRANSFORM _g_env REPLACE "^SHADERS=(.*)$" "SHADERS=${GZ257_DIR}:\\1")

# case: name | samples | sheet | motion | hits | misses | c
set(_g_cases
    "zero|0|1|0|0|0|7"
    "negative|-3|1|0|0|0|7"
    "fractional|0.5|1|0|0|0|7"
    "zero-nosheet|0|0|0|0|0|7"
    "zero-motion|0|1|1|0|0|7"
    "control-hit|4|1|0|4|0|0.25"
    "control-miss|4|0|0|0|4|7"
    "control-one|1|1|0|1|0|0.25")

foreach(_h raytrace reyes)
    foreach(_f ${_g_formats})
        foreach(_c ${_g_cases})
            string(REPLACE "|" ";" _p "${_c}")
            list(GET _p 0 _name)
            list(GET _p 1 _samples)
            list(GET _p 2 _sheet)
            list(GET _p 3 _motion)
            list(GET _p 4 _hits)
            list(GET _p 5 _misses)
            list(GET _p 6 _cval)
            set(_scene ${_name}_${_h}_${_f})
            set(_shutter "")
            set(_move "")
            if(_motion)
                set(_shutter "Shutter 0 1")
                set(_move "MotionBegin [0 1]
      Translate 0 0 0
      Translate 0.5 0 0
    MotionEnd")
            endif()
            set(_sheet_rib "")
            if(_sheet)
                set(_sheet_rib "  AttributeBegin
    Attribute \"visibility\" \"int diffuse\" [1] \"int specular\" [1]
    Color 0.25 0.25 0.25
    Surface \"constant\"
    Polygon \"P\" [-30 -30 3  30 -30 3  30 30 3  -30 30 3]
  AttributeEnd")
            endif()
            file(WRITE ${GZ257_DIR}/${_scene}.rib
"##RenderMan RIB-Structure 1.0
# GitHub #257, written by gatherzero-scenes.cmake.
version 3.03
Hider \"${_h}\" \"jitter\" [0]
PixelSamples 1 1
PixelFilter \"box\" 1 1
Option \"shaderformat\" \"default\" [\"${_f}\"]
Option \"limits\" \"numthreads\" [1]
Quantize \"rgba\" 0 0 0 0
Display \"${_scene}.tif\" \"file\" \"rgba\"
Format 8 8 1
Projection \"orthographic\"
Clipping 0.1 100
Translate 0 0 5
${_shutter}
WorldBegin
  AttributeBegin
    Surface \"gatherzero257_probe\" \"float samples\" [${_samples}]
    ${_move}
    Disk 0 30 360
  AttributeEnd
${_sheet_rib}
WorldEnd
")
            set(_scratch ${CMAKE_BINARY_DIR}/tests/visual/gatherzero257/${_scene})
            file(MAKE_DIRECTORY ${_scratch})
            add_test(NAME GatherZero257_${_name}_${_h}_${_f}
                COMMAND test_pixel_probe $<TARGET_FILE:orender> ${GZ257_DIR}/${_scene}.rib ${_scene}.tif 4 4 0.000001 ${_hits} ${_misses} ${_cval}
                WORKING_DIRECTORY ${_scratch})
            set_tests_properties(GatherZero257_${_name}_${_h}_${_f} PROPERTIES TIMEOUT 120
                LABELS "visual;regression;shading_parity;gatherzero257" ENVIRONMENT "${_g_env}" DEPENDS orender)
            if(_f STREQUAL "slo" AND NOT OPENRENDER_HAVE_LLVM)
                set_tests_properties(GatherZero257_${_name}_${_h}_${_f} PROPERTIES DISABLED TRUE)
            endif()
        endforeach()
    endforeach()
endforeach()
