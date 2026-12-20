# GitHub #157: fresnel() under the JIT. The 5- and 7-argument forms are rendered as .rslo and as .slo with a varying eta and read back
# at one pixel, against values computed independently of the renderer (the RISpec formulas, in float64):
#   In = (0.6, 0, 0.8), Nf = (0, 0, -1), eta = 1/1.5 (what the shader's eta test gives; the function inverts it for Kr)
#   Kr = 0.0438947360, Kt = 0.9561052640, R = (0.6, 0, -0.8), T = (0.4, 0, 0.9165151390)
# The test shaders live in tests/fresnel/shaders, never in shaders/ or tests/shaders/probes/, so the 138-shader checks do not move.

set(FRESNEL_DIR ${CMAKE_BINARY_DIR}/tests/fresnel)
set(FRESNEL_SCRATCH ${FRESNEL_DIR}/scratch)
file(MAKE_DIRECTORY ${FRESNEL_DIR}/rslo ${FRESNEL_DIR}/slo ${FRESNEL_SCRATCH} ${FRESNEL_DIR}/scenes)

set(_fresnel_outputs "")
macro(fresnel_compile FMT NAME)
    set(_sl ${CMAKE_CURRENT_SOURCE_DIR}/shaders/${NAME}.sl)
    set(_jit "")
    if("${FMT}" STREQUAL "slo")
        set(_jit -DJIT=ON)
    endif()
    add_custom_command(
        OUTPUT ${FRESNEL_DIR}/${FMT}/${NAME}.${FMT}
        COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${_sl} -DOUT=${FRESNEL_DIR}/${FMT}/${NAME}.${FMT}
                -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes ${_jit} -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
        DEPENDS ${_sl} oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
        WORKING_DIRECTORY ${FRESNEL_DIR}/${FMT}
        COMMENT ""
        VERBATIM)
    list(APPEND _fresnel_outputs ${FRESNEL_DIR}/${FMT}/${NAME}.${FMT})
endmacro()

set(_fresnel_formats rslo)
if(OPENRENDER_HAVE_LLVM)
    list(APPEND _fresnel_formats slo)
endif()
foreach(_fmt ${_fresnel_formats})
    foreach(_n 5 7)
        fresnel_compile(${_fmt} fresnel_probe${_n})
    endforeach()
endforeach()
add_custom_target(fresnel157_shaders ALL DEPENDS ${_fresnel_outputs})
add_dependencies(fresnel157_shaders openrender_shaders)

# fresnel_probe(<args> <mode> <format> <values>...)
function(fresnel_probe NARGS MODE FMT)
    set(_name Fresnel157_${NARGS}arg_mode${MODE}_${FMT})
    set(NAME ${_name})
    set(SHADER fresnel_probe${NARGS})
    set(FORMAT ${FMT})
    configure_file(${CMAKE_CURRENT_SOURCE_DIR}/scene.rib.in ${FRESNEL_DIR}/scenes/${_name}.rib @ONLY)
    add_test(NAME ${_name}
        COMMAND test_pixel_probe $<TARGET_FILE:orender> ${FRESNEL_DIR}/scenes/${_name}.rib ${_name}.tif 2 2 0.0001 ${ARGN}
        WORKING_DIRECTORY ${FRESNEL_SCRATCH})
    set_tests_properties(${_name} PROPERTIES TIMEOUT 120 LABELS "fresnel157;shading_parity" DEPENDS orender
        ENVIRONMENT "SHADERS=${FRESNEL_DIR}/${FMT}:${OPENRENDER_TEST_SHADERPATH};ORENDERHOME=${CMAKE_BINARY_DIR}/tests/visual/_home;DISPLAYS=$<TARGET_FILE_DIR:file>:$<TARGET_FILE_DIR:rgbe>:$<TARGET_FILE_DIR:framebuffer>;GEOMETRIES=${CMAKE_SOURCE_DIR}/geometry")
endfunction()

foreach(_fmt ${_fresnel_formats})
    fresnel_probe(5 0 ${_fmt} 0.0438947360 0.9561052640 0.0)
    fresnel_probe(7 0 ${_fmt} 0.0438947360 0.9561052640 0.0)
    fresnel_probe(7 1 ${_fmt} 0.6 0.0 -0.8)
    fresnel_probe(7 2 ${_fmt} 0.4 0.0 0.9165151390)
endforeach()
