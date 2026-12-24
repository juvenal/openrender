# GitHub #403: oshader's passes and the arguments of the void builtins (the "o=" prototypes). fresnel() and debug() keep their first
# argument in the instruction's result slot, and fresnel() writes Kr, Kt, R and T through operands. Dead-code elimination used to drop
# the assignment of a variable that only fresnel() or debug() read, and CSE used to believe a constant given to a fresnel() output
# before the call after it. Rendered as .rslo and as .slo and read back at one pixel against the
# RISpec values of tests/fresnel (In = (0.6, 0, 0.8), Nf = (0, 0, -1), eta = 1/1.5):
#   Kr = 0.0438947360, Kt = 0.9561052640, R = (0.6, 0, -0.8), T = (0.4, 0, 0.9165151390)
# debug() and printf() show in no pixel: VoidArgs403_Debug and VoidArgs403_Printf read the compiled .rslo instead.
# The test shaders live in tests/void_args/shaders, never in shaders/ or tests/shaders/probes/, so the 138-shader checks do not move.

set(VOIDARGS_DIR ${CMAKE_BINARY_DIR}/tests/void_args)
set(VOIDARGS_SCRATCH ${VOIDARGS_DIR}/scratch)
file(MAKE_DIRECTORY ${VOIDARGS_DIR}/rslo ${VOIDARGS_DIR}/slo ${VOIDARGS_SCRATCH} ${VOIDARGS_DIR}/scenes)

set(_voidargs_outputs "")
macro(voidargs_compile FMT NAME)
    set(_sl ${CMAKE_CURRENT_SOURCE_DIR}/shaders/${NAME}.sl)
    set(_jit "")
    if("${FMT}" STREQUAL "slo")
        set(_jit -DJIT=ON)
    endif()
    add_custom_command(
        OUTPUT ${VOIDARGS_DIR}/${FMT}/${NAME}.${FMT}
        COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${_sl} -DOUT=${VOIDARGS_DIR}/${FMT}/${NAME}.${FMT}
                -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes ${_jit} -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
        DEPENDS ${_sl} oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
        WORKING_DIRECTORY ${VOIDARGS_DIR}/${FMT}
        COMMENT ""
        VERBATIM)
    list(APPEND _voidargs_outputs ${VOIDARGS_DIR}/${FMT}/${NAME}.${FMT})
endmacro()

set(_voidargs_formats rslo)
if(OPENRENDER_HAVE_LLVM)
    list(APPEND _voidargs_formats slo)
endif()
set(_voidargs_shaders void_dead_in5 void_dead_in7 void_stale_init5 void_stale_init7 void_setcomp)
foreach(_fmt ${_voidargs_formats})
    foreach(_n ${_voidargs_shaders})
        voidargs_compile(${_fmt} ${_n})
    endforeach()
endforeach()
add_custom_target(voidargs403_shaders ALL DEPENDS ${_voidargs_outputs})
add_dependencies(voidargs403_shaders openrender_shaders)

# voidargs_probe(<shader> <mode> <format> <values>...)
function(voidargs_probe SHADER MODE FMT)
    set(_name VoidArgs403_${SHADER}_mode${MODE}_${FMT})
    set(NAME ${_name})
    set(FORMAT ${FMT})
    configure_file(${CMAKE_CURRENT_SOURCE_DIR}/scene.rib.in ${VOIDARGS_DIR}/scenes/${_name}.rib @ONLY)
    add_test(NAME ${_name}
        COMMAND test_pixel_probe $<TARGET_FILE:orender> ${VOIDARGS_DIR}/scenes/${_name}.rib ${_name}.tif 2 2 0.0001 ${ARGN}
        WORKING_DIRECTORY ${VOIDARGS_SCRATCH})
    set_tests_properties(${_name} PROPERTIES TIMEOUT 120 LABELS "voidargs403;shading_parity" DEPENDS orender
        ENVIRONMENT "SHADERS=${VOIDARGS_DIR}/${FMT}:${OPENRENDER_TEST_SHADERPATH};ORENDERHOME=${CMAKE_BINARY_DIR}/tests/visual/_home;DISPLAYS=$<TARGET_FILE_DIR:file>:$<TARGET_FILE_DIR:rgbe>:$<TARGET_FILE_DIR:framebuffer>;GEOMETRIES=${CMAKE_SOURCE_DIR}/geometry")
endfunction()

foreach(_fmt ${_voidargs_formats})
    voidargs_probe(void_dead_in5 0 ${_fmt} 0.0438947360 0.9561052640 0.0)
    voidargs_probe(void_dead_in7 0 ${_fmt} 0.0438947360 0.9561052640 0.0)
    voidargs_probe(void_dead_in7 1 ${_fmt} 0.6 0.0 -0.8)
    voidargs_probe(void_dead_in7 2 ${_fmt} 0.4 0.0 0.9165151390)
    voidargs_probe(void_stale_init5 0 ${_fmt} 0.0438947360 0.9561052640 0.0)
    voidargs_probe(void_stale_init5 1 ${_fmt} 0.0 0.9561052640 0.0438947360)
    voidargs_probe(void_stale_init7 0 ${_fmt} 0.0438947360 0.9561052640 0.0)
    voidargs_probe(void_stale_init7 1 ${_fmt} 0.25 0.5 0.75)
    voidargs_probe(void_stale_init7 2 ${_fmt} 0.75 0.5 0.25)
    voidargs_probe(void_stale_init7 3 ${_fmt} 0.6 0.0 -0.8)
    voidargs_probe(void_stale_init7 4 ${_fmt} 0.4 0.0 0.9165151390)
    voidargs_probe(void_setcomp 0 ${_fmt} 0.0 0.5 0.0)
endforeach()

# the assignment of the variable they read from the result slot must be in the compiled code, before the call.
function(voidargs_order NAME SHADER FIRST SECOND)
    add_test(NAME VoidArgs403_${NAME}
        COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${CMAKE_CURRENT_SOURCE_DIR}/shaders/${SHADER}.sl
                -DOUT=${VOIDARGS_SCRATCH}/${SHADER}.rslo -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes
                -DFIRST=${FIRST} -DSECOND=${SECOND} -P ${CMAKE_CURRENT_SOURCE_DIR}/check_order.cmake)
    set_tests_properties(VoidArgs403_${NAME} PROPERTIES TIMEOUT 60 LABELS "voidargs403" DEPENDS oshader)
endfunction()
voidargs_order(Debug void_debug normalize debug)
voidargs_order(Printf void_printf vustring printf)

# texture3d(): the value of a channel pair is written through an operand. A constant given to it before the call must not be
# reused after it (the compiled code must not copy the later 0 from the channel variable).
add_test(NAME VoidArgs403_Texture3d
    COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${CMAKE_CURRENT_SOURCE_DIR}/shaders/void_texture3d.sl
            -DOUT=${VOIDARGS_SCRATCH}/void_texture3d.rslo -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes
            -P ${CMAKE_CURRENT_SOURCE_DIR}/check_texture3d.cmake)
set_tests_properties(VoidArgs403_Texture3d PROPERTIES TIMEOUT 60 LABELS "voidargs403" DEPENDS oshader)
