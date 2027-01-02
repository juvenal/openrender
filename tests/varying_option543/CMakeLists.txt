# GitHub #543: a varying expression, or an element of a varying array, as the value of an optional parameter of a builtin (RISpec 3.2 Tables 15.1 and 15.2 make texture's
# and environment's "blur", "sblur" and "tblur" and shadow's "bias" varying float; the RISpec 3.3 draft does the same for gather()'s "samples", "samplecone" and
# "samplebase"). It used to fail with "Varying to uniform assignment" (CBuiltinExpression::getCode forced every value of the list uniform, and only a plain variable
# was copied into a varying register). The sources are .sl compiled under `auto` and stay RSL 1 (language "1.0").
#  * VaryingOption543_<case>_<hider>_<format>  pixel probes: the lookup with the expression equals the lookup with the same value in a plain variable (the control in the
#                                              same pixel), and differs from the unblurred one (texture) or from an out-of-reach maxdist (occlusion); rslo and slo;
#  * VaryingOption543_Equal                    every source compiles at `-std=auto` into the object `-std=rsl2` gives, in both formats, says "1.0" and does not warn. The
#                                              texture3d() and bake3d() sources are checked by compiling alone: a .slo shader ignores the parameter lists of both (GitHub #97),
#                                              so no value of theirs can be read back from a .slo render, and the .rslo read-back is #512's.
# The test shaders live in tests/varying_option543, never in shaders/ or tests/shaders/probes/, so the 138-shader checks do not move.

set(VARYOPT543_DIR ${CMAKE_BINARY_DIR}/tests/varying_option543)
file(MAKE_DIRECTORY ${VARYOPT543_DIR}/rslo ${VARYOPT543_DIR}/slo ${VARYOPT543_DIR}/scenes ${VARYOPT543_DIR}/scratch)

set(_varyopt543_sl opt543_ctl opt543_tex opt543_tex_ctl opt543_texelem opt543_occ opt543_occ_ctl opt543_cloud opt543_many opt543_uni opt543_uni_ctl)
set(_varyopt543_formats rslo)
if(OPENRENDER_HAVE_LLVM)
    list(APPEND _varyopt543_formats slo)
endif()

set(_varyopt543_outputs "")
foreach(_fmt ${_varyopt543_formats})
    set(_jit "")
    if("${_fmt}" STREQUAL "slo")
        set(_jit -DJIT=ON)
    endif()
    foreach(_n ${_varyopt543_sl})
        set(_sl ${CMAKE_CURRENT_SOURCE_DIR}/shaders/${_n}.sl)
        add_custom_command(
            OUTPUT ${VARYOPT543_DIR}/${_fmt}/${_n}.${_fmt}
            COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${_sl} -DOUT=${VARYOPT543_DIR}/${_fmt}/${_n}.${_fmt}
                    -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes ${_jit} -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
            DEPENDS ${_sl} oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
            WORKING_DIRECTORY ${VARYOPT543_DIR}/${_fmt}
            COMMENT ""
            VERBATIM)
        list(APPEND _varyopt543_outputs ${VARYOPT543_DIR}/${_fmt}/${_n}.${_fmt})
    endforeach()
endforeach()
add_custom_target(varyingoption543_shaders ALL DEPENDS ${_varyopt543_outputs})
add_dependencies(varyingoption543_shaders openrender_shaders sloinfo)

# varyopt543_probe(<case> <shader> <hider> <format> <x> <y> <r> <g> <b>)   a pixel of the 4 x 4 image
function(varyopt543_probe CASE SHADER HIDER FORMAT X Y V)
    set(_name VaryingOption543_${CASE}_${HIDER}_${FORMAT})
    set(NAME ${_name})
    file(READ ${CMAKE_CURRENT_SOURCE_DIR}/scene.rib.in _rib)
    string(REPLACE "@NAME@" "${_name}" _rib "${_rib}")
    string(REPLACE "@HIDER@" "${HIDER}" _rib "${_rib}")
    string(REPLACE "@FORMAT@" "${FORMAT}" _rib "${_rib}")
    string(REPLACE "@SHADER@" "${SHADER}" _rib "${_rib}")
    string(REPLACE "@TEXTUREDIR@" "${CMAKE_SOURCE_DIR}/textures" _rib "${_rib}")
    file(WRITE ${VARYOPT543_DIR}/scenes/${_name}.rib "${_rib}")
    file(MAKE_DIRECTORY ${VARYOPT543_DIR}/scratch/${_name})
    add_test(NAME ${_name}
        COMMAND test_pixel_probe $<TARGET_FILE:orender> ${VARYOPT543_DIR}/scenes/${_name}.rib ${_name}.tif ${X} ${Y} 0.002 ${V} ${V} ${V}
        WORKING_DIRECTORY ${VARYOPT543_DIR}/scratch/${_name})
    set_tests_properties(${_name} PROPERTIES TIMEOUT 120 LABELS "varyingoption543;shading_parity" DEPENDS orender
        ENVIRONMENT "SHADERS=${VARYOPT543_DIR}/${FORMAT}:${OPENRENDER_TEST_SHADERPATH};ORENDERHOME=${CMAKE_BINARY_DIR}/tests/visual/_home;DISPLAYS=$<TARGET_FILE_DIR:file>:$<TARGET_FILE_DIR:rgbe>:$<TARGET_FILE_DIR:framebuffer>;GEOMETRIES=${CMAKE_SOURCE_DIR}/geometry")
endfunction()

# The pixel values (x = 0 and x = 3 of row 1; the same in .rslo and .slo): measured on the unfixed tree's control shaders (opt543_tex_ctl, opt543_occ_ctl, plain variables)
# The pixel values (x = 0 and x = 3 of row 1; the same in .rslo and .slo), measured on the fixed tree; the control shaders (plain variables) compile on every tree
set(VARYOPT543_TEX_reyes_0 0.713306)
set(VARYOPT543_TEX_reyes_3 0.684655)
set(VARYOPT543_TEX_raytrace_0 0.713306)
set(VARYOPT543_TEX_raytrace_3 0.684655)
set(VARYOPT543_TEXCTL_reyes_0 0.613152)
set(VARYOPT543_TEXCTL_reyes_3 0.742498)
set(VARYOPT543_TEXCTL_raytrace_0 0.613152)
set(VARYOPT543_TEXCTL_raytrace_3 0.742498)
set(VARYOPT543_TEXELEM_reyes_0 0.717672)
set(VARYOPT543_TEXELEM_reyes_3 0.767579)
set(VARYOPT543_TEXELEM_raytrace_0 0.717672)
set(VARYOPT543_TEXELEM_raytrace_3 0.767579)
set(VARYOPT543_OCC_reyes_0 0.000000)
set(VARYOPT543_OCC_reyes_3 0.614721)
set(VARYOPT543_OCC_raytrace_0 0.000000)
set(VARYOPT543_OCC_raytrace_3 0.614721)
set(VARYOPT543_OCCCTL_reyes_0 0.000000)
set(VARYOPT543_OCCCTL_reyes_3 0.616625)
set(VARYOPT543_OCCCTL_raytrace_0 0.000000)
set(VARYOPT543_OCCCTL_raytrace_3 0.616625)


# varyopt543_warn(<shader> <hider> <format> <warnings per name>)
function(varyopt543_warn SHADER HIDER FORMAT WANT)
    set(_name VaryingOption543_Warn_${SHADER}_${HIDER}_${FORMAT})
    set(NAME ${_name})
    file(READ ${CMAKE_CURRENT_SOURCE_DIR}/scene.rib.in _rib)
    string(REPLACE "@NAME@" "${_name}" _rib "${_rib}")
    string(REPLACE "@HIDER@" "${HIDER}" _rib "${_rib}")
    string(REPLACE "@FORMAT@" "${FORMAT}" _rib "${_rib}")
    string(REPLACE "@SHADER@" "${SHADER}" _rib "${_rib}")
    string(REPLACE "@TEXTUREDIR@" "${CMAKE_SOURCE_DIR}/textures" _rib "${_rib}")
    file(WRITE ${VARYOPT543_DIR}/scenes/${_name}.rib "${_rib}")
    add_test(NAME ${_name}
        COMMAND ${CMAKE_COMMAND} -DORENDER=$<TARGET_FILE:orender> -DRIB=${VARYOPT543_DIR}/scenes/${_name}.rib -DWORK=${VARYOPT543_DIR}/scratch/${_name}
            "-DSHADERS=${VARYOPT543_DIR}/${FORMAT}:${OPENRENDER_TEST_SHADERPATH}" -DORENDERHOME=${CMAKE_BINARY_DIR}/tests/visual/_home
            "-DDISPLAYS=$<TARGET_FILE_DIR:file>:$<TARGET_FILE_DIR:rgbe>:$<TARGET_FILE_DIR:framebuffer>" -DGEOMETRIES=${CMAKE_SOURCE_DIR}/geometry
            "-DNAMES=width|swidth" -DWANT=${WANT} -P ${CMAKE_CURRENT_SOURCE_DIR}/check_warn.cmake)
    set_tests_properties(${_name} PROPERTIES TIMEOUT 120 LABELS "varyingoption543;shading_parity" DEPENDS orender)
endfunction()

# Two pixels per case: the grid's points take different values of s, so a value read with a uniform stride would differ from the control at the second one
foreach(_f ${_varyopt543_formats})
    foreach(_h reyes raytrace)
        foreach(_px 0 3)
            varyopt543_probe(tex_x${_px} opt543_tex ${_h} ${_f} ${_px} 1 ${VARYOPT543_TEX_${_h}_${_px}})
            varyopt543_probe(texctl_x${_px} opt543_tex_ctl ${_h} ${_f} ${_px} 1 ${VARYOPT543_TEXCTL_${_h}_${_px}})
            varyopt543_probe(texelem_x${_px} opt543_texelem ${_h} ${_f} ${_px} 1 ${VARYOPT543_TEXELEM_${_h}_${_px}})
            varyopt543_probe(occ_x${_px} opt543_occ ${_h} ${_f} ${_px} 1 ${VARYOPT543_OCC_${_h}_${_px}})
            varyopt543_probe(occctl_x${_px} opt543_occ_ctl ${_h} ${_f} ${_px} 1 ${VARYOPT543_OCCCTL_${_h}_${_px}})
        endforeach()
        # the uniform-only options: the lookup warns once per name, for the expression and for the control alike
        foreach(_w opt543_uni opt543_uni_ctl)
            varyopt543_warn(${_w} ${_h} ${_f} 1)
        endforeach()
    endforeach()
endforeach()

# VaryingOption543_Equal (name:warnings)
set(_varyopt543_equal opt543_uni:0 opt543_uni_ctl:0 opt543_ctl:0 opt543_tex:0 opt543_tex_ctl:0 opt543_texelem:0 opt543_occ:0 opt543_occ_ctl:0 opt543_cloud:0 opt543_many:0)
string(REPLACE ";" "|" _varyopt543_equal_arg "${_varyopt543_equal}")
add_test(NAME VaryingOption543_Equal
    COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSLOINFO=$<TARGET_FILE:sloinfo> -DSOURCES=${CMAKE_CURRENT_SOURCE_DIR}/shaders
        -DINCLUDES=${CMAKE_SOURCE_DIR}/shaders/includes -DWORK=${VARYOPT543_DIR}/equal -DHAVE_JIT=$<BOOL:${OPENRENDER_HAVE_LLVM}>
        "-DNAMES=${_varyopt543_equal_arg}" -P ${CMAKE_CURRENT_SOURCE_DIR}/check_equal.cmake)
set_tests_properties(VaryingOption543_Equal PROPERTIES TIMEOUT 120 LABELS "varyingoption543;shading_parity")
