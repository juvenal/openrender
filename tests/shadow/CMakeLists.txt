# Spec 060 (one traced shadow() for every shader type, GitHub #286): the suite of its probes, as spec 034's tests/networks/ is for patterns.
#
# Everything the spec's scenes need lives here: the test shaders (tests/shadow/shaders/), compiled into the build tree for both formats, and
# the generated scenes (tests/shadow/scenes/*.rib, written with their expected pixels by specs/060-shadow-consistency/tools/gen_scenes.py,
# which also writes shadow276-probes.cmake). Nothing is added to shaders/ or tests/shaders/probes/, so the 137-shader set, its references and
# Shaders_BytesUnchanged do not change (research R14).
#
# The shaders are compiled into one directory per format, ${CMAKE_BINARY_DIR}/tests/shadow/shaders/<dir>, that holds every shader in one
# format only; a test puts its directory first on SHADERS:
#   rslo            every shader as .rslo        (the scenes whose name ends in _rslo)
#   slo             every shader as .slo         (the scenes whose name ends in _slo, which say Option "shaderformat" "default" ["slo"])
#   mix-slolight    the lights as .slo, the receivers as .rslo
#   mix-rslolight   the lights as .rslo, the receivers as .slo
# A shader name is in one format only in a test's directory: the first format loaded for a name serves every later request in the
# process (gotcha 40, GitHub #167), and a per-test directory is the way to put a LightSource and a Surface in different formats.
#
# Red-first (Principle III, maintainer decision D1): a test that is red on the production code of its phase is registered behind
# OPENRENDER_060_RED_TESTS (tests/CMakeLists.txt) until the phase that makes it green removes its family from SHADOW_GUARDED_FAMILIES
# below; the option is ON only in a red-evidence configure. The option and this list are deleted at the end of the spec (T138).

set(SHADOW_DIR ${CMAKE_BINARY_DIR}/tests/shadow)
set(SHADOW_SHADER_DIR ${SHADOW_DIR}/shaders)
set(SHADOW_SCRATCH ${SHADOW_DIR}/scratch)
file(MAKE_DIRECTORY ${SHADOW_SHADER_DIR} ${SHADOW_SCRATCH})

# the families of generated probes that still wait for their phase behind OPENRENDER_060_RED_TESTS: none now. The families of Phase 3 (surface, trans, offset,
# volume, area, distant, footprint, maxdepth, mix) left the list when their phase went green (T043), solarlen, solarcone and mix_solarcone with Phase 4 (T061),
# params, tracebias, sblur and four with Phase 5 (T084); deprecated with Phase 6 (T099). makeshadow and samename with Phase 8 (T125). The list and the option are deleted at T138
set(SHADOW_GUARDED_FAMILIES)

# lights, and everything else (surfaces); shadow_sumcl_surface is spec 059's (GitHub #236) receiver of tests/visual, compiled here from there
set(SHADOW_LIGHTS shadow_flat_point shadow_flat_solar shadow_solar_light shadow_offset_light shadow_footprint_light
    shadow_cone_light shadow_four_light)
set(SHADOW_RECEIVERS shadow_surface_probe shadow_surface_trans_probe shadow_sumcl_surface shadow_volume_probe shadow_volume_trace_surface
    shadow_area_probe shadow_footprint_probe shadow_cone_surface shadow_cone_twoloop shadow_cone_volume shadow_cone_volume_n
    shadow_params_probe shadow_bias_probe shadow_blur_probe shadow_blur_ctl shadow_four_probe shadow_four_map_probe shadow_deprecated_probe shadow_deprecated_twin
    shadow_samename_ab shadow_samename_ba shadow_samename_shd shadow_samename_tex)

set(_shadow_outputs "")
# shadow_compile(<directory name> <shader> <rslo|slo>)
macro(shadow_compile DIRNAME NAME FMT)
    file(MAKE_DIRECTORY ${SHADOW_SHADER_DIR}/${DIRNAME})
    set(_shadow_sl ${CMAKE_CURRENT_SOURCE_DIR}/shaders/${NAME}.sl)
    if(NOT EXISTS ${_shadow_sl})
        set(_shadow_sl ${CMAKE_SOURCE_DIR}/tests/visual/shaders/${NAME}.sl)
    endif()
    set(_shadow_jit "")
    if("${FMT}" STREQUAL "slo")
        set(_shadow_jit -DJIT=ON)
    endif()
    add_custom_command(
        OUTPUT ${SHADOW_SHADER_DIR}/${DIRNAME}/${NAME}.${FMT}
        COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${_shadow_sl}
                -DOUT=${SHADOW_SHADER_DIR}/${DIRNAME}/${NAME}.${FMT}
                -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes ${_shadow_jit}
                -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
        DEPENDS ${_shadow_sl} oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
        WORKING_DIRECTORY ${SHADOW_SHADER_DIR}/${DIRNAME}
        COMMENT ""
        VERBATIM)
    list(APPEND _shadow_outputs ${SHADOW_SHADER_DIR}/${DIRNAME}/${NAME}.${FMT})
endmacro()

foreach(_shadow_name ${SHADOW_LIGHTS} ${SHADOW_RECEIVERS})
    shadow_compile(rslo ${_shadow_name} rslo)
endforeach()
if(OPENRENDER_HAVE_LLVM)
    foreach(_shadow_name ${SHADOW_LIGHTS} ${SHADOW_RECEIVERS})
        shadow_compile(slo ${_shadow_name} slo)
    endforeach()
    foreach(_shadow_name ${SHADOW_LIGHTS})
        shadow_compile(mix-slolight ${_shadow_name} slo)
        shadow_compile(mix-rslolight ${_shadow_name} rslo)
    endforeach()
    foreach(_shadow_name ${SHADOW_RECEIVERS})
        shadow_compile(mix-slolight ${_shadow_name} rslo)
        shadow_compile(mix-rslolight ${_shadow_name} slo)
    endforeach()
endif()
add_custom_target(shadow060_shaders ALL DEPENDS ${_shadow_outputs})
add_dependencies(shadow060_shaders openrender_shaders)

# The environment of the visual suite (tests/visual/CMakeLists.txt VISUAL_ENV) with the test's shader directory first on SHADERS. ORENDERHOME is
# the visual suite's hermetic home (its .orenderrc: the search paths and the default Format and PixelSamples; every scene here sets its own).
set(SHADOW_ENV_COMMON
    "ORENDERHOME=${CMAKE_BINARY_DIR}/tests/visual/_home"
    "DISPLAYS=$<TARGET_FILE_DIR:file>:$<TARGET_FILE_DIR:rgbe>:$<TARGET_FILE_DIR:framebuffer>"
    "GEOMETRIES=${CMAKE_SOURCE_DIR}/geometry")

# shadow_register_probe(<test> <scene> <directory name> <labels> <x> <y> <tolerance> <value>...): one pixel of a float scene, read back exactly
function(shadow_register_probe TEST SCENE DIRNAME LABELS X Y TOL)
    add_test(NAME ${TEST}
        COMMAND test_pixel_probe $<TARGET_FILE:orender> ${CMAKE_CURRENT_SOURCE_DIR}/scenes/${SCENE}.rib ${SCENE}.tif ${X} ${Y} ${TOL} ${ARGN}
        WORKING_DIRECTORY ${SHADOW_SCRATCH})
    # tests that render one scene write one output file in the shared scratch directory: they run one at a time (spec 060, Phase 6: a pair or a count test of a scene
    # that a probe also reads raced it at -j4)
    set_tests_properties(${TEST} PROPERTIES TIMEOUT 120 LABELS "${LABELS}" DEPENDS orender RESOURCE_LOCK "shadow060-scene-${SCENE}"
        ENVIRONMENT "SHADERS=${SHADOW_SHADER_DIR}/${DIRNAME}:${OPENRENDER_TEST_SHADERPATH};${SHADOW_ENV_COMMON}")
    # a scene that needs the JIT would silently run the interpreter, a guaranteed pass: disabled then
    if(NOT OPENRENDER_HAVE_LLVM AND ("${SCENE}" MATCHES "_slo$" OR "${DIRNAME}" MATCHES "^(slo|mix-)"))
        set_tests_properties(${TEST} PROPERTIES DISABLED TRUE)
    endif()
endfunction()

# shadow276_probe(<family> <test> <scene> <format> <v0> <v1> <v2>): a fix/276 probe at pixel (4, 4), tolerance 1e-6 (the generated calls of
# shadow276-probes.cmake); registered only when its family is not guarded or the red option is ON
function(shadow276_probe FAMILY TEST SCENE FORMAT V0 V1 V2)
    if("${FAMILY}" IN_LIST SHADOW_GUARDED_FAMILIES AND NOT OPENRENDER_060_RED_TESTS)
        return()
    endif()
    shadow_register_probe(${TEST} ${SCENE} ${FORMAT} "visual;regression;shading_parity;shadow276" 4 4 0.000001 ${V0} ${V1} ${V2})
endfunction()
include(${CMAKE_CURRENT_SOURCE_DIR}/shadow276-probes.cmake)

# shadow060_probe(<family> <test> <scene> <directory name> <tolerance> <x> <y> <value>...): a probe of the Shadow060_* families (the generated calls of
# shadow060-probes.cmake); registered only when its family is not guarded or the red option is ON. A value list may start with --channels=i,j.
function(shadow060_probe FAMILY TEST SCENE DIRNAME TOL X Y)
    if("${FAMILY}" IN_LIST SHADOW_GUARDED_FAMILIES AND NOT OPENRENDER_060_RED_TESTS)
        return()
    endif()
    # NOERR (the last word of the list): the test also fails on "Unknown parameter" on stderr (a parameter a call refuses is an error that does not stop the render)
    set(_values ${ARGN})
    set(_noerr FALSE)
    if("NOERR" IN_LIST _values)
        list(REMOVE_ITEM _values NOERR)
        set(_noerr TRUE)
    endif()
    shadow_register_probe(${TEST} ${SCENE} ${DIRNAME} "visual;regression;shading_parity;shadow060" ${X} ${Y} ${TOL} ${_values})
    if(_noerr)
        set_tests_properties(${TEST} PROPERTIES FAIL_REGULAR_EXPRESSION "Unknown parameter")
    endif()
endfunction()

# The whole-image comparison driver (test_pixel_pair.cpp): two renders equal or different, or two channels of one render equal
add_executable(test_pixel_pair test_pixel_pair.cpp)
target_include_directories(test_pixel_pair PRIVATE ${CMAKE_SOURCE_DIR}/tests/visual)
target_link_libraries(test_pixel_pair PRIVATE TIFF::TIFF)
target_compile_features(test_pixel_pair PRIVATE cxx_std_20)

# shadow060_pair(<family> <test> <equal|differ|chan01> <scene A> <scene B or -> <directory name> [--mixed] [NOERR]): a relation between images (see test_pixel_pair.cpp)
function(shadow060_pair FAMILY TEST MODE SCENE_A SCENE_B DIRNAME)
    if("${FAMILY}" IN_LIST SHADOW_GUARDED_FAMILIES AND NOT OPENRENDER_060_RED_TESTS)
        return()
    endif()
    set(_extra ${ARGN})
    set(_noerr FALSE)
    if("NOERR" IN_LIST _extra)
        list(REMOVE_ITEM _extra NOERR)
        set(_noerr TRUE)
    endif()
    set(_scenes ${CMAKE_CURRENT_SOURCE_DIR}/scenes/${SCENE_A}.rib ${SCENE_A}.tif)
    if(NOT "${SCENE_B}" STREQUAL "-")
        list(APPEND _scenes ${CMAKE_CURRENT_SOURCE_DIR}/scenes/${SCENE_B}.rib ${SCENE_B}.tif)
    endif()
    if("${MODE}" STREQUAL "chan01")
        add_test(NAME ${TEST} COMMAND test_pixel_pair chan01 $<TARGET_FILE:orender> ${_scenes} ${_extra} WORKING_DIRECTORY ${SHADOW_SCRATCH})
    else()
        add_test(NAME ${TEST} COMMAND test_pixel_pair ${MODE} $<TARGET_FILE:orender> ${_scenes} ${_extra} WORKING_DIRECTORY ${SHADOW_SCRATCH})
    endif()
    set(_locks "shadow060-scene-${SCENE_A}")
    if(NOT "${SCENE_B}" STREQUAL "-")
        list(APPEND _locks "shadow060-scene-${SCENE_B}")
    endif()
    set_tests_properties(${TEST} PROPERTIES TIMEOUT 120 LABELS "visual;regression;shading_parity;shadow060" DEPENDS orender RESOURCE_LOCK "${_locks}"
        ENVIRONMENT "SHADERS=${SHADOW_SHADER_DIR}/${DIRNAME}:${OPENRENDER_TEST_SHADERPATH};${SHADOW_ENV_COMMON}")
    if(_noerr)
        set_tests_properties(${TEST} PROPERTIES FAIL_REGULAR_EXPRESSION "Unknown parameter")
    endif()
    if(NOT OPENRENDER_HAVE_LLVM AND "${DIRNAME}" MATCHES "^(slo|mix-)")
        set_tests_properties(${TEST} PROPERTIES DISABLED TRUE)
    endif()
endfunction()
# shadow060_count(<family> <test> <scene> <directory name> <needle> <n> [<needle> <n>...]): the scene's output holds each needle exactly n times (test_pixel_pair count)
function(shadow060_count FAMILY TEST SCENE DIRNAME)
    if("${FAMILY}" IN_LIST SHADOW_GUARDED_FAMILIES AND NOT OPENRENDER_060_RED_TESTS)
        return()
    endif()
    add_test(NAME ${TEST} COMMAND test_pixel_pair count $<TARGET_FILE:orender> ${CMAKE_CURRENT_SOURCE_DIR}/scenes/${SCENE}.rib ${SCENE}.tif ${ARGN} WORKING_DIRECTORY ${SHADOW_SCRATCH})
    set_tests_properties(${TEST} PROPERTIES TIMEOUT 120 LABELS "visual;regression;shading_parity;shadow060" DEPENDS orender RESOURCE_LOCK "shadow060-scene-${SCENE}"
        ENVIRONMENT "SHADERS=${SHADOW_SHADER_DIR}/${DIRNAME}:${OPENRENDER_TEST_SHADERPATH};${SHADOW_ENV_COMMON}")
    if(NOT OPENRENDER_HAVE_LLVM AND "${DIRNAME}" MATCHES "^(slo|mix-)")
        set_tests_properties(${TEST} PROPERTIES DISABLED TRUE)
    endif()
endfunction()
# shadow060_chaneq(<family> <test> <scene A> <channel A> <scene B> <channel B> <directory name>): channel A of scene A equals channel B of scene B at every pixel (test_pixel_pair chaneq)
function(shadow060_chaneq FAMILY TEST SCENE_A CH_A SCENE_B CH_B DIRNAME)
    if("${FAMILY}" IN_LIST SHADOW_GUARDED_FAMILIES AND NOT OPENRENDER_060_RED_TESTS)
        return()
    endif()
    add_test(NAME ${TEST} COMMAND test_pixel_pair chaneq $<TARGET_FILE:orender> ${CMAKE_CURRENT_SOURCE_DIR}/scenes/${SCENE_A}.rib ${SCENE_A}.tif ${CH_A}
                                  ${CMAKE_CURRENT_SOURCE_DIR}/scenes/${SCENE_B}.rib ${SCENE_B}.tif ${CH_B} WORKING_DIRECTORY ${SHADOW_SCRATCH})
    set_tests_properties(${TEST} PROPERTIES TIMEOUT 120 LABELS "visual;regression;shading_parity;shadow060" DEPENDS orender
        RESOURCE_LOCK "shadow060-scene-${SCENE_A};shadow060-scene-${SCENE_B}"
        ENVIRONMENT "SHADERS=${SHADOW_SHADER_DIR}/${DIRNAME}:${OPENRENDER_TEST_SHADERPATH};${SHADOW_ENV_COMMON}")
    if(NOT OPENRENDER_HAVE_LLVM AND "${DIRNAME}" MATCHES "^(slo|mix-)")
        set_tests_properties(${TEST} PROPERTIES DISABLED TRUE)
    endif()
endfunction()

# The strip copy of a TIFF for the MakeShadow scenes of Phase 8 (libtiff only: the reference the tiled read is compared with is not made by the code under test)
add_executable(tiff_strip_copy tiff_strip_copy.cpp)
target_link_libraries(tiff_strip_copy PRIVATE TIFF::TIFF)
target_compile_features(tiff_strip_copy PRIVATE cxx_std_20)

# shadow060_makeshadow(<family> <test> <tiled|suffix|refused> <scene A> <scene B or -> <depth file or -> <strip file or -> <map A> <map B or -> <map C or -> <not-an-image file or ->):
# the MakeShadow scenes of GitHub #256 and #265 (run_makeshadow.cmake describes the three kinds); every file is in the scratch directory
function(shadow060_makeshadow FAMILY TEST MODE SCENE_A SCENE_B DEPTH STRIP MAP_A MAP_B MAP_C NOTIMAGE)
    if("${FAMILY}" IN_LIST SHADOW_GUARDED_FAMILIES AND NOT OPENRENDER_060_RED_TESTS)
        return()
    endif()
    set(_scene_b "")
    set(_locks "shadow060-scene-${SCENE_A}")
    if(NOT "${SCENE_B}" STREQUAL "-")
        set(_scene_b ${CMAKE_CURRENT_SOURCE_DIR}/scenes/${SCENE_B}.rib)
        list(APPEND _locks "shadow060-scene-${SCENE_B}")
    endif()
    add_test(NAME ${TEST} COMMAND ${CMAKE_COMMAND} -DMODE=${MODE} -DORENDER=$<TARGET_FILE:orender> -DOTEXMAKE=$<TARGET_FILE:otexmake> -DSTRIPCOPY=$<TARGET_FILE:tiff_strip_copy>
                                  -DSCENE_A=${CMAKE_CURRENT_SOURCE_DIR}/scenes/${SCENE_A}.rib -DSCENE_B=${_scene_b} -DWORKDIR=${SHADOW_SCRATCH}
                                  -DDEPTH=${DEPTH} -DSTRIP=${STRIP} -DMAP_A=${MAP_A} -DMAP_B=${MAP_B} -DMAP_C=${MAP_C} -DNOTIMAGE=${NOTIMAGE}
                                  -P ${CMAKE_CURRENT_SOURCE_DIR}/run_makeshadow.cmake)
    set_tests_properties(${TEST} PROPERTIES TIMEOUT 120 LABELS "visual;regression;shadow060" DEPENDS orender RESOURCE_LOCK "${_locks}"
        ENVIRONMENT "SHADERS=${OPENRENDER_TEST_SHADERPATH};${SHADOW_ENV_COMMON}")
endfunction()
include(${CMAKE_CURRENT_SOURCE_DIR}/shadow060-probes.cmake)
