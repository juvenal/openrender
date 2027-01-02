# GitHub #261: an output parameter of a shader that has the name and type of a declared display channel ("DisplayChannel" or an inline declaration of a
# Display) is the channel's storage, in both formats: the .slo loader used to keep it in the shader's private locals, so its AOV image stayed black.
# The pixel read back is a value written (or the default left) by the shader, rendered as .rslo and as .slo on the raytrace and the reyes hider.
# The zbuffer hider cannot write display channels and is not a subject.
#  * AovOutput261_<case>_<hider>_<format>
# The test shaders live in tests/aov_output261, never in shaders/ or tests/shaders/probes/, so the 138-shader checks do not move.

set(AOV261_DIR ${CMAKE_BINARY_DIR}/tests/aov_output261)
file(MAKE_DIRECTORY ${AOV261_DIR}/rslo ${AOV261_DIR}/slo ${AOV261_DIR}/scenes)

set(_aov261_sl aov261_color aov261_default aov261_float)
set(_aov261_formats rslo)
if(OPENRENDER_HAVE_LLVM)
    list(APPEND _aov261_formats slo)
endif()

set(_aov261_outputs "")
foreach(_fmt ${_aov261_formats})
    set(_jit "")
    if("${_fmt}" STREQUAL "slo")
        set(_jit -DJIT=ON)
    endif()
    foreach(_n ${_aov261_sl})
        set(_sl ${CMAKE_CURRENT_SOURCE_DIR}/shaders/${_n}.sl)
        add_custom_command(
            OUTPUT ${AOV261_DIR}/${_fmt}/${_n}.${_fmt}
            COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${_sl} -DOUT=${AOV261_DIR}/${_fmt}/${_n}.${_fmt}
                    -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes ${_jit} -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
            DEPENDS ${_sl} oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
            WORKING_DIRECTORY ${AOV261_DIR}/${_fmt}
            COMMENT ""
            VERBATIM)
        list(APPEND _aov261_outputs ${AOV261_DIR}/${_fmt}/${_n}.${_fmt})
    endforeach()
endforeach()
add_custom_target(aovoutput261_shaders ALL DEPENDS ${_aov261_outputs})
add_dependencies(aovoutput261_shaders openrender_shaders)

# case: name | shader | channel declaration | channel | r | g | b (a float channel has one value)
set(_aov261_cases
    "color|aov261_color|varying color aov261c|aov261c|0.25|0.5|0.75"
    "default|aov261_default|varying color aov261d|aov261d|0.125|0.25|0.5"
    "float|aov261_float|varying float aov261f|aov261f|0.375|-|-")

foreach(_h raytrace reyes)
    foreach(_f ${_aov261_formats})
        foreach(_c ${_aov261_cases})
            string(REPLACE "|" ";" _p "${_c}")
            list(GET _p 0 _name)
            list(GET _p 1 _shader)
            list(GET _p 2 _decl)
            list(GET _p 3 _chan)
            list(GET _p 4 _r)
            list(GET _p 5 _g)
            list(GET _p 6 _b)
            set(_values ${_r})
            if(NOT "${_g}" STREQUAL "-")
                list(APPEND _values ${_g} ${_b})
            endif()
            set(_scene ${_name}_${_h}_${_f})
            file(WRITE ${AOV261_DIR}/scenes/${_scene}.rib
"##RenderMan RIB-Structure 1.0
# GitHub #261, written by tests/aov_output261/CMakeLists.txt (do not edit).
version 3.03
Hider \"${_h}\" \"jitter\" [0]
PixelSamples 1 1
PixelFilter \"box\" 1 1
Option \"shaderformat\" \"default\" [\"${_f}\"]
Option \"limits\" \"numthreads\" [1]
Quantize \"rgba\" 0 0 0 0
DisplayChannel \"${_decl}\"
Display \"${_scene}.tif\" \"file\" \"${_chan}\"
Format 4 4 1
Projection \"orthographic\"
Clipping 0.1 100
Translate 0 0 5
WorldBegin
  AttributeBegin
    Color 0.5 0.5 0.5
    Surface \"${_shader}\"
    Disk 0 30 360
  AttributeEnd
WorldEnd
")
            set(_scratch ${AOV261_DIR}/scratch/${_scene})
            file(MAKE_DIRECTORY ${_scratch})
            add_test(NAME AovOutput261_${_name}_${_h}_${_f}
                COMMAND test_pixel_probe $<TARGET_FILE:orender> ${AOV261_DIR}/scenes/${_scene}.rib ${_scene}.tif 1 1 0.000001 ${_values}
                WORKING_DIRECTORY ${_scratch})
            set_tests_properties(AovOutput261_${_name}_${_h}_${_f} PROPERTIES TIMEOUT 120 LABELS "aov261;shading_parity" DEPENDS orender
                ENVIRONMENT "SHADERS=${AOV261_DIR}/${_f}:${OPENRENDER_TEST_SHADERPATH};ORENDERHOME=${CMAKE_BINARY_DIR}/tests/visual/_home;DISPLAYS=$<TARGET_FILE_DIR:file>:$<TARGET_FILE_DIR:rgbe>:$<TARGET_FILE_DIR:framebuffer>;GEOMETRIES=${CMAKE_SOURCE_DIR}/geometry")
        endforeach()
    endforeach()
endforeach()
