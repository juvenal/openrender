# GitHub #407: an array element as the actual of an `output` formal rendered as .rslo and as .slo and read back at three
# pixels against values worked out by hand. The element is copied into a register, the callee writes it and the register goes back into the element, with the
# index evaluated once. The RSL 1 sources (.sl) are compiled under `auto` and stay RSL 1; the two .sl2 sources have a struct or a resizable array, so `auto` compiles
# them at the RSL 2.0 level.
#  * ArrayOutput407_<shader>_<format>_<x><y>   the pixel probes;
#  * ArrayOutput407_Marker                      an object that only has an element actual says language "1.0" (the marker follows what the source uses).
# The test shaders live in tests/array_output, never in shaders/ or tests/shaders/probes/, so the 138-shader checks do not move.

set(ARRAYOUT_DIR ${CMAKE_BINARY_DIR}/tests/array_output)
set(ARRAYOUT_SCRATCH ${ARRAYOUT_DIR}/scratch)
file(MAKE_DIRECTORY ${ARRAYOUT_DIR}/rslo ${ARRAYOUT_DIR}/slo ${ARRAYOUT_SCRATCH} ${ARRAYOUT_DIR}/scenes)

set(_arrayout_outputs "")
macro(arrayout_compile FMT NAME EXT)
    set(_sl ${CMAKE_CURRENT_SOURCE_DIR}/shaders/${NAME}.${EXT})
    set(_jit "")
    if("${FMT}" STREQUAL "slo")
        set(_jit -DJIT=ON)
    endif()
    add_custom_command(
        OUTPUT ${ARRAYOUT_DIR}/${FMT}/${NAME}.${FMT}
        COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${_sl} -DOUT=${ARRAYOUT_DIR}/${FMT}/${NAME}.${FMT}
                -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes ${_jit} -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
        DEPENDS ${_sl} oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
        WORKING_DIRECTORY ${ARRAYOUT_DIR}/${FMT}
        COMMENT ""
        VERBATIM)
    list(APPEND _arrayout_outputs ${ARRAYOUT_DIR}/${FMT}/${NAME}.${FMT})
endmacro()

set(_arrayout_formats rslo)
if(OPENRENDER_HAVE_LLVM)
    list(APPEND _arrayout_formats slo)
endif()
set(_arrayout_sl out_elem_varying out_elem_uniform out_elem_index_varying_array out_elem_index_uniform_array out_elem_varying_index out_elem_masked
    out_elem_nested out_elem_formal_array out_elem_color)
set(_arrayout_sl2 out_elem_struct_member out_elem_resizable)
foreach(_fmt ${_arrayout_formats})
    foreach(_n ${_arrayout_sl})
        arrayout_compile(${_fmt} ${_n} sl)
    endforeach()
    foreach(_n ${_arrayout_sl2})
        arrayout_compile(${_fmt} ${_n} sl2)
    endforeach()
endforeach()
add_custom_target(arrayoutput407_shaders ALL DEPENDS ${_arrayout_outputs})
add_dependencies(arrayoutput407_shaders openrender_shaders sloinfo)

# arrayout_probe(<shader> <format> <x> <y> <values>...)
function(arrayout_probe SHADER FMT X Y)
    set(_name ArrayOutput407_${SHADER}_${FMT}_${X}${Y})
    set(NAME ${_name})
    set(FORMAT ${FMT})
    configure_file(${CMAKE_CURRENT_SOURCE_DIR}/scene.rib.in ${ARRAYOUT_DIR}/scenes/${_name}.rib @ONLY)
    add_test(NAME ${_name}
        COMMAND test_pixel_probe $<TARGET_FILE:orender> ${ARRAYOUT_DIR}/scenes/${_name}.rib ${_name}.tif ${X} ${Y} 0.0001 ${ARGN}
        WORKING_DIRECTORY ${ARRAYOUT_SCRATCH})
    set_tests_properties(${_name} PROPERTIES TIMEOUT 120 LABELS "arrays407;shading_parity" DEPENDS orender
        ENVIRONMENT "SHADERS=${ARRAYOUT_DIR}/${FMT}:${OPENRENDER_TEST_SHADERPATH};ORENDERHOME=${CMAKE_BINARY_DIR}/tests/visual/_home;DISPLAYS=$<TARGET_FILE_DIR:file>:$<TARGET_FILE_DIR:rgbe>:$<TARGET_FILE_DIR:framebuffer>;GEOMETRIES=${CMAKE_SOURCE_DIR}/geometry")
endfunction()

# The pixels (0, 0) and (1, 2) are left of the image's axis (x < 0 in camera space), (3, 3) is right of it.
foreach(_fmt ${_arrayout_formats})
    foreach(_xy "0;0" "3;3" "1;2")
        list(GET _xy 0 _x)
        list(GET _xy 1 _y)
        arrayout_probe(out_elem_varying ${_fmt} ${_x} ${_y} 1.0 5.0 3.0)
        arrayout_probe(out_elem_uniform ${_fmt} ${_x} ${_y} 1.0 5.0 3.0)
        arrayout_probe(out_elem_index_varying_array ${_fmt} ${_x} ${_y} 5.0 3.0 1.0)
        arrayout_probe(out_elem_index_uniform_array ${_fmt} ${_x} ${_y} 5.0 3.0 1.0)
        arrayout_probe(out_elem_nested ${_fmt} ${_x} ${_y} 1.0 12.0 3.0)
        arrayout_probe(out_elem_formal_array ${_fmt} ${_x} ${_y} 1.0 2.0 5.0)
        arrayout_probe(out_elem_color ${_fmt} ${_x} ${_y} 0.25 0.5 0.75)
        arrayout_probe(out_elem_struct_member ${_fmt} ${_x} ${_y} 5.0 5.0 3.0)
        arrayout_probe(out_elem_resizable ${_fmt} ${_x} ${_y} 5.0 3.0 5.0)
        if(_x EQUAL 3)
            arrayout_probe(out_elem_varying_index ${_fmt} ${_x} ${_y} 1.0 5.0 3.0)
            arrayout_probe(out_elem_masked ${_fmt} ${_x} ${_y} 1.0 5.0 3.0)
        else()
            arrayout_probe(out_elem_varying_index ${_fmt} ${_x} ${_y} 5.0 2.0 3.0)
            arrayout_probe(out_elem_masked ${_fmt} ${_x} ${_y} 1.0 2.0 3.0)
        endif()
    endforeach()
endforeach()

# ArrayOutput407_Marker: the language marker follows what the source uses (the rule of GitHub #405). out_elem_varying uses only an element actual, which is within
# RISpec 3.2, so sloinfo says "1.0"; out_elem_struct_member uses a struct, so it says "2.0".
add_test(NAME ArrayOutput407_Marker
    COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSLOINFO=$<TARGET_FILE:sloinfo> -DSOURCES=${CMAKE_CURRENT_SOURCE_DIR}/shaders
        -DINCLUDES=${CMAKE_SOURCE_DIR}/shaders/includes -DWORK=${ARRAYOUT_DIR}/marker -DHAVE_JIT=$<BOOL:${OPENRENDER_HAVE_LLVM}>
        -P ${CMAKE_CURRENT_SOURCE_DIR}/check_marker.cmake)
set_tests_properties(ArrayOutput407_Marker PROPERTIES TIMEOUT 120 LABELS "arrays407;shading_parity")
