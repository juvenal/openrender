# GitHub #202: the category operand of gather() ("", "illuminance", "samplepattern", anything else). Included from CMakeLists.txt after
# gatherzero-scenes.cmake. The probes are test-only (compiled into the build tree for both formats, found through a SHADERS path that lists their
# directory first) and the scenes are written into the build tree.
#
#   GatherCategory202_<case>_<hider>_<fmt>   an 8 x 8 orthographic frame, pixel (4,4), float RGB = (hits, misses, bad): see gathercategory202_probe.sl.
#       illuminance, empty, unknown (sheet, 4 samples)   4 0 0    illuminance-nosheet   0 4 0
#       samplepattern (with or without the sheet)        0 4 0    (no ray is traced: 4 0 0 on the starting tree)
#       samplepattern-zero (0 samples)                   0 0 0
#       literal (the literal "illuminance", op_gatherHeader_v2)   4 0 0
#   GatherCategory202_Warning_<fmt>        the unknown category warns exactly once per shader
#   GatherCategory202_Identity_<hider>     samplepattern's directions are the same bytes in .rslo and .slo and at -t:1 and -t:4
#   GatherCategory202_Abi                  a literal category keeps op_gatherHeader_v2, a variable one calls op_gatherHeader_v3

set(GC202_DIR ${CMAKE_CURRENT_BINARY_DIR}/gathercategory202)
file(MAKE_DIRECTORY ${GC202_DIR})
set(_c_formats rslo)
if(OPENRENDER_HAVE_LLVM)
    list(APPEND _c_formats slo)
endif()
set(_c_outputs "")
foreach(_c_name gathercategory202_probe gathercategory202_literal)
    set(_c_sl ${CMAKE_CURRENT_SOURCE_DIR}/shaders/${_c_name}.sl)
    foreach(_c_fmt ${_c_formats})
        set(_c_jit "")
        if(_c_fmt STREQUAL "slo")
            set(_c_jit -DJIT=ON)
        endif()
        add_custom_command(
            OUTPUT ${GC202_DIR}/${_c_name}.${_c_fmt}
            COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${_c_sl} -DOUT=${GC202_DIR}/${_c_name}.${_c_fmt}
                    -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes ${_c_jit}
                    -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
            DEPENDS ${_c_sl} oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
            WORKING_DIRECTORY ${GC202_DIR}
            COMMENT ""
            VERBATIM)
        list(APPEND _c_outputs ${GC202_DIR}/${_c_name}.${_c_fmt})
    endforeach()
endforeach()
add_custom_target(gathercategory202_shaders ALL DEPENDS ${_c_outputs})
add_dependencies(gathercategory202_shaders openrender_shaders)

set(_c_env "${VISUAL_ENV}")
list(TRANSFORM _c_env REPLACE "^SHADERS=(.*)$" "SHADERS=${GC202_DIR}:\\1")

# Writes <scene>.rib: a disk under the probe shader and, optionally, a sheet at z = 3 that the rays hit
function(gc202_scene scene hider fmt shader params sheet threads)
    set(_sheet_rib "")
    if(sheet)
        set(_sheet_rib "  AttributeBegin
    Attribute \"visibility\" \"int diffuse\" [1] \"int specular\" [1]
    Color 0.25 0.25 0.25
    Surface \"constant\"
    Polygon \"P\" [-30 -30 3  30 -30 3  30 30 3  -30 30 3]
  AttributeEnd")
    endif()
    file(WRITE ${GC202_DIR}/${scene}.rib
"##RenderMan RIB-Structure 1.0
# GitHub #202, written by gathercategory-scenes.cmake.
version 3.03
Hider \"${hider}\" \"jitter\" [0]
PixelSamples 1 1
PixelFilter \"box\" 1 1
Option \"shaderformat\" \"default\" [\"${fmt}\"]
Option \"limits\" \"numthreads\" [${threads}]
Quantize \"rgba\" 0 0 0 0
Display \"${scene}.tif\" \"file\" \"rgba\"
Format 8 8 1
Projection \"orthographic\"
Clipping 0.1 100
Translate 0 0 5
WorldBegin
  AttributeBegin
    Surface \"${shader}\" ${params}
    Disk 0 30 360
  AttributeEnd
${_sheet_rib}
WorldEnd
")
endfunction()

# case: name | shader | parameters | sheet | hits | misses | bad
set(_c_cases
    "illuminance|gathercategory202_probe|\"string cat\" [\"illuminance\"]|1|4|0|0"
    "empty|gathercategory202_probe|\"string cat\" [\"\"]|1|4|0|0"
    "unknown|gathercategory202_probe|\"string cat\" [\"bogus_cat\"]|1|4|0|0"
    "illuminance-nosheet|gathercategory202_probe|\"string cat\" [\"illuminance\"]|0|0|4|0"
    "samplepattern|gathercategory202_probe|\"string cat\" [\"samplepattern\"]|1|0|4|0"
    "samplepattern-nosheet|gathercategory202_probe|\"string cat\" [\"samplepattern\"]|0|0|4|0"
    "samplepattern-wide|gathercategory202_probe|\"string cat\" [\"samplepattern\"] \"float samples\" [16] \"float cone\" [1.2]|1|0|16|0"
    "samplepattern-zero|gathercategory202_probe|\"string cat\" [\"samplepattern\"] \"float samples\" [0]|1|0|0|0"
    "literal|gathercategory202_literal||1|4|0|0")

foreach(_h raytrace reyes)
    foreach(_f ${_c_formats})
        foreach(_c ${_c_cases})
            string(REPLACE "|" ";" _p "${_c}")
            list(GET _p 0 _name)
            list(GET _p 1 _shader)
            list(GET _p 2 _params)
            list(GET _p 3 _sheet)
            list(GET _p 4 _hits)
            list(GET _p 5 _misses)
            list(GET _p 6 _bad)
            set(_scene ${_name}_${_h}_${_f})
            gc202_scene(${_scene} ${_h} ${_f} ${_shader} "${_params}" ${_sheet} 1)
            set(_scratch ${CMAKE_BINARY_DIR}/tests/visual/gathercategory202/${_scene})
            file(MAKE_DIRECTORY ${_scratch})
            add_test(NAME GatherCategory202_${_name}_${_h}_${_f}
                COMMAND test_pixel_probe $<TARGET_FILE:orender> ${GC202_DIR}/${_scene}.rib ${_scene}.tif 4 4 0.000001 ${_hits} ${_misses} ${_bad}
                WORKING_DIRECTORY ${_scratch})
            set_tests_properties(GatherCategory202_${_name}_${_h}_${_f} PROPERTIES TIMEOUT 120
                LABELS "visual;regression;shading_parity;gathercategory202" ENVIRONMENT "${_c_env}" DEPENDS orender)
        endforeach()
    endforeach()
endforeach()

# The unknown category warns once per shader: two gather() calls and 64 points are one warning (raytrace, one thread)
foreach(_f ${_c_formats})
    gc202_scene(warning_${_f} raytrace ${_f} gathercategory202_probe "\"string cat\" [\"bogus_cat\"]" 1 1)
    set(_scratch ${CMAKE_BINARY_DIR}/tests/visual/gathercategory202/warning_${_f})
    file(MAKE_DIRECTORY ${_scratch})
    add_test(NAME GatherCategory202_Warning_${_f}
        COMMAND ${CMAKE_COMMAND} -DMODE=warn -DORENDER=$<TARGET_FILE:orender> -DRIB=${GC202_DIR}/warning_${_f}.rib -DWORKDIR=${_scratch}
                -P ${CMAKE_CURRENT_SOURCE_DIR}/check_gather_category.cmake)
    set_tests_properties(GatherCategory202_Warning_${_f} PROPERTIES TIMEOUT 120
        LABELS "visual;regression;shading_parity;gathercategory202" ENVIRONMENT "${_c_env}" DEPENDS orender)
endforeach()

# samplepattern's directions: the same bytes in both formats and at one and four threads
foreach(_h raytrace reyes)
    set(_ribs "")
    set(_tifs "")
    foreach(_f ${_c_formats})
        foreach(_t 1 4)
            set(_scene identity_${_h}_${_f}_t${_t})
            gc202_scene(${_scene} ${_h} ${_f} gathercategory202_probe "\"string cat\" [\"samplepattern\"] \"float samples\" [8] \"float mode\" [1]" 0 ${_t})
            list(APPEND _ribs ${GC202_DIR}/${_scene}.rib)
            list(APPEND _tifs ${_scene}.tif)
        endforeach()
    endforeach()
    set(_scratch ${CMAKE_BINARY_DIR}/tests/visual/gathercategory202/identity_${_h})
    file(MAKE_DIRECTORY ${_scratch})
    add_test(NAME GatherCategory202_Identity_${_h}
        COMMAND ${CMAKE_COMMAND} -DMODE=identity -DORENDER=$<TARGET_FILE:orender> "-DRIBS=${_ribs}" "-DTIFS=${_tifs}" -DWORKDIR=${_scratch}
                -P ${CMAKE_CURRENT_SOURCE_DIR}/check_gather_category.cmake)
    set_tests_properties(GatherCategory202_Identity_${_h} PROPERTIES TIMEOUT 240
        LABELS "visual;regression;shading_parity;gathercategory202" ENVIRONMENT "${_c_env}" DEPENDS orender)
endforeach()

if(OPENRENDER_HAVE_LLVM)
    add_test(NAME GatherCategory202_Abi
        COMMAND ${CMAKE_COMMAND} -DMODE=abi -DSLO_V3=${GC202_DIR}/gathercategory202_probe.slo -DSLO_V2=${GC202_DIR}/gathercategory202_literal.slo
                -P ${CMAKE_CURRENT_SOURCE_DIR}/check_gather_category.cmake)
    set_tests_properties(GatherCategory202_Abi PROPERTIES TIMEOUT 60 LABELS "visual;regression;gathercategory202" DEPENDS gathercategory202_shaders)
endif()
