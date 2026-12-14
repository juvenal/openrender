# Spec 041 (light service): the light_service tests. Label `light_service` on every test here (ctest -L light_service), plus the
# suite label a test names (common, shading, shading_parity, determinism). Names as in specs/041-light-service/contracts/tests.md.
#
# Red-first convention (tasks.md "Conventions"), kept as specs 035 and 057 kept it: a test that cannot compile yet, or that fails until
# its code lands, is registered with the RED keyword of light_test()/light_executable(), which defines it ONLY when the option below
# is ON (default OFF), so the tree stays buildable and green at every checkpoint. Its red evidence is the build failure (or the failing
# run) of that target with the option ON: reconfigure the same build tree with -DOPENRENDER_041_RED_TESTS=ON, build the new targets,
# run them, then reconfigure with OFF. The task that makes a test green removes its RED keyword. The option is ON only in a red-evidence
# configure, never at a checkpoint.
#
# Every test runs in its own working directory (build/tests/lights/work/<ctest name>). Scratch files go through ScopedTempDir
# (tests/support/scopedTempDir.h) or that directory: no source under tests/lights names mkdtemp, mkstemp or a "/tmp path (TestTmp_NoRawTmp).
# The test shaders live in tests/lights/shaders and are build steps here: nothing is added to shaders/ or tests/shaders/probes/, so the
# 138-shader checks do not move (GitHub #290; spec 034 O-4's rule).

option(OPENRENDER_041_RED_TESTS "Spec 041: configure the light_service tests that are red until their phase (build failures are their red evidence)" OFF)

set(LT_INCLUDES
    ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/include ${CMAKE_SOURCE_DIR}/src/libshader/lights ${CMAKE_SOURCE_DIR}/src/libshader/closures
    ${CMAKE_SOURCE_DIR}/src/libshader/shading ${CMAKE_SOURCE_DIR}/src/common ${CMAKE_SOURCE_DIR}/tests
    # the in-process session tests include renderer-core, state and hider headers as tests/closures and tests/arealight do
    ${CMAKE_SOURCE_DIR}/src/ri ${CMAKE_SOURCE_DIR}/src/ri/parse ${CMAKE_SOURCE_DIR}/src/ri/state ${CMAKE_SOURCE_DIR}/src/ri/render
    ${CMAKE_SOURCE_DIR}/src/ri/hiders ${CMAKE_SOURCE_DIR}/src/ri/transport ${CMAKE_SOURCE_DIR}/src/ri/geometry
    ${CMAKE_SOURCE_DIR}/src/ri/texture ${CMAKE_SOURCE_DIR}/src/ri/output ${CMAKE_SOURCE_DIR}/src/ri/core
    ${CMAKE_SOURCE_DIR}/src/ri/dataviewer
    ${CMAKE_CURRENT_SOURCE_DIR})
set(LT_SHADER_DIR ${CMAKE_CURRENT_BINARY_DIR}/shaders)
file(MAKE_DIRECTORY ${LT_SHADER_DIR})
# A test that renders sets SHADERS to the shipped build directory, then the probes (OPENRENDER_TEST_SHADERPATH), then this suite's directory
set(LT_SHADERPATH "${OPENRENDER_TEST_SHADERPATH}:${LT_SHADER_DIR}")

find_program(LT_PYTHON NAMES python3 python)

# The harness: a static library every test executable links, built unconditionally (never behind the red guard), so a test links it
# whether or not its own registration is guarded.
add_library(light_harness STATIC lightHarness.cpp)
target_compile_features(light_harness PUBLIC cxx_std_20)
target_include_directories(light_harness PUBLIC ${LT_INCLUDES})
target_link_libraries(light_harness PUBLIC openrender_common_flags ribRender libRSLRuntime openrendercommon)
# the tests that read a header or a source (the version history, the site list) find the tree through this
target_compile_definitions(light_harness PUBLIC LT_SOURCE_DIR="${CMAKE_SOURCE_DIR}")

# light_executable(<target> [RED] <source>...): an executable that links the harness; with RED it exists only when OPENRENDER_041_RED_TESTS is ON
function(light_executable target)
    cmake_parse_arguments(ARG "RED" "" "SOURCES" ${ARGN})
    if(ARG_RED AND NOT OPENRENDER_041_RED_TESTS)
        return()
    endif()
    add_executable(${target} ${ARG_SOURCES} ${ARG_UNPARSED_ARGUMENTS})
    target_compile_features(${target} PRIVATE cxx_std_20)
    target_link_libraries(${target} PRIVATE light_harness)
    add_dependencies(${target} lights_shaders openrender_shaders)
endfunction()

# light_ctest(<ctest name> <executable> [RED] [TIMEOUT s] [LABELS l...] [ARGS a...]): registers one ctest entry of an executable
function(light_ctest name exe)
    cmake_parse_arguments(ARG "RED" "TIMEOUT" "LABELS;ARGS" ${ARGN})
    if(ARG_RED AND NOT OPENRENDER_041_RED_TESTS)
        return()
    endif()
    if(NOT ARG_TIMEOUT)
        set(ARG_TIMEOUT 120)
    endif()
    set(work ${CMAKE_CURRENT_BINARY_DIR}/work/${name})
    file(MAKE_DIRECTORY ${work})
    add_test(NAME ${name} COMMAND ${exe} ${ARG_ARGS} WORKING_DIRECTORY ${work})
    set_tests_properties(${name} PROPERTIES TIMEOUT ${ARG_TIMEOUT} LABELS "light_service;${ARG_LABELS}"
        ENVIRONMENT "SHADERS=${LT_SHADERPATH};ORENDERHOME=${CMAKE_SOURCE_DIR};DISPLAYS=$<TARGET_FILE_DIR:file>")
endfunction()

# light_test(<ctest name> SOURCES <source>... [RED] [TIMEOUT s] [LABELS l...] [ARGS a...]): one executable (test_<ctest name>) and one test
function(light_test name)
    cmake_parse_arguments(ARG "RED" "TIMEOUT" "SOURCES;LABELS;ARGS" ${ARGN})
    set(red "")
    if(ARG_RED)
        set(red RED)
    endif()
    light_executable(test_${name} ${red} SOURCES ${ARG_SOURCES})
    if(ARG_TIMEOUT)
        light_ctest(${name} test_${name} ${red} TIMEOUT ${ARG_TIMEOUT} LABELS ${ARG_LABELS} ARGS ${ARG_ARGS})
    else()
        light_ctest(${name} test_${name} ${red} LABELS ${ARG_LABELS} ARGS ${ARG_ARGS})
    endif()
endfunction()

# lt_shader(<name>): compiles tests/lights/shaders/<name>.sl into ${LT_SHADER_DIR}: <name>.rslo always, <name>.slo with the JIT (as
# cl_shader of tests/closures does). Collected in the lights_shaders target.
set_property(GLOBAL PROPERTY LT_SHADER_OUTPUTS "")
function(lt_shader name)
    set(sl ${CMAKE_CURRENT_SOURCE_DIR}/shaders/${name}.sl)
    set(outs ${LT_SHADER_DIR}/${name}.rslo)
    add_custom_command(
        OUTPUT ${LT_SHADER_DIR}/${name}.rslo
        COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${sl} -DOUT=${LT_SHADER_DIR}/${name}.rslo
                -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
        DEPENDS ${sl} oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
        WORKING_DIRECTORY ${LT_SHADER_DIR}
        COMMENT ""
        VERBATIM)
    if(OPENRENDER_HAVE_LLVM)
        add_custom_command(
            OUTPUT ${LT_SHADER_DIR}/${name}.slo
            COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${sl} -DOUT=${LT_SHADER_DIR}/${name}.slo
                    -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes -DJIT=ON -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
            DEPENDS ${sl} oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
            WORKING_DIRECTORY ${LT_SHADER_DIR}
            COMMENT ""
            VERBATIM)
        list(APPEND outs ${LT_SHADER_DIR}/${name}.slo)
    endif()
    set_property(GLOBAL APPEND PROPERTY LT_SHADER_OUTPUTS ${outs})
endfunction()

# ---------------------------------------------------------------------------------------------------------------------------------
# Phase 2: the infrastructure only (the harness, the Monte Carlo helper, the scene generator, the first shader). No test is registered yet.
# ---------------------------------------------------------------------------------------------------------------------------------

lt_shader(lt_receiver)
lt_shader(lt_time_disp)
lt_shader(lt_category_light)
foreach(_s lt_random_bound lt_bound_two lt_bound_moving lt_moving_default lt_scales lt_environment lt_time_shadow lt_solar_cone lt_solar_cone_angle lt_solar_delta lt_two_construct lt_loop lt_nocl lt_cull_all)
    lt_shader(${_s})
endforeach()

# The test-local shaders: one target the executables depend on
get_property(LT_SHADER_OUTPUTS GLOBAL PROPERTY LT_SHADER_OUTPUTS)
add_custom_target(lights_shaders DEPENDS ${LT_SHADER_OUTPUTS})

# ---------------------------------------------------------------------------------------------------------------------------------
# Phase 3 (US8, FR-006, FR-007, FR-013, FR-022, FR-023): the interface, the registry, the sites and the keys. Written red first (their red evidence is
# in validation.md "Phase 3": each target failed to build on its first missing header); T034 moved them out of the red guard, so they are registered
# unconditionally now.
# ---------------------------------------------------------------------------------------------------------------------------------

# LightRegistry_*: one program, one section per process (a registry nobody else touched). light_registry_testkind.cpp defines a kind outside the core.
light_executable(test_light_registry SOURCES test_light_registry.cpp light_registry_testkind.cpp)
foreach(section Builtins NewerMinor WrongMajor SmallTable Collision AliasCollision TestKind Rsl2Refuses)
    light_ctest(LightRegistry_${section} test_light_registry LABELS shading ARGS ${section})
endforeach()

# LightAbi_Layout: lightAbi.h as strict C17 (light_layout_c17.c) and as C++20
set_source_files_properties(light_layout_c17.c PROPERTIES COMPILE_OPTIONS "-std=c17;-Wall;-Wextra;-Wpedantic;-Werror")
light_test(LightAbi_Layout SOURCES test_light_abi_layout.cpp light_layout_c17.c LABELS shading)

# LightService_SamplingSites and LightService_SubpathKeys: the call sites of sampling.h and the keyed helpers of lightKeys.h
light_executable(test_light_sites SOURCES test_light_sites.cpp)
light_ctest(LightService_SamplingSites test_light_sites LABELS common ARGS Sites)
light_ctest(LightService_SubpathKeys test_light_sites LABELS common ARGS SubpathKeys)

# LightService_NoServicesStep: green on arrival (kRendererServicesVersion is 2.9.0); its evidence is the mutation of tasks.md T035
light_test(LightService_NoServicesStep SOURCES test_light_no_services_step.cpp LABELS shading)

# ---------------------------------------------------------------------------------------------------------------------------------
# Phase 4 (US1, US4 analytic part; FR-009, FR-010, FR-012, SC-001, SC-002, SC-005): the six analytic kinds, direct and emission, no renderer. Registered with
# until T048 moves them out of the guard: they build against the stubs of Phase 3 and fail by assertion until the math of tasks.md Phase 4 is written.
# ---------------------------------------------------------------------------------------------------------------------------------
set(LT_KIND_TIMEOUT 300)

light_executable(test_kind_rect SOURCES test_kind_rect.cpp)
foreach(section Irradiance PdfIntegral PdfAgreement Behind Degenerate Parallelogram)
    light_ctest(LightKind_Rect_${section} test_kind_rect TIMEOUT ${LT_KIND_TIMEOUT} LABELS shading ARGS ${section})
endforeach()

light_executable(test_kind_sphere SOURCES test_kind_sphere.cpp)
foreach(section OutsideIrradiance Inside PdfIntegral PdfAgreement ZeroRadius)
    light_ctest(LightKind_Sphere_${section} test_kind_sphere TIMEOUT ${LT_KIND_TIMEOUT} LABELS shading ARGS ${section})
endforeach()

light_executable(test_kind_environment SOURCES test_kind_environment.cpp)
foreach(section Irradiance PdfIntegral Distance)
    light_ctest(LightKind_Environment_${section} test_kind_environment TIMEOUT ${LT_KIND_TIMEOUT} LABELS shading ARGS ${section})
endforeach()

light_executable(test_kind_delta SOURCES test_kind_delta.cpp)
foreach(kind Point Spot Distant)
    light_ctest(LightKind_${kind}_ClosedForm test_kind_delta TIMEOUT ${LT_KIND_TIMEOUT} LABELS shading ARGS ${kind})
endforeach()

light_executable(test_kind_emission_power SOURCES test_kind_emission_power.cpp)
foreach(kind Point Spot Distant Rect Sphere Environment)
    light_ctest(LightKind_${kind}_EmittedPower test_kind_emission_power TIMEOUT ${LT_KIND_TIMEOUT} LABELS shading ARGS ${kind})
endforeach()

# LightKind_Params: light-abi.md rule 5 (unknown parameter, wrong type, wrong count, out of range) for the six analytic kinds
light_test(LightKind_Params SOURCES test_kind_params.cpp TIMEOUT ${LT_KIND_TIMEOUT} LABELS shading)

# LightKind_Finite: light-abi.md rule 3 (no NaN or infinity) for the sphere's cone density at R / d down to 1e-12 and for a spot whose cone is wider than pi / 2.
# Written red first (validation.md "Phase 5 opening"); the two fixes are in lightSampling.cpp and analyticLights.cpp, so it is registered unconditionally.
light_test(LightKind_Finite SOURCES test_kind_finite.cpp TIMEOUT ${LT_KIND_TIMEOUT} LABELS shading)

# ---------------------------------------------------------------------------------------------------------------------------------
# Phase 5 (US1 selection, US4 frame set, US6, US7, US8; FR-001, FR-008, FR-013, FR-023, FR-025, FR-027): the service core, the frame, the seam and the
# installation. Registered with (compile-red: no CLightService, LightFrame or seam yet) until T066 moves them out of the guard. The SessionCounts
# program uses none of the service API: it builds and passes on the starting tree, so it is registered unconditionally.
# ---------------------------------------------------------------------------------------------------------------------------------

# the integrator doubles of tests/unit/registry (the pair check refuses "double-needs-missing"): compiled into the programs that render lt-frames-refused.rib
set(LT_REGISTRY_DOUBLES ${CMAKE_SOURCE_DIR}/tests/unit/registry/integrator_doubles.cpp)

light_executable(test_service_selection SOURCES test_service_selection.cpp)
foreach(section Uniform Weights AllZero NeverAmbientOrCone)
    light_ctest(LightService_Selection_${section} test_service_selection LABELS shading ARGS ${section})
endforeach()

light_test(LightService_Eligibility_NoState SOURCES test_service_eligibility_nostate.cpp LABELS shading)
light_test(LightService_Purity SOURCES test_service_purity.cpp TIMEOUT 300 LABELS shading)

light_executable(test_service_frame_lights SOURCES test_service_frame_lights.cpp ${LT_REGISTRY_DOUBLES})
if(TARGET test_service_frame_lights)
    target_include_directories(test_service_frame_lights PRIVATE ${CMAKE_SOURCE_DIR}/tests/unit/registry)
endif()
foreach(section MultiFrame SessionLight Fields)
    light_ctest(LightService_FrameLights_${section} test_service_frame_lights TIMEOUT 300 LABELS shading ARGS ${section})
endforeach()

light_executable(test_service_session_counts SOURCES test_service_session_counts.cpp ${LT_REGISTRY_DOUBLES})
target_include_directories(test_service_session_counts PRIVATE ${CMAKE_SOURCE_DIR}/tests/unit/registry)
foreach(section frames nowend refused)
    light_ctest(LightService_SessionCounts_${section} test_service_session_counts TIMEOUT 300 LABELS shading ARGS ${section})
endforeach()

light_test(LightService_NoRibRoute SOURCES test_service_no_rib_route.cpp LABELS shading)
light_test(LightRegistry_Rsl2ServiceNotWired SOURCES test_light_rsl2_service.cpp LABELS shading)
light_test(LightRegistry_TestKindSampled SOURCES test_light_testkind_service.cpp light_registry_testkind.cpp LABELS shading)

# LightService_Reference_{cells,hits}: referenceFromState's P, Ns, cosAngle and shutter fractions (the Phase 5 review: it read Ps and the range-corrected time)
light_executable(test_service_reference SOURCES test_service_reference.cpp)
foreach(section cells hits)
    light_ctest(LightService_Reference_${section} test_service_reference TIMEOUT 300 LABELS shading ARGS ${section})
endforeach()

# ---------------------------------------------------------------------------------------------------------------------------------
# Phase 6 (US7, FR-008): the category rule the service's eligibleLights and iterateLights share. Written red first (validation.md "Phase 6": Category and
# CategoryInverted failed by assertion on Phase 5's placeholder filter, the other two passed on arrival); T072 moved it out of the red guard, so it is registered unconditionally.
# ---------------------------------------------------------------------------------------------------------------------------------
light_executable(test_service_eligibility SOURCES test_service_eligibility.cpp)
foreach(section Category CategoryInverted CategoryZero IlluminateOff)
    light_ctest(LightService_Eligibility_${section} test_service_eligibility TIMEOUT 300 LABELS shading ARGS ${section})
endforeach()

# ---------------------------------------------------------------------------------------------------------------------------------
# Phase 7 (US2 groundwork; FR-014, FR-016, FR-021): the load-time visibility evidence (CShader::lightVisibilityEvidence) and the cone marker (CShadedLight::cone).
# Written red first (validation.md "Phase 7": both programs failed to build on the missing fields); T085 moved them out of the red guard, so they are registered
# unconditionally. The `slo` runs need the JIT. `LightAdapter_ConeMarker-sources` scans the seven `distant` writes of the sources for a `cone` write beside each.
# ---------------------------------------------------------------------------------------------------------------------------------
set(LT_P7_FORMATS rslo)
if(OPENRENDER_HAVE_LLVM)
    list(APPEND LT_P7_FORMATS slo)
endif()
light_executable(test_adapter_classification SOURCES test_adapter_classification.cpp)
light_executable(test_adapter_cone_marker SOURCES test_adapter_cone_marker.cpp)
foreach(fmt ${LT_P7_FORMATS})
    light_ctest(LightAdapter_SelfShadowingClassification-${fmt} test_adapter_classification TIMEOUT 300 LABELS shading ARGS ${fmt})
    light_ctest(LightAdapter_ConeMarker-${fmt} test_adapter_cone_marker TIMEOUT 300 LABELS shading ARGS ${fmt})
endforeach()
light_ctest(LightAdapter_ConeMarker-sources test_adapter_cone_marker LABELS shading ARGS sources)

# ---------------------------------------------------------------------------------------------------------------------------------
# Phase 8 (US2; FR-014 to FR-018, FR-021, SC-004): the classic adapter. Written red first (validation.md "Phase 8": they built and failed by assertion while the classic kind
# answered UNSUPPORTED); T098 moved them out of the red guard, so they are registered unconditionally. The `slo` runs need the JIT.
# ---------------------------------------------------------------------------------------------------------------------------------
set(LT_P8_FORMATS rslo)
if(OPENRENDER_HAVE_LLVM)
    list(APPEND LT_P8_FORMATS slo)
endif()
set(LT_P8_SHIPPED arealight distantlight finite mtorDirectionalLight rayarea raypoint pointlight quadlight raydistant shadowdistant shadowspot shadowpoint shadowarea spherelight
                  spotlight windowlight uberlight)
light_executable(test_adapter_equals SOURCES test_adapter_equals.cpp)
foreach(shader ${LT_P8_SHIPPED})
    foreach(fmt ${LT_P8_FORMATS})
        light_ctest(LightAdapter_Equals_${shader}-${fmt} test_adapter_equals TIMEOUT 300 LABELS shading ARGS ${shader} ${fmt})
    endforeach()
endforeach()
light_executable(test_adapter_culled SOURCES test_adapter_culled.cpp)
light_ctest(LightAdapter_Culled test_adapter_culled LABELS shading)
light_executable(test_adapter_scales SOURCES test_adapter_scales.cpp)
light_ctest(LightAdapter_CategoryAndScales test_adapter_scales LABELS shading)
light_executable(test_adapter_moving SOURCES test_adapter_moving.cpp)
foreach(fmt ${LT_P8_FORMATS})
    light_ctest(LightAdapter_MovingDefaults-${fmt} test_adapter_moving TIMEOUT 300 LABELS "shading;shading_parity" ARGS ${fmt})
endforeach()
light_executable(test_adapter_gate SOURCES test_adapter_gate.cpp)
light_ctest(LightAdapter_ClosuresGate test_adapter_gate LABELS "shading;closuremode")
light_executable(test_adapter_state_restored SOURCES test_adapter_state_restored.cpp)
light_ctest(LightAdapter_StateRestored test_adapter_state_restored LABELS shading)
light_executable(test_adapter_classes SOURCES test_adapter_classes.cpp)
light_ctest(LightAdapter_Classes test_adapter_classes LABELS shading ARGS classes)
light_ctest(LightAdapter_EmissionUnsupported test_adapter_classes LABELS shading ARGS emission)
light_executable(test_kind_agrees_with_shipped SOURCES test_kind_agrees_with_shipped.cpp)
foreach(k Point Spot Distant)
    light_ctest(LightKind_${k}_AgreesWithShipped test_kind_agrees_with_shipped LABELS shading ARGS ${k})
endforeach()

# ---------------------------------------------------------------------------------------------------------------------------------
# Phase 9 (US3, US1-5; FR-011, FR-019, FR-020, SC-003): the bound classic light's direct sample and the mesh kind. Registered with until T112 moves them out of the guard: they build
# (the service API exists since Phase 5) and fail by assertion, because the bound light is listed as not wired and the mesh kind answers UNSUPPORTED. The `slo` runs need the JIT.
# ---------------------------------------------------------------------------------------------------------------------------------
set(LT_P9_FORMATS rslo)
if(OPENRENDER_HAVE_LLVM)
    list(APPEND LT_P9_FORMATS slo)
endif()
light_executable(test_bound_irradiance SOURCES test_bound_irradiance.cpp)
foreach(shape quad disk)
    foreach(fmt ${LT_P9_FORMATS})
        foreach(hider reyes zbuffer raytrace)
            light_ctest(LightBound_Irradiance_${shape}-${fmt}-${hider} test_bound_irradiance TIMEOUT 900 LABELS "shading;shading_parity" ARGS ${shape} ${fmt} ${hider})
        endforeach()
    endforeach()
endforeach()
light_executable(test_bound_measure SOURCES test_bound_measure.cpp)
foreach(fmt ${LT_P9_FORMATS})
    light_ctest(LightBound_Measure-${fmt} test_bound_measure TIMEOUT 300 LABELS shading ARGS measure ${fmt})
    light_ctest(LightBound_NoEmitter-${fmt} test_bound_measure TIMEOUT 300 LABELS shading ARGS noemitter ${fmt})
    light_ctest(LightBound_MixedScene-${fmt} test_bound_measure TIMEOUT 300 LABELS shading ARGS mixed ${fmt})
    light_ctest(LightBound_SelfSkip-${fmt} test_bound_measure TIMEOUT 300 LABELS shading ARGS selfskip ${fmt})
    light_ctest(LightBound_Off-${fmt} test_bound_measure TIMEOUT 300 LABELS shading ARGS off ${fmt})
endforeach()
light_executable(test_bound_moving_default SOURCES test_bound_moving_default.cpp)
foreach(fmt ${LT_P9_FORMATS})
    light_ctest(LightBound_MovingDefault294-${fmt} test_bound_moving_default TIMEOUT 300 LABELS "shading;shading_parity" ARGS ${fmt})
endforeach()
light_executable(test_bound_emitter_motion SOURCES test_bound_emitter_motion.cpp)
light_ctest(LightBound_EmitterMotion-rslo test_bound_emitter_motion TIMEOUT 300 LABELS shading ARGS rslo)
light_executable(test_kind_mesh SOURCES test_kind_mesh.cpp)
foreach(section SolidAngleConversion DensityAgainstDraws PdfAgreement NoSampler NoEmitters AreaProportional DensityOnScene)
    light_ctest(LightKind_Mesh_${section} test_kind_mesh TIMEOUT 600 LABELS shading ARGS ${section})
endforeach()
light_executable(test_service_stale_list SOURCES test_service_stale_list.cpp)
foreach(fmt ${LT_P9_FORMATS})
    light_ctest(LightService_EligibleLights_OtherBatch-${fmt} test_service_stale_list TIMEOUT 300 LABELS shading ARGS ${fmt})
endforeach()

# The bound light's sample carries the sum of its entries (Phase 9 follow-up): serviceSampleBoundLight sums the entries that keep the point
light_executable(test_bound_two SOURCES test_bound_two.cpp)
foreach(fmt ${LT_P9_FORMATS})
    light_ctest(LightBound_TwoConstructs-${fmt} test_bound_two TIMEOUT 300 LABELS "shading;shading_parity" ARGS ${fmt})
endforeach()

# ---------------------------------------------------------------------------------------------------------------------------------
# Phase 10 (US4; FR-002, FR-019, SC-005, decisions 3 and 9): the bound light's emission, inside or outside a shading call, and the mesh kind's emission (T118 to T120 implement it: no
# longer behind the red guard).
# ---------------------------------------------------------------------------------------------------------------------------------
light_executable(test_bound_emitted_power SOURCES test_bound_emitted_power.cpp)
light_executable(test_bound_emission_density SOURCES test_bound_emission_density.cpp)
light_executable(test_bound_emission_outside_shading SOURCES test_bound_emission_outside_shading.cpp)
light_executable(test_bound_emission_selection SOURCES test_bound_emission_selection.cpp)
foreach(fmt ${LT_P9_FORMATS})
    light_ctest(LightBound_EmittedPower-${fmt} test_bound_emitted_power TIMEOUT 300 LABELS shading ARGS ${fmt})
    light_ctest(LightBound_EmissionDensity-${fmt} test_bound_emission_density TIMEOUT 300 LABELS shading ARGS ${fmt})
    light_ctest(LightBound_EmittedPower_TwoConstructs-${fmt} test_bound_emitted_power TIMEOUT 300 LABELS shading ARGS ${fmt} two)
    light_ctest(LightBound_EmissionSelection-${fmt} test_bound_emission_selection TIMEOUT 300 LABELS shading ARGS ${fmt})
    light_ctest(LightBound_EmissionOutsideShading-${fmt} test_bound_emission_outside_shading TIMEOUT 600 LABELS shading ARGS ${fmt})
endforeach()
foreach(section EmittedPower EmissionDensity EmissionNoSampler EmissionNoEmitters)
    light_ctest(LightKind_Mesh_${section} test_kind_mesh TIMEOUT 600 LABELS shading ARGS ${section})
endforeach()

# ---------------------------------------------------------------------------------------------------------------------------------
# Phase 11 (US5; FR-021, SC-007): visibility (T128 implements it: no longer behind the red guard). LightBound_EmissionBatchKey is Phase 10's follow-up (the batch key of an emission run is the light's alone).
# ---------------------------------------------------------------------------------------------------------------------------------
light_executable(test_visibility_contract SOURCES test_visibility_contract.cpp)
light_ctest(LightVisibility_ExactNeverSilent test_visibility_contract LABELS shading)
light_executable(test_visibility_render SOURCES test_visibility_render.cpp)
light_executable(test_visibility_maxdepth SOURCES test_visibility_maxdepth.cpp)
light_executable(test_bound_emission_batchkey SOURCES test_bound_emission_batchkey.cpp)
light_ctest(LightBound_EmissionBatchKey test_bound_emission_batchkey LABELS shading)
light_ctest(LightBound_EmissionBatchKey_Fixture test_bound_emission_batchkey LABELS shading ARGS fixture)
if(TEST LightBound_EmissionBatchKey_Fixture)
    set_tests_properties(LightBound_EmissionBatchKey_Fixture PROPERTIES WILL_FAIL TRUE) # the scan of the old assignment must fail
endif()
foreach(hider reyes zbuffer raytrace)
    light_ctest(LightVisibility_Exact_occluder-${hider} test_visibility_render TIMEOUT 300 LABELS "shading;shading_parity" ARGS occluder ${hider})
    light_ctest(LightVisibility_Exact_clear-${hider} test_visibility_render TIMEOUT 300 LABELS "shading;shading_parity" ARGS clear ${hider})
    light_ctest(LightVisibility_EmitterNeverBlocksItself-${hider} test_visibility_render TIMEOUT 300 LABELS shading ARGS emitter ${hider})
    foreach(fmt ${LT_P9_FORMATS})
        light_ctest(LightVisibility_SelfShadowing-${hider}-${fmt} test_visibility_render TIMEOUT 300 LABELS shading ARGS self ${hider} ${fmt})
        light_ctest(LightVisibility_SelfShadowingClear-${hider}-${fmt} test_visibility_render TIMEOUT 300 LABELS shading ARGS selfclear ${hider} ${fmt})
    endforeach()
    light_ctest(LightVisibility_MaxDepth-${hider}-limit test_visibility_maxdepth TIMEOUT 300 LABELS shading ARGS ${hider} 0)
    light_ctest(LightVisibility_MaxDepth-${hider}-below test_visibility_maxdepth TIMEOUT 300 LABELS shading ARGS ${hider} 1)
endforeach()

# ---------------------------------------------------------------------------------------------------------------------------------
# Phase 12 (US6; SC-006): the service's answers are identical at any thread count, on every camera hider. Green on arrival (no implementation): registered outside the red guard. The label
# `determinism` adds the three to the default determinism set (169 to 172).
# ---------------------------------------------------------------------------------------------------------------------------------
light_executable(test_service_thread_identity SOURCES test_service_thread_identity.cpp)
foreach(hider reyes zbuffer raytrace)
    light_ctest(LightService_ThreadIdentity_${hider} test_service_thread_identity TIMEOUT 900 LABELS "shading;determinism" ARGS ${hider} ${LT_P9_FORMATS})
endforeach()

# ---------------------------------------------------------------------------------------------------------------------------------
# Phase 13 (US9; FR-029, SC-010): the documents tell the truth. LightService_DocPaths reads developer documents only (it names no page of the documentation site).
# LightService_DocPaths_Mutation breaks each of its checks in turn in a scratch copy under the build tree and requires the check to fail with its own message.
# ---------------------------------------------------------------------------------------------------------------------------------
add_test(NAME LightService_DocPaths COMMAND ${CMAKE_COMMAND} -DSOURCE_DIR=${CMAKE_SOURCE_DIR} -P ${CMAKE_CURRENT_SOURCE_DIR}/check_doc_paths.cmake)
add_test(NAME LightService_DocPaths_Mutation COMMAND ${CMAKE_COMMAND} -DSOURCE_DIR=${CMAKE_SOURCE_DIR}
    -DSCRATCH_DIR=${CMAKE_CURRENT_BINARY_DIR}/doc_paths_mutation -P ${CMAKE_CURRENT_SOURCE_DIR}/check_doc_paths_mutation.cmake)
set_tests_properties(LightService_DocPaths LightService_DocPaths_Mutation PROPERTIES TIMEOUT 120 LABELS "light_service")
