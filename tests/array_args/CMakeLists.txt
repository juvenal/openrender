# GitHub #405 and #408: whole arrays at the RSL 1 level, rendered as .rslo and as .slo and read back at three pixels against values worked out by hand.
#  * `b = a`, `a == b` and `a != b` on uniform, varying, vector and string arrays use every element (ArrayArgs405_whole_*);
#  * a uniform array given to a varying array formal reaches the function with every element (ArrayArgs405_array_arg_*, supertexmap's array_to_mx shape).
# The test shaders live in tests/array_args, never in shaders/ or tests/shaders/probes/, so the 138-shader checks do not move.

set(ARRAYARGS_DIR ${CMAKE_BINARY_DIR}/tests/array_args)
set(ARRAYARGS_SCRATCH ${ARRAYARGS_DIR}/scratch)
file(MAKE_DIRECTORY ${ARRAYARGS_DIR}/rslo ${ARRAYARGS_DIR}/slo ${ARRAYARGS_SCRATCH} ${ARRAYARGS_DIR}/scenes)

set(_arrayargs_outputs "")
macro(arrayargs_compile FMT NAME)
    set(_sl ${CMAKE_CURRENT_SOURCE_DIR}/shaders/${NAME}.sl)
    set(_jit "")
    if("${FMT}" STREQUAL "slo")
        set(_jit -DJIT=ON)
    endif()
    add_custom_command(
        OUTPUT ${ARRAYARGS_DIR}/${FMT}/${NAME}.${FMT}
        COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${_sl} -DOUT=${ARRAYARGS_DIR}/${FMT}/${NAME}.${FMT}
                -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes ${_jit} -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
        DEPENDS ${_sl} oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
        WORKING_DIRECTORY ${ARRAYARGS_DIR}/${FMT}
        COMMENT ""
        VERBATIM)
    list(APPEND _arrayargs_outputs ${ARRAYARGS_DIR}/${FMT}/${NAME}.${FMT})
endmacro()

set(_arrayargs_formats rslo)
if(OPENRENDER_HAVE_LLVM)
    list(APPEND _arrayargs_formats slo)
endif()
set(_arrayargs_shaders whole_array_uniform whole_array_varying whole_array_vector array_arg_varying array_arg_varying_vec)
foreach(_fmt ${_arrayargs_formats})
    foreach(_n ${_arrayargs_shaders})
        arrayargs_compile(${_fmt} ${_n})
    endforeach()
endforeach()
add_custom_target(arrayargs405_shaders ALL DEPENDS ${_arrayargs_outputs})
add_dependencies(arrayargs405_shaders openrender_shaders)

# arrayargs_probe(<shader> <format> <x> <y> <values>...)
function(arrayargs_probe SHADER FMT X Y)
    set(_name ArrayArgs405_${SHADER}_${FMT}_${X}${Y})
    set(NAME ${_name})
    set(FORMAT ${FMT})
    configure_file(${CMAKE_CURRENT_SOURCE_DIR}/scene.rib.in ${ARRAYARGS_DIR}/scenes/${_name}.rib @ONLY)
    add_test(NAME ${_name}
        COMMAND test_pixel_probe $<TARGET_FILE:orender> ${ARRAYARGS_DIR}/scenes/${_name}.rib ${_name}.tif ${X} ${Y} 0.0001 ${ARGN}
        WORKING_DIRECTORY ${ARRAYARGS_SCRATCH})
    set_tests_properties(${_name} PROPERTIES TIMEOUT 120 LABELS "arrays405;shading_parity" DEPENDS orender
        ENVIRONMENT "SHADERS=${ARRAYARGS_DIR}/${FMT}:${OPENRENDER_TEST_SHADERPATH};ORENDERHOME=${CMAKE_BINARY_DIR}/tests/visual/_home;DISPLAYS=$<TARGET_FILE_DIR:file>:$<TARGET_FILE_DIR:rgbe>:$<TARGET_FILE_DIR:framebuffer>;GEOMETRIES=${CMAKE_SOURCE_DIR}/geometry")
endfunction()

foreach(_fmt ${_arrayargs_formats})
    foreach(_xy "0;0" "3;3" "1;2")
        list(GET _xy 0 _x)
        list(GET _xy 1 _y)
        arrayargs_probe(whole_array_uniform ${_fmt} ${_x} ${_y} 1.0 1.0 0.8)
        arrayargs_probe(whole_array_varying ${_fmt} ${_x} ${_y} 1.0 1.0 0.8)
        arrayargs_probe(whole_array_vector ${_fmt} ${_x} ${_y} 0.5 1.0 0.0)
        arrayargs_probe(array_arg_varying ${_fmt} ${_x} ${_y} 0.125 0.875 0.0)
        arrayargs_probe(array_arg_varying_vec ${_fmt} ${_x} ${_y} 0.5 6.0 16.0)
    endforeach()
endforeach()
