# GitHub #552: a parameter keeps the storage class it was declared with in both shader formats. UniformLifting narrowed a varying parameter (input or output) that
# was assigned only uniform values once, so the .slo said "uniform" where the .rslo said "varying" (a DisplayChannel of a varying class then no longer matched it).
#  * ParamClass552_rslo, ParamClass552_slo   sloinfo's class of an output and an input parameter written once (the defect), the same written twice and a uniform
#                                            parameter (controls that pass on every tree). The .slo test exists only with the JIT.
# The test shader lives in tests/param_class552, never in shaders/ or tests/shaders/probes/, so the 138-shader checks do not move.

set(_pc552_formats rslo)
if(OPENRENDER_HAVE_LLVM)
    list(APPEND _pc552_formats slo)
endif()
foreach(_fmt ${_pc552_formats})
    add_test(NAME ParamClass552_${_fmt}
        COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSLOINFO=$<TARGET_FILE:sloinfo>
                -DSRC=${CMAKE_CURRENT_SOURCE_DIR}/shaders/pc552.sl -DFORMAT=${_fmt}
                -DINCLUDE_DIR=${CMAKE_SOURCE_DIR}/shaders/includes
                -DOUTDIR=${CMAKE_BINARY_DIR}/tests/param_class552/${_fmt}
                -P ${CMAKE_CURRENT_SOURCE_DIR}/check_param_class.cmake)
    set_tests_properties(ParamClass552_${_fmt} PROPERTIES TIMEOUT 60 LABELS "param_class552;rslcompile")
endforeach()

# ParamClass552_Light_<kind>_<out>_<form>_<format>: the defect's neighbourhood at run time. A light's __nonspecular and __nondiffuse reach jitIlluminateEnd, jitSolarEnd
# (savedState) and callSpecular/callDiffuse; since the parameters keep their declared (varying) class under .slo, those reads use a per-point stride. A light that writes
# the output from inside its block, with a value that varies with the receiving point (expr) or a constant for some points only (cond), must render under .slo as under
# .rslo, bit for bit (a stride that read point 0 would render the constant one); the Engaged tests show the output reaches the image (its render differs from the
# light that writes nothing), so the parity tests cannot pass on an ignored output.
set(_pc552_gen ${CMAKE_BINARY_DIR}/tests/param_class552/gen)
set(_pc552_run ${CMAKE_BINARY_DIR}/tests/param_class552/run)
file(MAKE_DIRECTORY ${_pc552_gen} ${_pc552_run})
function(pc552_compile NAME SRC)
    foreach(_fmt ${_pc552_formats})
        set(_jit "")
        if("${_fmt}" STREQUAL "slo")
            set(_jit -DJIT=ON)
        endif()
        add_custom_command(
            OUTPUT ${_pc552_gen}/${NAME}.${_fmt}
            COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${SRC} -DOUT=${_pc552_gen}/${NAME}.${_fmt}
                    -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes ${_jit} -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
            DEPENDS ${SRC} oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
            COMMENT "" VERBATIM)
        set(_pc552_outputs ${_pc552_outputs} ${_pc552_gen}/${NAME}.${_fmt} PARENT_SCOPE)
    endforeach()
endfunction()
set(_pc552_outputs "")
pc552_compile(pc552_recv ${CMAKE_CURRENT_SOURCE_DIR}/shaders/pc552_recv.sl)

foreach(_kind illum solar)
    if("${_kind}" STREQUAL "illum")
        set(OPEN "illuminate(from)")
    else()
        set(OPEN "solar(to - from, 0)")
    endif()
    foreach(_out nonspecular nondiffuse)
        set(KIND ${_kind})
        set(OUT __${_out})
        foreach(_form expr cond none)
            if("${_form}" STREQUAL "expr")
                set(BODY "${OUT} = clamp(0.5 + 0.6 * xcomp(Ps), 0, 1);")
            elseif("${_form}" STREQUAL "cond")
                set(BODY "if (xcomp(Ps) > -0.3) ${OUT} = 0;")
            else()
                set(BODY "")
            endif()
            set(FORM ${_form})
            set(_name pc552_${_kind}_${_out}_${_form})
            set(NAME ${_name})
            configure_file(${CMAKE_CURRENT_SOURCE_DIR}/light.sl.in ${_pc552_gen}/${_name}.sl @ONLY)
            pc552_compile(${_name} ${_pc552_gen}/${_name}.sl)
            foreach(_fmt ${_pc552_formats})
                set(FORMAT ${_fmt})
                set(LIGHT ${_name})
                set(TIF ${_name}-${_fmt}.tif)
                configure_file(${CMAKE_CURRENT_SOURCE_DIR}/scene.rib.in ${_pc552_run}/${_name}-${_fmt}.rib @ONLY)
            endforeach()
        endforeach()
    endforeach()
endforeach()
add_custom_target(param_class552_shaders ALL DEPENDS ${_pc552_outputs})

set(_pc552_env "SHADERS=${_pc552_gen}:${OPENRENDER_TEST_SHADERPATH}" "ORENDERHOME=${CMAKE_BINARY_DIR}/tests/visual/_home"
    "DISPLAYS=$<TARGET_FILE_DIR:file>:$<TARGET_FILE_DIR:rgbe>:$<TARGET_FILE_DIR:framebuffer>" "GEOMETRIES=${CMAKE_SOURCE_DIR}/geometry")
foreach(_kind illum solar)
    foreach(_out nonspecular nondiffuse)
        foreach(_form expr cond)
            set(_name pc552_${_kind}_${_out}_${_form})
            if(OPENRENDER_HAVE_LLVM)
                set(_t ParamClass552_Light_${_kind}_${_out}_${_form})
                add_test(NAME ${_t}
                    COMMAND test_render_compare $<TARGET_FILE:orender> same
                        ${_pc552_run}/${_name}-rslo.rib ${_name}-rslo.tif ${_pc552_run}/${_name}-slo.rib ${_name}-slo.tif
                    WORKING_DIRECTORY ${_pc552_run})
                set_tests_properties(${_t} PROPERTIES TIMEOUT 120 LABELS "param_class552;shading_parity" DEPENDS orender
                    RESOURCE_LOCK param_class552_scratch ENVIRONMENT "${_pc552_env}")
            endif()
            foreach(_fmt ${_pc552_formats})
                set(_t ParamClass552_LightEngaged_${_kind}_${_out}_${_form}_${_fmt})
                add_test(NAME ${_t}
                    COMMAND test_render_compare $<TARGET_FILE:orender> differ
                        ${_pc552_run}/${_name}-${_fmt}.rib ${_name}-${_fmt}.tif
                        ${_pc552_run}/pc552_${_kind}_${_out}_none-${_fmt}.rib pc552_${_kind}_${_out}_none-${_fmt}.tif
                    WORKING_DIRECTORY ${_pc552_run})
                set_tests_properties(${_t} PROPERTIES TIMEOUT 120 LABELS "param_class552;shading_parity" DEPENDS orender
                    RESOURCE_LOCK param_class552_scratch ENVIRONMENT "${_pc552_env}")
            endforeach()
        endforeach()
    endforeach()
endforeach()
