# GitHub #536: a gather() nested in the hit block or the else block of another gather(), plain variables only, rendered as .rslo and as .slo on the raytrace
# and the reyes hider and read back at one pixel against counts worked out by hand (2 outer passes, 3 inner ones; a sheet at z = 3 that every ray along +z
# hits, or no sheet). Before the fix the nested header replaced the outer gather's bookkeeping: .rslo crashed, .slo ran one outer pass and lost the rest.
#  * NestedGather536_<case>_<hider>_<format>   the pixel probes.
# The raytrace scenes set Option "shadingrate" "camerahits" "hits" (one shading per camera hit, every point of the batch active in the hit block). With the
# default cells a grid's vertices that no camera ray needs trace no ray (GitHub #279), so point 0 of the grid is inactive inside the outer hit block, and
# gather() reads its sample count from point 0 of the varying operand (GitHub #541, a separate bug that is not fixed here): the inner gather would run with
# 0 passes for a reason that has nothing to do with nesting. The reyes scenes are unchanged.
# The test shader lives in tests/nested_gather536, never in shaders/ or tests/shaders/probes/, so the 138-shader checks do not move.

set(NESTGATHER536_DIR ${CMAKE_BINARY_DIR}/tests/nested_gather536)
file(MAKE_DIRECTORY ${NESTGATHER536_DIR}/rslo ${NESTGATHER536_DIR}/slo ${NESTGATHER536_DIR}/scenes)

set(_nestgather536_formats rslo)
if(OPENRENDER_HAVE_LLVM)
    list(APPEND _nestgather536_formats slo)
endif()

set(_nestgather536_outputs "")
foreach(_fmt ${_nestgather536_formats})
    set(_jit "")
    if("${_fmt}" STREQUAL "slo")
        set(_jit -DJIT=ON)
    endif()
    set(_sl ${CMAKE_CURRENT_SOURCE_DIR}/shaders/gnest536.sl)
    add_custom_command(
        OUTPUT ${NESTGATHER536_DIR}/${_fmt}/gnest536.${_fmt}
        COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${_sl} -DOUT=${NESTGATHER536_DIR}/${_fmt}/gnest536.${_fmt}
                -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes ${_jit} -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
        DEPENDS ${_sl} oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
        WORKING_DIRECTORY ${NESTGATHER536_DIR}/${_fmt}
        COMMENT ""
        VERBATIM)
    list(APPEND _nestgather536_outputs ${NESTGATHER536_DIR}/${_fmt}/gnest536.${_fmt})
endforeach()
add_custom_target(nestedgather536_shaders ALL DEPENDS ${_nestgather536_outputs})
add_dependencies(nestedgather536_shaders openrender_shaders)

# case: name | parameters (RIB text) | sheet | r | g | b      (Ci = see tests/nested_gather536/shaders/gnest536.sl; the pixel is (1, 1))
set(_nestgather536_cases
    "both_hit|\"float variant\" [0]|1|2|6|0"
    "both_innermiss|\"float variant\" [0] \"float idirz\" [-1]|1|2|0|6"
    "both_outermiss|\"float variant\" [0]|0|20|0|0"
    "noelse_hit|\"float variant\" [1]|1|2|6|0"
    "noelse_innermiss|\"float variant\" [1] \"float idirz\" [-1]|1|2|0|0"
    "noelse_outermiss|\"float variant\" [1]|0|0|0|0"
    "inelse_innerhit|\"float variant\" [2] \"float odirz\" [-1]|1|20|6|0"
    "inelse_innermiss|\"float variant\" [2] \"float odirz\" [-1] \"float idirz\" [-1]|1|20|0|6"
    "inelse_notrun|\"float variant\" [2]|1|2|0|0"
    "two_inner|\"float variant\" [3]|1|2|6|6"
    "three_levels|\"float variant\" [4]|1|2|6|12"
    "inner_zero|\"float variant\" [5]|1|2|0|0"
    "flat_hit|\"float variant\" [6]|1|2|0|0"
    "flat_miss|\"float variant\" [6]|0|20|0|0"
    "samples_one|\"float variant\" [0] \"float samples\" [1] \"float isamples\" [1]|1|1|1|0")

foreach(_h raytrace reyes)
    foreach(_f ${_nestgather536_formats})
        foreach(_c ${_nestgather536_cases})
            string(REPLACE "|" ";" _p "${_c}")
            list(GET _p 0 _name)
            list(GET _p 1 _params)
            list(GET _p 2 _sheet)
            list(GET _p 3 _r)
            list(GET _p 4 _g)
            list(GET _p 5 _b)
            set(_scene ${_name}_${_h}_${_f})
            set(_sheet_rib "")
            set(_hits_rib "")
            if(_h STREQUAL "raytrace")
                set(_hits_rib "Option \"shadingrate\" \"string camerahits\" [\"hits\"]\n")
            endif()
            if(_sheet)
                set(_sheet_rib "  AttributeBegin
    Attribute \"visibility\" \"int diffuse\" [1] \"int specular\" [1]
    Color 0.25 0.25 0.25
    Surface \"constant\"
    Polygon \"P\" [-30 -30 3  30 -30 3  30 30 3  -30 30 3]
  AttributeEnd")
            endif()
            file(WRITE ${NESTGATHER536_DIR}/scenes/${_scene}.rib
"##RenderMan RIB-Structure 1.0
# GitHub #536, written by tests/nested_gather536/CMakeLists.txt (do not edit).
version 3.03
Hider \"${_h}\" \"jitter\" [0]
PixelSamples 1 1
PixelFilter \"box\" 1 1
Option \"shaderformat\" \"default\" [\"${_f}\"]
${_hits_rib}Option \"limits\" \"numthreads\" [1]
Quantize \"rgba\" 0 0 0 0
Display \"${_scene}.tif\" \"file\" \"rgba\"
Format 4 4 1
Projection \"orthographic\"
Clipping 0.1 100
Translate 0 0 5
WorldBegin
  AttributeBegin
    Surface \"gnest536\" ${_params}
    Disk 0 30 360
  AttributeEnd
${_sheet_rib}
WorldEnd
")
            set(_scratch ${NESTGATHER536_DIR}/scratch/${_scene})
            file(MAKE_DIRECTORY ${_scratch})
            add_test(NAME NestedGather536_${_name}_${_h}_${_f}
                COMMAND test_pixel_probe $<TARGET_FILE:orender> ${NESTGATHER536_DIR}/scenes/${_scene}.rib ${_scene}.tif 1 1 0.000001 ${_r} ${_g} ${_b}
                WORKING_DIRECTORY ${_scratch})
            set_tests_properties(NestedGather536_${_name}_${_h}_${_f} PROPERTIES TIMEOUT 120 LABELS "nested_gather536;shading_parity" DEPENDS orender
                ENVIRONMENT "SHADERS=${NESTGATHER536_DIR}/${_f}:${OPENRENDER_TEST_SHADERPATH};ORENDERHOME=${CMAKE_BINARY_DIR}/tests/visual/_home;DISPLAYS=$<TARGET_FILE_DIR:file>:$<TARGET_FILE_DIR:rgbe>:$<TARGET_FILE_DIR:framebuffer>;GEOMETRIES=${CMAKE_SOURCE_DIR}/geometry")
        endforeach()
    endforeach()
endforeach()
