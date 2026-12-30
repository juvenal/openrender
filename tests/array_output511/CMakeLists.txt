# GitHub #511: an array element as the output of a gather() ("surface:Ci", "ray:direction", "ray:length"), rendered as .rslo and as .slo on the raytrace and the
# reyes hider and read back at one pixel against values worked out by hand. The element is copied into a register before each pass, the gather writes
# the register and it is stored back into the element at the top of the hit block and of the else block (and after a gather that has no else block), with
# the index evaluated once, when the statement begins. The sources are .sl compiled under `auto` and stay RSL 1 (language "1.0").
#  * ArrayOutput511_<case>_<hider>_<format>   the pixel probes (the *_ctl cases are the same gathers with a plain variable and pass on every tree);
#  * ArrayOutput511_Equal                      the sources give at `-std=auto` the object `-std=rsl2` gives, and say "1.0".
# The test shaders live in tests/array_output511, never in shaders/ or tests/shaders/probes/, so the 138-shader checks do not move.

set(ARRAYOUT511_DIR ${CMAKE_BINARY_DIR}/tests/array_output511)
file(MAKE_DIRECTORY ${ARRAYOUT511_DIR}/rslo ${ARRAYOUT511_DIR}/slo ${ARRAYOUT511_DIR}/scenes)

set(_arrayout511_sl gel511_ci gel511_ci_ctl gel511_varying gel511_pair gel511_vindex gel511_index_moves gel511_ray gel511_ray_ctl)
set(_arrayout511_formats rslo)
if(OPENRENDER_HAVE_LLVM)
    list(APPEND _arrayout511_formats slo)
endif()

set(_arrayout511_outputs "")
foreach(_fmt ${_arrayout511_formats})
    set(_jit "")
    if("${_fmt}" STREQUAL "slo")
        set(_jit -DJIT=ON)
    endif()
    foreach(_n ${_arrayout511_sl})
        set(_sl ${CMAKE_CURRENT_SOURCE_DIR}/shaders/${_n}.sl)
        add_custom_command(
            OUTPUT ${ARRAYOUT511_DIR}/${_fmt}/${_n}.${_fmt}
            COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${_sl} -DOUT=${ARRAYOUT511_DIR}/${_fmt}/${_n}.${_fmt}
                    -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes ${_jit} -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
            DEPENDS ${_sl} oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
            WORKING_DIRECTORY ${ARRAYOUT511_DIR}/${_fmt}
            COMMENT ""
            VERBATIM)
        list(APPEND _arrayout511_outputs ${ARRAYOUT511_DIR}/${_fmt}/${_n}.${_fmt})
    endforeach()
endforeach()
add_custom_target(arrayoutput511_shaders ALL DEPENDS ${_arrayout511_outputs})
add_dependencies(arrayoutput511_shaders openrender_shaders sloinfo)

# case: name | shader | parameters (RIB text) | sheet (a constant 0.25 surface at the rays' end) | x | y | r | g | b
set(_arrayout511_cases
    "ci_hit|gel511_ci||1|1|1|4|0|0.25"
    "ci_miss|gel511_ci||0|1|1|0|4|7"
    "ci_one|gel511_ci|\"float samples\" [1]|1|1|1|1|0|0.25"
    "ci_zero|gel511_ci|\"float samples\" [0]|1|1|1|0|0|7"
    "cictl_hit|gel511_ci_ctl||1|1|1|4|0|0.25"
    "cictl_miss|gel511_ci_ctl||0|1|1|0|4|7"
    "cictl_zero|gel511_ci_ctl|\"float samples\" [0]|1|1|1|0|0|7"
    "varying_hit|gel511_varying||1|1|1|4|0|0.25"
    "varying_miss|gel511_varying||0|1|1|0|4|7"
    "pair_hit|gel511_pair||1|1|1|0|4|0"
    "pair_miss|gel511_pair||0|1|1|0|0|4"
    "vindex_left|gel511_vindex||1|0|1|0.25|7|4"
    "vindex_right|gel511_vindex||1|3|1|7|0.25|4"
    "vindex_miss|gel511_vindex||0|3|1|7|7|0"
    "indexmoves|gel511_index_moves||1|1|1|0.25|7|4"
    "ray_hit|gel511_ray||1|1|1|0|0|1"
    "ray_miss|gel511_ray||0|1|1|0|0|1"
    "ray_noelse_hit|gel511_ray|\"float variant\" [1]|1|1|1|0|0|1"
    "ray_noelse_miss|gel511_ray|\"float variant\" [1]|0|1|1|0|0|1"
    "ray_pattern|gel511_ray|\"float variant\" [2]|1|1|1|4|4|0"
    "raytl_hit|gel511_ray_ctl||1|1|1|0|0|1"
    "raytl_miss|gel511_ray_ctl||0|1|1|0|0|1"
    "raytl_noelse_hit|gel511_ray_ctl|\"float variant\" [1]|1|1|1|0|0|1"
    "raytl_noelse_miss|gel511_ray_ctl|\"float variant\" [1]|0|1|1|0|0|1"
    "raytl_pattern|gel511_ray_ctl|\"float variant\" [2]|1|1|1|4|4|0")

foreach(_h raytrace reyes)
    foreach(_f ${_arrayout511_formats})
        foreach(_c ${_arrayout511_cases})
            string(REPLACE "|" ";" _p "${_c}")
            list(GET _p 0 _name)
            list(GET _p 1 _shader)
            list(GET _p 2 _params)
            list(GET _p 3 _sheet)
            list(GET _p 4 _x)
            list(GET _p 5 _y)
            list(GET _p 6 _r)
            list(GET _p 7 _g)
            list(GET _p 8 _b)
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
            file(WRITE ${ARRAYOUT511_DIR}/scenes/${_scene}.rib
"##RenderMan RIB-Structure 1.0
# GitHub #511, written by tests/array_output511/CMakeLists.txt (do not edit).
version 3.03
Hider \"${_h}\" \"jitter\" [0]
PixelSamples 1 1
PixelFilter \"box\" 1 1
Option \"shaderformat\" \"default\" [\"${_f}\"]
Option \"limits\" \"numthreads\" [1]
Quantize \"rgba\" 0 0 0 0
Display \"${_scene}.tif\" \"file\" \"rgba\"
Format 4 4 1
Projection \"orthographic\"
Clipping 0.1 100
Translate 0 0 5
WorldBegin
  AttributeBegin
    Surface \"${_shader}\" ${_params}
    Disk 0 30 360
  AttributeEnd
${_sheet_rib}
WorldEnd
")
            set(_scratch ${ARRAYOUT511_DIR}/scratch/${_scene})
            file(MAKE_DIRECTORY ${_scratch})
            add_test(NAME ArrayOutput511_${_name}_${_h}_${_f}
                COMMAND test_pixel_probe $<TARGET_FILE:orender> ${ARRAYOUT511_DIR}/scenes/${_scene}.rib ${_scene}.tif ${_x} ${_y} 0.000001 ${_r} ${_g} ${_b}
                WORKING_DIRECTORY ${_scratch})
            set_tests_properties(ArrayOutput511_${_name}_${_h}_${_f} PROPERTIES TIMEOUT 120 LABELS "arrays511;shading_parity" DEPENDS orender
                ENVIRONMENT "SHADERS=${ARRAYOUT511_DIR}/${_f}:${OPENRENDER_TEST_SHADERPATH};ORENDERHOME=${CMAKE_BINARY_DIR}/tests/visual/_home;DISPLAYS=$<TARGET_FILE_DIR:file>:$<TARGET_FILE_DIR:rgbe>:$<TARGET_FILE_DIR:framebuffer>;GEOMETRIES=${CMAKE_SOURCE_DIR}/geometry")
        endforeach()
    endforeach()
endforeach()

# ArrayOutput511_Equal: the sources that stay RSL 1 compile at `auto` into the object `-std=rsl2` gives, in both formats, and warn as stated (name:warnings: one for each uniform array or plain variable a gather header makes varying, once per variable).
set(_arrayout511_equal gel511_ci:0 gel511_ci_ctl:0 gel511_varying:0 gel511_pair:0 gel511_vindex:0 gel511_index_moves:0 gel511_ray:0 gel511_ray_ctl:0 gel511_nested:0 gel511_uniform:3
    gel511_twice:2)
string(REPLACE ";" "|" _arrayout511_equal_arg "${_arrayout511_equal}")
add_test(NAME ArrayOutput511_Equal
    COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSLOINFO=$<TARGET_FILE:sloinfo> -DSOURCES=${CMAKE_CURRENT_SOURCE_DIR}/shaders
        -DINCLUDES=${CMAKE_SOURCE_DIR}/shaders/includes -DWORK=${ARRAYOUT511_DIR}/equal -DHAVE_JIT=$<BOOL:${OPENRENDER_HAVE_LLVM}>
        "-DNAMES=${_arrayout511_equal_arg}" -P ${CMAKE_CURRENT_SOURCE_DIR}/check_equal.cmake)
set_tests_properties(ArrayOutput511_Equal PROPERTIES TIMEOUT 120 LABELS "arrays511;shading_parity")

# ArrayOutput511_WholeRefused: a whole array as a gather() output is an error at every level, in both formats (the source is .sl2: Compiler_NoNewShadowWarnings
# compiles every .sl under tests/).
add_test(NAME ArrayOutput511_WholeRefused
    COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/refused/gel511_whole.sl2
        -DINCLUDES=${CMAKE_SOURCE_DIR}/shaders/includes -DWORK=${ARRAYOUT511_DIR}/refused -DHAVE_JIT=$<BOOL:${OPENRENDER_HAVE_LLVM}> -DLINE=7
        -P ${CMAKE_CURRENT_SOURCE_DIR}/check_refused.cmake)
set_tests_properties(ArrayOutput511_WholeRefused PROPERTIES TIMEOUT 120 LABELS "arrays511;shading_parity")
