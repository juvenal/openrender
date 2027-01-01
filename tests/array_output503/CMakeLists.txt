# GitHub #503: an array element as the output operand of a builtin (fresnel, setcomp, setxcomp, ..., option, attribute, rendererinfo, textureinfo and the
# message-passing group) at the RSL 1 level, rendered as .rslo and as .slo and read back at three pixels against values worked out by hand. The element is
# copied into a register, the builtin writes it and the register goes back into the element, with the index evaluated once. The sources are .sl compiled under
# `auto` and stay RSL 1 (language "1.0").
#  * ArrayOutput503_<shader>_<format>_<x><y>   the pixel probes;
#  * ArrayOutput503_Equal                       the probes and two compile-only sources give, at `-std=auto`, the object `-std=rsl2` gives, and say "1.0".
# The test shaders live in tests/array_output503, never in shaders/ or tests/shaders/probes/, so the 138-shader checks do not move.

set(ARRAYOUT503_DIR ${CMAKE_BINARY_DIR}/tests/array_output503)
set(ARRAYOUT503_SCRATCH ${ARRAYOUT503_DIR}/scratch)
file(MAKE_DIRECTORY ${ARRAYOUT503_DIR}/rslo ${ARRAYOUT503_DIR}/slo ${ARRAYOUT503_SCRATCH} ${ARRAYOUT503_DIR}/scenes)

set(_arrayout503_outputs "")
macro(arrayout503_compile FMT NAME)
    set(_sl ${CMAKE_CURRENT_SOURCE_DIR}/shaders/${NAME}.sl)
    set(_jit "")
    if("${FMT}" STREQUAL "slo")
        set(_jit -DJIT=ON)
    endif()
    add_custom_command(
        OUTPUT ${ARRAYOUT503_DIR}/${FMT}/${NAME}.${FMT}
        COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${_sl} -DOUT=${ARRAYOUT503_DIR}/${FMT}/${NAME}.${FMT}
                -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes ${_jit} -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
        DEPENDS ${_sl} oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
        WORKING_DIRECTORY ${ARRAYOUT503_DIR}/${FMT}
        COMMENT ""
        VERBATIM)
    list(APPEND _arrayout503_outputs ${ARRAYOUT503_DIR}/${FMT}/${NAME}.${FMT})
endmacro()

set(_arrayout503_formats rslo)
if(OPENRENDER_HAVE_LLVM)
    list(APPEND _arrayout503_formats slo)
endif()
set(_arrayout503_sl out503_fresnel out503_fresnel_rt out503_setcomp_c out503_setcomp_geo out503_setxyz out503_info out503_varying_index out503_uniform)
foreach(_fmt ${_arrayout503_formats})
    foreach(_n ${_arrayout503_sl})
        arrayout503_compile(${_fmt} ${_n})
    endforeach()
endforeach()
add_custom_target(arrayoutput503_shaders ALL DEPENDS ${_arrayout503_outputs})
add_dependencies(arrayoutput503_shaders openrender_shaders sloinfo)

# arrayout503_probe(<shader> <format> <x> <y> <values>...)
function(arrayout503_probe SHADER FMT X Y)
    set(_name ArrayOutput503_${SHADER}_${FMT}_${X}${Y})
    set(NAME ${_name})
    set(FORMAT ${FMT})
    configure_file(${CMAKE_CURRENT_SOURCE_DIR}/scene.rib.in ${ARRAYOUT503_DIR}/scenes/${_name}.rib @ONLY)
    add_test(NAME ${_name}
        COMMAND test_pixel_probe $<TARGET_FILE:orender> ${ARRAYOUT503_DIR}/scenes/${_name}.rib ${_name}.tif ${X} ${Y} 0.0001 ${ARGN}
        WORKING_DIRECTORY ${ARRAYOUT503_SCRATCH})
    set_tests_properties(${_name} PROPERTIES TIMEOUT 120 LABELS "arrays503;shading_parity" DEPENDS orender
        ENVIRONMENT "SHADERS=${ARRAYOUT503_DIR}/${FMT}:${OPENRENDER_TEST_SHADERPATH};ORENDERHOME=${CMAKE_BINARY_DIR}/tests/visual/_home;DISPLAYS=$<TARGET_FILE_DIR:file>:$<TARGET_FILE_DIR:rgbe>:$<TARGET_FILE_DIR:framebuffer>;GEOMETRIES=${CMAKE_SOURCE_DIR}/geometry")
endfunction()

# The pixels (0, 0) and (1, 2) are left of the image's axis (x < 0 in camera space), (3, 3) is right of it.
foreach(_fmt ${_arrayout503_formats})
    foreach(_xy "0;0" "3;3" "1;2")
        list(GET _xy 0 _x)
        list(GET _xy 1 _y)
        arrayout503_probe(out503_fresnel ${_fmt} ${_x} ${_y} 0.04 0.96 1.0)
        arrayout503_probe(out503_fresnel_rt ${_fmt} ${_x} ${_y} 1.0 1.0 0.04)
        arrayout503_probe(out503_setcomp_c ${_fmt} ${_x} ${_y} 0.125 0.75 0.5)
        arrayout503_probe(out503_setcomp_geo ${_fmt} ${_x} ${_y} 0.25 0.5 0.75)
        arrayout503_probe(out503_setxyz ${_fmt} ${_x} ${_y} 0.25 0.5 0.75)
        arrayout503_probe(out503_info ${_fmt} ${_x} ${_y} 1.0 1.0 1.0)
        arrayout503_probe(out503_uniform ${_fmt} ${_x} ${_y} 0.04 0.96 0.0)
        if(_x EQUAL 3)
            arrayout503_probe(out503_varying_index ${_fmt} ${_x} ${_y} 1.0 0.25 0.0)
        else()
            arrayout503_probe(out503_varying_index ${_fmt} ${_x} ${_y} 0.25 1.0 0.0)
        endif()
    endforeach()
endforeach()

# ArrayOutput503_Equal: the sources that stay RSL 1 compile at `auto` into the object `-std=rsl2` gives, in both formats.
set(_arrayout503_equal out503_fresnel out503_fresnel_rt out503_setcomp_c out503_setcomp_geo out503_setxyz out503_info out503_varying_index out503_uniform
    cmp503_issue cmp503_infobuiltins)
string(REPLACE ";" "|" _arrayout503_equal_arg "${_arrayout503_equal}")
add_test(NAME ArrayOutput503_Equal
    COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSLOINFO=$<TARGET_FILE:sloinfo> -DSOURCES=${CMAKE_CURRENT_SOURCE_DIR}/shaders
        -DINCLUDES=${CMAKE_SOURCE_DIR}/shaders/includes -DWORK=${ARRAYOUT503_DIR}/equal -DHAVE_JIT=$<BOOL:${OPENRENDER_HAVE_LLVM}>
        "-DNAMES=${_arrayout503_equal_arg}" -P ${CMAKE_CURRENT_SOURCE_DIR}/check_equal.cmake)
set_tests_properties(ArrayOutput503_Equal PROPERTIES TIMEOUT 120 LABELS "arrays503;shading_parity")
