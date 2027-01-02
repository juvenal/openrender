# GitHub #562: the colour space names of RISpec 3.2 section 11 ("XYZ" as well as "xyz", "YIQ", and xyY spelt either way) name their spaces. They used to be
# unknown names: the renderer registered only the lower-case spellings, libRSLShade spelt "xyY" where the renderer registered "xyy", and an unresolved name
# converted as rgb (and, in the interpreter, through an uninitialised colour space).
#  * ColorSpace562_<space>_<format>  ctransform(<space>, color(0.5, 0.25, 0.125)) of a generated shader, read back against the values worked out by hand
#                                    from src/common/colorSpace.cpp's matrices (.rslo and .slo).
#  * ColorSpace562_unknown_name_<fmt> an unknown name converts as rgb (it used to read an unset colour space in the interpreter); its warning
#                                    ("Unknown coordinate system") is pinned by the shading_contract tests.
# The generated shaders live in the build tree, never in shaders/ or tests/shaders/probes/, so the 138-shader checks do not move.

set(COLORSPACE562_DIR ${CMAKE_BINARY_DIR}/tests/colorspace562)
file(MAKE_DIRECTORY ${COLORSPACE562_DIR}/rslo ${COLORSPACE562_DIR}/slo ${COLORSPACE562_DIR}/scenes)

set(_colorspace562_formats rslo)
if(OPENRENDER_HAVE_LLVM)
    list(APPEND _colorspace562_formats slo)
endif()

# case: test name | space | r | g | b   (of ctransform(space, color(0.5, 0.25, 0.125)); xyY's third channel is not probed: it is Z, not Y: convertColorTo writes Z into the third channel of xyY, a separate defect)
set(_colorspace562_cases
    "rgb_control|rgb|0.5|0.25|0.125|1"
    "unknown_name|nosuchspace|0.5|0.25|0.125|1"
    "upper_XYZ|XYZ|0.3181744|0.2941466|0.1582436|1"
    "lower_xyz|xyz|0.3181744|0.2941466|0.1582436|1"
    "upper_YIQ|YIQ|0.3105|0.189125|0.014125|1"
    "lower_yiq|yiq|0.3105|0.189125|0.014125|1"
    "mixed_xyY|xyY|0.4129107|0.3817287|0|0"
    "lower_xyy|xyy|0.4129107|0.3817287|0|0")

# One shader per space with the name as a literal: a .slo ctransform() with a string parameter as its space is GitHub #332. The file names differ by
# more than case (macOS is case-insensitive).
set(_colorspace562_outputs "")
foreach(_c ${_colorspace562_cases})
    string(REPLACE "|" ";" _p "${_c}")
    list(GET _p 0 _name)
    list(GET _p 1 _space)
    list(GET _p 5 _third)
    set(_sl ${COLORSPACE562_DIR}/cs562_${_name}.sl)
    file(WRITE ${_sl}
"/* GitHub #562, written by tests/colorspace562/CMakeLists.txt (do not edit): ctransform() of a fixed colour into \"${_space}\". */
surface
cs562_${_name} () {
    color c = ctransform(\"${_space}\", color(0.5, 0.25, 0.125));
    Ci = color(comp(c, 0), comp(c, 1), ${_third} * comp(c, 2));
    Oi = 1;
}
")
    foreach(_fmt ${_colorspace562_formats})
        set(_jit "")
        if("${_fmt}" STREQUAL "slo")
            set(_jit -DJIT=ON)
        endif()
        add_custom_command(
            OUTPUT ${COLORSPACE562_DIR}/${_fmt}/cs562_${_name}.${_fmt}
            COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${_sl} -DOUT=${COLORSPACE562_DIR}/${_fmt}/cs562_${_name}.${_fmt}
                    -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes ${_jit} -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
            DEPENDS ${_sl} oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
            WORKING_DIRECTORY ${COLORSPACE562_DIR}/${_fmt}
            COMMENT ""
            VERBATIM)
        list(APPEND _colorspace562_outputs ${COLORSPACE562_DIR}/${_fmt}/cs562_${_name}.${_fmt})
    endforeach()
endforeach()
add_custom_target(colorspace562_shaders ALL DEPENDS ${_colorspace562_outputs})
add_dependencies(colorspace562_shaders openrender_shaders)

# the scene text for one space and format
function(colorspace562_scene _scene _name _fmt)
    file(WRITE ${COLORSPACE562_DIR}/scenes/${_scene}.rib
"##RenderMan RIB-Structure 1.0
# GitHub #562, written by tests/colorspace562/CMakeLists.txt (do not edit).
version 3.03
PixelSamples 1 1
PixelFilter \"box\" 1 1
Option \"shaderformat\" \"default\" [\"${_fmt}\"]
Option \"limits\" \"numthreads\" [1]
Quantize \"rgba\" 0 0 0 0
Display \"${_scene}.tif\" \"file\" \"rgba\"
Format 4 4 1
Projection \"orthographic\"
Clipping 0.1 100
Translate 0 0 5
WorldBegin
  Surface \"cs562_${_name}\"
  Patch \"bilinear\" \"P\" [-1 -1 0  1 -1 0  -1 1 0  1 1 0]
WorldEnd
")
endfunction()

set(_cs562_env "SHADERS=${COLORSPACE562_DIR}/@FMT@:${OPENRENDER_TEST_SHADERPATH};ORENDERHOME=${CMAKE_BINARY_DIR}/tests/visual/_home;DISPLAYS=$<TARGET_FILE_DIR:file>:$<TARGET_FILE_DIR:rgbe>:$<TARGET_FILE_DIR:framebuffer>;GEOMETRIES=${CMAKE_SOURCE_DIR}/geometry")

foreach(_f ${_colorspace562_formats})
    string(REPLACE "@FMT@" "${_f}" _env "${_cs562_env}")
    foreach(_c ${_colorspace562_cases})
        string(REPLACE "|" ";" _p "${_c}")
        list(GET _p 0 _name)
        list(GET _p 1 _space)
        list(GET _p 2 _r)
        list(GET _p 3 _g)
        list(GET _p 4 _b)
        set(_scene ${_name}_${_f})
        colorspace562_scene(${_scene} ${_name} ${_f})
        set(_scratch ${COLORSPACE562_DIR}/scratch/${_scene})
        file(MAKE_DIRECTORY ${_scratch})
        add_test(NAME ColorSpace562_${_name}_${_f}
            COMMAND test_pixel_probe $<TARGET_FILE:orender> ${COLORSPACE562_DIR}/scenes/${_scene}.rib ${_scene}.tif 2 2 0.0001 ${_r} ${_g} ${_b}
            WORKING_DIRECTORY ${_scratch})
        set_tests_properties(ColorSpace562_${_name}_${_f} PROPERTIES TIMEOUT 120 LABELS "colorspace562;shading_parity" DEPENDS orender ENVIRONMENT "${_env}")
    endforeach()
endforeach()
