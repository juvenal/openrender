# GitHub #561: texture() and environment() take "sblur" and "tblur" (RISpec 3.2 Table 15.1), as shadow() does (spec 060). A given "sblur" or "tblur" replaces "blur" for its
# direction, otherwise "blur" applies. The probes render stripes that vary in s alone or in t alone into a float TIFF (a plain TIFF is a regular texture: its blur is a jitter
# of each sample) and look the file up with each option set, on .rslo and .slo:
#  * TextureBlur561_<hider>_<fmt>_Sblur<axis>, _Tblur<axis>   a wide "sblur" (or "tblur") differs from its 0.0001 twin (the same samples) on the stripes of its own direction and is equal to it on the other
#  * TextureBlur561_<hider>_<fmt>_AllEqualsBlur<axis>  blur = sblur = tblur = 0.1 is byte for byte the image of "blur" 0.1 alone (the old arithmetic, draws included)
#  * TextureBlur561_<hider>_<fmt>_SblurOverridesBlur<axis> sblur 0 with blur 0.1 blurs t only
#  * TextureBlur561_<hider>_FormatsAgree             the .rslo and .slo images of an sblur lookup are equal
#  * TextureBlur561_EnvironmentBinds_<kind>          environment() accepts both names on a lat-long and on a cube map (no "Unknown parameter")
# The shaders live in tests/texture_blur561, never in shaders/ or tests/shaders/probes/, so the 138-shader checks do not move.

set(TB561_DIR ${CMAKE_BINARY_DIR}/tests/texture_blur561)
file(MAKE_DIRECTORY ${TB561_DIR}/rslo ${TB561_DIR}/slo ${TB561_DIR}/scenes ${TB561_DIR}/scratch)

set(_tb561_sl tb561_src tb561_probe tb561_env)
set(_tb561_formats rslo)
if(OPENRENDER_HAVE_LLVM)
    list(APPEND _tb561_formats slo)
endif()

set(_tb561_outputs "")
foreach(_fmt ${_tb561_formats})
    set(_jit "")
    if("${_fmt}" STREQUAL "slo")
        set(_jit -DJIT=ON)
    endif()
    foreach(_n ${_tb561_sl})
        set(_sl ${CMAKE_CURRENT_SOURCE_DIR}/shaders/${_n}.sl)
        add_custom_command(
            OUTPUT ${TB561_DIR}/${_fmt}/${_n}.${_fmt}
            COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${_sl} -DOUT=${TB561_DIR}/${_fmt}/${_n}.${_fmt}
                    -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes ${_jit} -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
            DEPENDS ${_sl} oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
            WORKING_DIRECTORY ${TB561_DIR}/${_fmt}
            COMMENT ""
            VERBATIM)
        list(APPEND _tb561_outputs ${TB561_DIR}/${_fmt}/${_n}.${_fmt})
    endforeach()
endforeach()
add_custom_target(texture_blur561_shaders ALL DEPENDS ${_tb561_outputs})
add_dependencies(texture_blur561_shaders openrender_shaders)

# tb561_scene(<case> <hider> <format> <axis> <blur> <sblur> <tblur> [<shader>]) writes the scene and returns its name in TB561_LAST
function(tb561_scene CASE HIDER FMT AXIS B SB TB)
    set(_shader tb561_probe)
    if(ARGC GREATER 7)
        set(_shader ${ARGV7})
    endif()
    set(_name TB561_${CASE}_${HIDER}_${FMT})
    file(READ ${CMAKE_CURRENT_SOURCE_DIR}/scene.rib.in _rib)
    string(REPLACE "@NAME@" "${_name}" _rib "${_rib}")
    string(REPLACE "@HIDER@" "${HIDER}" _rib "${_rib}")
    string(REPLACE "@FORMAT@" "${FMT}" _rib "${_rib}")
    string(REPLACE "@SHADER@" "${_shader}" _rib "${_rib}")
    string(REPLACE "@B@" "${B}" _rib "${_rib}")
    string(REPLACE "@SB@" "${SB}" _rib "${_rib}")
    string(REPLACE "@TB@" "${TB}" _rib "${_rib}")
    string(REPLACE "@AXIS@" "${AXIS}" _rib "${_rib}")
    file(WRITE ${TB561_DIR}/scenes/${_name}.rib "${_rib}")
    set(TB561_LAST ${_name} PARENT_SCOPE)
endfunction()

function(tb561_env_for FMT OUT)
    set(${OUT} "SHADERS=${TB561_DIR}/${FMT}:${OPENRENDER_TEST_SHADERPATH};ORENDERHOME=${CMAKE_BINARY_DIR}/tests/visual/_home;DISPLAYS=$<TARGET_FILE_DIR:file>:$<TARGET_FILE_DIR:rgbe>:$<TARGET_FILE_DIR:framebuffer>;GEOMETRIES=${CMAKE_SOURCE_DIR}/geometry" PARENT_SCOPE)
endfunction()

# tb561_pair(<test> <equal|differ> <format> <scene A> <scene B>)
function(tb561_pair TEST MODE FMT A B)
    tb561_env_for(${FMT} _env)
    file(MAKE_DIRECTORY ${TB561_DIR}/scratch/${TEST})
    add_test(NAME ${TEST}
        COMMAND test_pixel_pair ${MODE} $<TARGET_FILE:orender> ${TB561_DIR}/scenes/${A}.rib ${A}.tif ${TB561_DIR}/scenes/${B}.rib ${B}.tif
        WORKING_DIRECTORY ${TB561_DIR}/scratch/${TEST})
    set_tests_properties(${TEST} PROPERTIES TIMEOUT 120 LABELS "texture_blur561;shading_parity" DEPENDS orender ENVIRONMENT "${_env}")
endfunction()

foreach(_h reyes raytrace)
    foreach(_f ${_tb561_formats})
        foreach(_axis 0 1)
            tb561_scene(blur${_axis} ${_h} ${_f} ${_axis} 0.1 -1 -1)
            set(_blur ${TB561_LAST})
            tb561_scene(s${_axis} ${_h} ${_f} ${_axis} 0 0.1 -1)
            set(_s ${TB561_LAST})
            tb561_scene(t${_axis} ${_h} ${_f} ${_axis} 0 -1 0.1)
            set(_t ${TB561_LAST})
            tb561_scene(all${_axis} ${_h} ${_f} ${_axis} 0.1 0.1 0.1)
            set(_all ${TB561_LAST})
            tb561_scene(over${_axis} ${_h} ${_f} ${_axis} 0.1 0 -1)
            set(_over ${TB561_LAST})
            tb561_scene(ssmall${_axis} ${_h} ${_f} ${_axis} 0 0.0001 -1)
            set(_ssmall ${TB561_LAST})
            tb561_scene(tsmall${_axis} ${_h} ${_f} ${_axis} 0 -1 0.0001)
            set(_tsmall ${TB561_LAST})
            # The stripes of axis 0 vary in s, those of axis 1 in t. The small-width twin of a mode draws the same samples, so an image equal to it was not blurred
            # by the wide value: "sblur" blurs s stripes and leaves t stripes alone, "tblur" the reverse
            if(_axis EQUAL 0)
                set(_sm differ)
                set(_tm equal)
            else()
                set(_sm equal)
                set(_tm differ)
            endif()
            tb561_pair(TextureBlur561_${_h}_${_f}_Sblur${_axis} ${_sm} ${_f} ${_s} ${_ssmall})
            tb561_pair(TextureBlur561_${_h}_${_f}_Tblur${_axis} ${_tm} ${_f} ${_t} ${_tsmall})
            tb561_pair(TextureBlur561_${_h}_${_f}_AllEqualsBlur${_axis} equal ${_f} ${_blur} ${_all})
            tb561_pair(TextureBlur561_${_h}_${_f}_SblurOverridesBlur${_axis} equal ${_f} ${_over} ${_t})
        endforeach()
    endforeach()
endforeach()

if(OPENRENDER_HAVE_LLVM)
    foreach(_h reyes raytrace)
        tb561_scene(s0 ${_h} rslo 0 0 0.1 -1)
        set(_a ${TB561_LAST})
        tb561_scene(s0 ${_h} slo 0 0 0.1 -1)
        set(_b ${TB561_LAST})
        tb561_pair(TextureBlur561_${_h}_FormatsAgree equal slo ${_a} ${_b})
    endforeach()
endif()

# environment() binds "sblur" and "tblur" on a lat-long and on a cube map made from the stripes image: the scene's output holds no "Unknown parameter"
foreach(_kind latlong cube)
    tb561_scene(env${_kind} reyes rslo 0 0.05 0.05 0.02 tb561_env)
    set(_envscene ${TB561_LAST})
    file(READ ${TB561_DIR}/scenes/${_envscene}.rib _rib)
    if("${_kind}" STREQUAL "latlong")
        set(_make "MakeLatLongEnvironment \"${_envscene}_src.tif\" \"${_envscene}.env\" \"box\" 1 1")
    else()
        set(_s "\"${_envscene}_src.tif\"")
        set(_make "MakeCubeFaceEnvironment ${_s} ${_s} ${_s} ${_s} ${_s} ${_s} \"${_envscene}.env\" 90 \"box\" 1 1")
    endif()
    string(REPLACE "Format 32 32 1" "${_make}\nFormat 32 32 1" _rib "${_rib}")
    string(REPLACE "[\"${_envscene}_src.tif\"] \"uniform float b\"" "[\"${_envscene}.env\"] \"uniform float b\"" _rib "${_rib}")
    file(WRITE ${TB561_DIR}/scenes/${_envscene}.rib "${_rib}")
    tb561_env_for(rslo _env)
    file(MAKE_DIRECTORY ${TB561_DIR}/scratch/${_envscene})
    add_test(NAME TextureBlur561_EnvironmentBinds_${_kind}
        COMMAND test_pixel_pair count $<TARGET_FILE:orender> ${TB561_DIR}/scenes/${_envscene}.rib ${_envscene}.tif "Unknown parameter" 0 "Failed open" 0
        WORKING_DIRECTORY ${TB561_DIR}/scratch/${_envscene})
    set_tests_properties(TextureBlur561_EnvironmentBinds_${_kind} PROPERTIES TIMEOUT 120 LABELS "texture_blur561;shading_parity" DEPENDS orender ENVIRONMENT "${_env}")
endforeach()
