# GitHub #512: an array element in the parameter list of texture3d(), bake3d(), occlusion() and indirectdiffuse() at the RSL 1 level. A channel of texture3d() (and
# of occlusion() and indirectdiffuse()) is an output: the element is copied into a varying register, the builtin writes it and the register goes back into the
# element, with the index evaluated once; an element of a uniform array makes the array varying, with a warning. A channel value of bake3d() is an input: the
# element is loaded into a varying register. An option value that is an element (radius, radiusscale, interpolate, coordsystem) keeps the element's uniformity.
# The sources are .sl compiled under `auto` and stay RSL 1 (language "1.0").
#  * ArrayOutput512_<case>_<hider>_rslo   the pixel probes: a point cloud is baked in frame 1 and read back in frame 2 against values
#                                         worked out by hand; the *_ctl case is the same with plain variables and passes on every tree. Only .rslo: a .slo shader
#                                         ignores the parameter lists of texture3d() and bake3d() (GitHub #97), so no value is written by it;
#  * ArrayOutput512_gather_<hider>_<format>  #511's gel511_uniform shape run (both formats): the stores into a uniform array made varying by a gather() output;
#  * ArrayOutput512_Equal                  the sources give at `-std=auto` the object `-std=rsl2` gives, in both formats, say "1.0" and warn as stated;
#  * ArrayOutput512_WholeRefused           a whole array as a channel is still an error (GitHub #499).
# The test shaders live in tests/array_output512, never in shaders/ or tests/shaders/probes/, so the 138-shader checks do not move.

set(ARRAYOUT512_DIR ${CMAKE_BINARY_DIR}/tests/array_output512)
file(MAKE_DIRECTORY ${ARRAYOUT512_DIR}/rslo ${ARRAYOUT512_DIR}/slo ${ARRAYOUT512_DIR}/scenes ${ARRAYOUT512_DIR}/scratch)

set(_arrayout512_sl tex512_ctl tex512_elem tex512_pair tex512_vindex tex512_uniform tex512_uniform2 tex512_gather tex512_options)
set(_arrayout512_formats rslo)
if(OPENRENDER_HAVE_LLVM)
    list(APPEND _arrayout512_formats slo)
endif()

set(_arrayout512_outputs "")
foreach(_fmt ${_arrayout512_formats})
    set(_jit "")
    if("${_fmt}" STREQUAL "slo")
        set(_jit -DJIT=ON)
    endif()
    foreach(_n ${_arrayout512_sl})
        set(_sl ${CMAKE_CURRENT_SOURCE_DIR}/shaders/${_n}.sl)
        add_custom_command(
            OUTPUT ${ARRAYOUT512_DIR}/${_fmt}/${_n}.${_fmt}
            COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${_sl} -DOUT=${ARRAYOUT512_DIR}/${_fmt}/${_n}.${_fmt}
                    -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes ${_jit} -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
            DEPENDS ${_sl} oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
            WORKING_DIRECTORY ${ARRAYOUT512_DIR}/${_fmt}
            COMMENT ""
            VERBATIM)
        list(APPEND _arrayout512_outputs ${ARRAYOUT512_DIR}/${_fmt}/${_n}.${_fmt})
    endforeach()
endforeach()
add_custom_target(arrayoutput512_shaders ALL DEPENDS ${_arrayout512_outputs})
add_dependencies(arrayoutput512_shaders openrender_shaders sloinfo)

# arrayout512_probe(<case> <shader> <hider> <x> <y> <r> <g> <b>)   the image x axis runs against s: pixels (0, y) and (1, y) have s > 0.5, (2, y) and (3, y) have s < 0.5
function(arrayout512_probe CASE SHADER HIDER X Y R G B)
    set(_name ArrayOutput512_${CASE}_${HIDER}_rslo)
    set(NAME ${_name})
    set(HIDER_NAME ${HIDER})
    set(FORMAT rslo)
    set(SHADER_NAME ${SHADER})
    file(READ ${CMAKE_CURRENT_SOURCE_DIR}/scene.rib.in _rib)
    string(REPLACE "@NAME@" "${_name}" _rib "${_rib}")
    string(REPLACE "@HIDER@" "${HIDER}" _rib "${_rib}")
    string(REPLACE "@FORMAT@" "rslo" _rib "${_rib}")
    string(REPLACE "@SHADER@" "${SHADER}" _rib "${_rib}")
    file(WRITE ${ARRAYOUT512_DIR}/scenes/${_name}.rib "${_rib}")
    file(MAKE_DIRECTORY ${ARRAYOUT512_DIR}/scratch/${_name})
    add_test(NAME ${_name}
        COMMAND test_pixel_probe $<TARGET_FILE:orender> ${ARRAYOUT512_DIR}/scenes/${_name}.rib ${_name}.tif ${X} ${Y} 0.0001 ${R} ${G} ${B}
        WORKING_DIRECTORY ${ARRAYOUT512_DIR}/scratch/${_name})
    set_tests_properties(${_name} PROPERTIES TIMEOUT 120 LABELS "arrays512;shading_parity" DEPENDS orender
        ENVIRONMENT "SHADERS=${ARRAYOUT512_DIR}/rslo:${OPENRENDER_TEST_SHADERPATH};ORENDERHOME=${CMAKE_BINARY_DIR}/tests/visual/_home;DISPLAYS=$<TARGET_FILE_DIR:file>:$<TARGET_FILE_DIR:rgbe>:$<TARGET_FILE_DIR:framebuffer>;GEOMETRIES=${CMAKE_SOURCE_DIR}/geometry")
endfunction()

foreach(_h reyes raytrace)
    arrayout512_probe(ctl tex512_ctl ${_h} 1 1 0.25 1.0 0.25)
    arrayout512_probe(elem tex512_elem ${_h} 1 1 0.25 1.0 0.25)
    arrayout512_probe(elem_right tex512_elem ${_h} 3 3 0.25 1.0 0.25)
    arrayout512_probe(pair tex512_pair ${_h} 1 1 0.25 0.5 7.0)
    arrayout512_probe(uniform tex512_uniform ${_h} 1 1 0.25 1.0 0.0)
    arrayout512_probe(uniform_assign tex512_uniform2 ${_h} 1 1 0.25 1.0 0.0)
    arrayout512_probe(vindex_x0 tex512_vindex ${_h} 0 1 7.0 0.25 1.0)
    arrayout512_probe(vindex_x3 tex512_vindex ${_h} 3 1 0.25 7.0 1.0)
endforeach()

# ArrayOutput512_gather_<hider>_<format>: #511's gel511_uniform shape run (both hiders, both formats): the initialiser of a uniform array that a gather() output makes
# varying stores with a varying index; the rays miss, so Ci = (0, 4, 7)
foreach(_h reyes raytrace)
    foreach(_f ${_arrayout512_formats})
        set(_scene ArrayOutput512_gather_${_h}_${_f})
        file(WRITE ${ARRAYOUT512_DIR}/scenes/${_scene}.rib
"##RenderMan RIB-Structure 1.0
# GitHub #512, written by tests/array_output512/CMakeLists.txt (do not edit).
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
    Surface \"tex512_gather\"
    Disk 0 30 360
  AttributeEnd
WorldEnd
")
        file(MAKE_DIRECTORY ${ARRAYOUT512_DIR}/scratch/${_scene})
        add_test(NAME ${_scene}
            COMMAND test_pixel_probe $<TARGET_FILE:orender> ${ARRAYOUT512_DIR}/scenes/${_scene}.rib ${_scene}.tif 1 1 0.000001 0 4 7
            WORKING_DIRECTORY ${ARRAYOUT512_DIR}/scratch/${_scene})
        set_tests_properties(${_scene} PROPERTIES TIMEOUT 120 LABELS "arrays512;shading_parity" DEPENDS orender
            ENVIRONMENT "SHADERS=${ARRAYOUT512_DIR}/${_f}:${OPENRENDER_TEST_SHADERPATH};ORENDERHOME=${CMAKE_BINARY_DIR}/tests/visual/_home;DISPLAYS=$<TARGET_FILE_DIR:file>:$<TARGET_FILE_DIR:rgbe>:$<TARGET_FILE_DIR:framebuffer>;GEOMETRIES=${CMAKE_SOURCE_DIR}/geometry")
    endforeach()
endforeach()

# ArrayOutput512_Equal: the sources that stay RSL 1 compile at `auto` into the object `-std=rsl2` gives, in both formats, and warn as stated (name:warnings)
set(_arrayout512_equal tex512_ctl:0 tex512_elem:0 tex512_pair:0 tex512_vindex:0 tex512_uniform:1 tex512_uniform2:1 tex512_gather:1 tex512_options:0)
string(REPLACE ";" "|" _arrayout512_equal_arg "${_arrayout512_equal}")
add_test(NAME ArrayOutput512_Equal
    COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSLOINFO=$<TARGET_FILE:sloinfo> -DSOURCES=${CMAKE_CURRENT_SOURCE_DIR}/shaders
        -DINCLUDES=${CMAKE_SOURCE_DIR}/shaders/includes -DWORK=${ARRAYOUT512_DIR}/equal -DHAVE_JIT=$<BOOL:${OPENRENDER_HAVE_LLVM}>
        "-DNAMES=${_arrayout512_equal_arg}" -P ${CMAKE_CURRENT_SOURCE_DIR}/check_equal.cmake)
set_tests_properties(ArrayOutput512_Equal PROPERTIES TIMEOUT 120 LABELS "arrays512;shading_parity")

# ArrayOutput512_WholeRefused: a whole array as a texture3d() channel is an error at every level, in both formats (the source is .sl2: Compiler_NoNewShadowWarnings
# compiles every .sl under tests/).
add_test(NAME ArrayOutput512_WholeRefused
    COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSOURCE=${CMAKE_CURRENT_SOURCE_DIR}/refused/tex512_whole.sl2
        -DINCLUDES=${CMAKE_SOURCE_DIR}/shaders/includes -DWORK=${ARRAYOUT512_DIR}/refused -DHAVE_JIT=$<BOOL:${OPENRENDER_HAVE_LLVM}> -DLINE=5
        -P ${CMAKE_CURRENT_SOURCE_DIR}/check_refused.cmake)
set_tests_properties(ArrayOutput512_WholeRefused PROPERTIES TIMEOUT 120 LABELS "arrays512;shading_parity")
