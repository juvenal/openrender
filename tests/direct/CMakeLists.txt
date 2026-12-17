# Spec 042 (direct integrator): the direct tests. Label `direct` on every test here (ctest -L '^direct$'), plus the part label a test names
# (direct_matrix, direct_d20, direct_mis, direct_parity) and the suite labels it shares with the older suites (shading_parity, closures,
# determinism, determinism-sweep). Names as in specs/042-direct-integrator/contracts/tests.md.
#
# Red-first convention (tasks.md "Conventions"), kept as specs 035, 041 and 057 kept it: a test that cannot compile yet, or that fails until
# its code lands, is registered with the RED keyword of direct_test()/direct_executable()/direct_ctest(), which defines it ONLY when the option
# below is ON (default OFF), so the tree stays buildable and green at every checkpoint. Its red evidence is the build failure (or the failing
# run) of that target with the option ON: reconfigure the same build tree with -DOPENRENDER_042_RED_TESTS=ON, build the new targets, run them,
# then reconfigure with OFF. The last test task of a phase removes that phase's RED keywords. The option is ON only in a red-evidence configure,
# never at a checkpoint.
#
# The cost runs (label direct-cost only, tasks.md T093) are registered only when the tree is configured with -DOPENRENDER_042_COST_TESTS=ON
# (default OFF, the way OPENRENDER_RSLCOMPILE_PACKAGE_TEST guards an opt-in suite), so no everyday, determinism or sweep command ever runs them.
#
# Every test runs in its own working directory (build/tests/direct/work/<ctest name>). Scratch files go through ScopedTempDir
# (tests/support/scopedTempDir.h) or that directory: no source under tests/direct names mkdtemp, mkstemp or a "/tmp path (TestTmp_NoRawTmp).
# The test shaders live in tests/direct/shaders and are build steps here: nothing is added to shaders/ or tests/shaders/probes/, so the
# 138-shader checks do not move (GitHub #290; spec 034 O-4's rule).

option(OPENRENDER_042_RED_TESTS "Spec 042: configure the direct tests that are red until their phase (build failures are their red evidence)" OFF)
option(OPENRENDER_042_COST_TESTS "Spec 042: configure the opt-in cost runs (label direct-cost; the gate runs and the SC-010 cost task only)" OFF)

set(DR_INCLUDES
    ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/include ${CMAKE_SOURCE_DIR}/src/libshader/lights ${CMAKE_SOURCE_DIR}/src/libshader/closures
    ${CMAKE_SOURCE_DIR}/src/libshader/shading ${CMAKE_SOURCE_DIR}/src/common ${CMAKE_SOURCE_DIR}/tests
    # spec 041's Monte Carlo helper (mcStats.h) and harness are used as they are, never copied or edited
    ${CMAKE_SOURCE_DIR}/tests/lights
    # the Bxdf tree helpers (bxdf_tree_support.h, test_support.h) of spec 035, used as they are
    ${CMAKE_SOURCE_DIR}/tests/closures
    # the in-process session tests include renderer-core, state and hider headers as tests/closures and tests/lights do
    ${CMAKE_SOURCE_DIR}/src/ri ${CMAKE_SOURCE_DIR}/src/ri/parse ${CMAKE_SOURCE_DIR}/src/ri/state ${CMAKE_SOURCE_DIR}/src/ri/render
    ${CMAKE_SOURCE_DIR}/src/ri/hiders ${CMAKE_SOURCE_DIR}/src/ri/transport ${CMAKE_SOURCE_DIR}/src/ri/geometry
    ${CMAKE_SOURCE_DIR}/src/ri/texture ${CMAKE_SOURCE_DIR}/src/ri/output ${CMAKE_SOURCE_DIR}/src/ri/core
    ${CMAKE_SOURCE_DIR}/src/ri/dataviewer
    ${CMAKE_CURRENT_SOURCE_DIR})
set(DR_SHADER_DIR ${CMAKE_CURRENT_BINARY_DIR}/shaders)
file(MAKE_DIRECTORY ${DR_SHADER_DIR})
# A test that renders sets SHADERS to the shipped build directory, then the probes (OPENRENDER_TEST_SHADERPATH), then this suite's directory
set(DR_SHADERPATH "${OPENRENDER_TEST_SHADERPATH}:${DR_SHADER_DIR}")

# The harness: a static library every test executable links, built unconditionally (never behind the red guard), so a test links it whether or
# not its own registration is guarded. It adds the direct tests' own helpers to spec 041's light_harness (session, recorder, checks, the
# per-hider and -t:N selection), which it links.
add_library(direct_harness STATIC directHarness.cpp)
target_compile_features(direct_harness PUBLIC cxx_std_20)
target_include_directories(direct_harness PUBLIC ${DR_INCLUDES})
target_link_libraries(direct_harness PUBLIC light_harness openrender_common_flags ribRender libRSLRuntime openrendercommon)
# the tests that read a header, a source or a scene (the site list, the version history) find the tree through this
target_compile_definitions(direct_harness PUBLIC DR_SOURCE_DIR="${CMAKE_SOURCE_DIR}")

# direct_executable(<target> [RED] <source>...): an executable that links the harness; with RED it exists only when OPENRENDER_042_RED_TESTS is ON
function(direct_executable target)
    cmake_parse_arguments(ARG "RED" "" "SOURCES" ${ARGN})
    if(ARG_RED AND NOT OPENRENDER_042_RED_TESTS)
        return()
    endif()
    add_executable(${target} ${ARG_SOURCES} ${ARG_UNPARSED_ARGUMENTS})
    target_compile_features(${target} PRIVATE cxx_std_20)
    target_link_libraries(${target} PRIVATE direct_harness)
    add_dependencies(${target} direct_shaders openrender_shaders)
endfunction()

# direct_ctest(<ctest name> <executable> [RED] [TIMEOUT s] [LABELS l...] [ARGS a...]): registers one ctest entry of an executable. Every test
# carries `direct`; LABELS adds the part and suite labels.
function(direct_ctest name exe)
    cmake_parse_arguments(ARG "RED" "TIMEOUT" "LABELS;ARGS" ${ARGN})
    if(ARG_RED AND NOT OPENRENDER_042_RED_TESTS)
        return()
    endif()
    if(NOT ARG_TIMEOUT)
        set(ARG_TIMEOUT 120)
    endif()
    set(work ${CMAKE_CURRENT_BINARY_DIR}/work/${name})
    file(MAKE_DIRECTORY ${work})
    add_test(NAME ${name} COMMAND ${exe} ${ARG_ARGS} WORKING_DIRECTORY ${work})
    set_tests_properties(${name} PROPERTIES TIMEOUT ${ARG_TIMEOUT} LABELS "direct;${ARG_LABELS}"
        ENVIRONMENT "SHADERS=${DR_SHADERPATH};ORENDERHOME=${CMAKE_SOURCE_DIR};DISPLAYS=$<TARGET_FILE_DIR:file>")
endfunction()

# direct_test(<ctest name> SOURCES <source>... [RED] [TIMEOUT s] [LABELS l...] [ARGS a...]): one executable (test_<ctest name>) and one test
function(direct_test name)
    cmake_parse_arguments(ARG "RED" "TIMEOUT" "SOURCES;LABELS;ARGS" ${ARGN})
    set(red "")
    if(ARG_RED)
        set(red RED)
    endif()
    direct_executable(test_${name} ${red} SOURCES ${ARG_SOURCES})
    if(ARG_TIMEOUT)
        direct_ctest(${name} test_${name} ${red} TIMEOUT ${ARG_TIMEOUT} LABELS ${ARG_LABELS} ARGS ${ARG_ARGS})
    else()
        direct_ctest(${name} test_${name} ${red} LABELS ${ARG_LABELS} ARGS ${ARG_ARGS})
    endif()
endfunction()

# direct_scene_test(<ctest name> SCENE <rib file under tests/direct> [RED] [TIMEOUT s] [LABELS l...] [ARGS a...]): runs orender (from its build
# directory, as the visual tests do) on a scene of this suite, with the shader path above; the test's own script or a later argument checks the image
function(direct_scene_test name)
    cmake_parse_arguments(ARG "RED" "SCENE;TIMEOUT" "LABELS;ARGS" ${ARGN})
    if(ARG_RED AND NOT OPENRENDER_042_RED_TESTS)
        return()
    endif()
    if(NOT ARG_TIMEOUT)
        set(ARG_TIMEOUT 300)
    endif()
    set(work ${CMAKE_CURRENT_BINARY_DIR}/work/${name})
    file(MAKE_DIRECTORY ${work})
    add_test(NAME ${name} COMMAND $<TARGET_FILE:orender> ${ARG_ARGS} ${CMAKE_CURRENT_SOURCE_DIR}/${ARG_SCENE} WORKING_DIRECTORY ${work})
    set_tests_properties(${name} PROPERTIES TIMEOUT ${ARG_TIMEOUT} LABELS "direct;${ARG_LABELS}"
        ENVIRONMENT "SHADERS=${DR_SHADERPATH};ORENDERHOME=${CMAKE_SOURCE_DIR};DISPLAYS=$<TARGET_FILE_DIR:file>")
endfunction()

# dr_shader(<name>): compiles tests/direct/shaders/<name>.sl into ${DR_SHADER_DIR}: <name>.rslo always, <name>.slo with the JIT (as lt_shader of
# tests/lights does). Collected in the direct_shaders target.
set_property(GLOBAL PROPERTY DR_SHADER_OUTPUTS "")
function(dr_shader name)
    set(sl ${CMAKE_CURRENT_SOURCE_DIR}/shaders/${name}.sl)
    set(outs ${DR_SHADER_DIR}/${name}.rslo)
    add_custom_command(
        OUTPUT ${DR_SHADER_DIR}/${name}.rslo
        COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${sl} -DOUT=${DR_SHADER_DIR}/${name}.rslo
                -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
        DEPENDS ${sl} oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
        WORKING_DIRECTORY ${DR_SHADER_DIR}
        COMMENT ""
        VERBATIM)
    if(OPENRENDER_HAVE_LLVM)
        add_custom_command(
            OUTPUT ${DR_SHADER_DIR}/${name}.slo
            COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${sl} -DOUT=${DR_SHADER_DIR}/${name}.slo
                    -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes -DJIT=ON -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
            DEPENDS ${sl} oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
            WORKING_DIRECTORY ${DR_SHADER_DIR}
            COMMENT ""
            VERBATIM)
        list(APPEND outs ${DR_SHADER_DIR}/${name}.slo)
    endif()
    set_property(GLOBAL APPEND PROPERTY DR_SHADER_OUTPUTS ${outs})
endfunction()

# ---------------------------------------------------------------------------------------------------------------------------------
# Phase 1: the infrastructure (the harness, the Monte Carlo seed driver, the scene generator's output directory, the first shader) and the
# sample sites. The directories matrix/, parity/ and scenes/ hold what the later phases generate (specs/042-direct-integrator/tools/gen_scenes.py).
# ---------------------------------------------------------------------------------------------------------------------------------

dr_shader(dr_receiver)
dr_shader(dr_light)
dr_shader(dr_probe)

# The test-local shaders: one target the executables depend on
get_property(DR_SHADER_OUTPUTS GLOBAL PROPERTY DR_SHADER_OUTPUTS)
add_custom_target(direct_shaders DEPENDS ${DR_SHADER_OUTPUTS})

# Direct_SamplingSites (registered unconditionally since T025): the four sites 0xFF50 to 0xFF53 of sampling.h and its comment list (spec 042 owns 0xFF50-0xFF5F, spec 062 0xFF40-0xFF4F)
direct_test(Direct_SamplingSites SOURCES test_sampling_sites.cpp LABELS common)

# ---------------------------------------------------------------------------------------------------------------------------------
# Phase 2: the foundational tests (tasks.md T027 to T039). Registered RED by T040 (each failed to build on the Phase 1 tree); T062 removed the keywords, so they are registered unconditionally.
# One executable per source; a section is the first argument, and the ctest name is the contracts/tests.md name.
# ---------------------------------------------------------------------------------------------------------------------------------

# the part labels: direct_mis on the MIS contract, the light slot and the emitter query
direct_executable(test_mis_contract SOURCES test_mis_contract.cpp)
foreach(section SolidAngleFromArea WeightsSumToOne DeltaRules NoNan)
    direct_ctest(Mis_${section} test_mis_contract LABELS direct_mis ARGS ${section})
endforeach()

direct_executable(test_closure_blend SOURCES test_closure_blend.cpp)
foreach(section Equal Blend ZeroNormal ShapeChoice NullShape EightCorners NoDescriptor)
    direct_ctest(ClosureBlend_${section} test_closure_blend LABELS closures ARGS ${section})
endforeach()

# Direct_AbiLayout: the headers as strict C17 (direct_layout_c17.c) and as C++20
set_source_files_properties(direct_layout_c17.c PROPERTIES COMPILE_OPTIONS "-std=c17;-Wall;-Wextra;-Wpedantic;-Werror")
direct_test(Direct_AbiLayout SOURCES test_abi_layout.cpp direct_layout_c17.c LABELS plugin_abi)

direct_executable(test_consumer_amendment SOURCES test_consumer_amendment.cpp)
foreach(section OutputsCopied NoOutputUnchanged FrameSlotPrecedence PreWorldBxdfParameters)
    direct_ctest(Consumer_${section} test_consumer_amendment LABELS closures ARGS ${section})
endforeach()

direct_test(Direct_TableChecks SOURCES test_table_checks.cpp LABELS registry)

direct_executable(test_direct_registered SOURCES test_direct_registered.cpp)
direct_ctest(Direct_Registered test_direct_registered LABELS registry ARGS Registered)
direct_ctest(Direct_Capabilities test_direct_registered LABELS registry ARGS Capabilities)
foreach(hider reyes zbuffer raytrace photon)
    direct_ctest(Direct_PairRefused_${hider} test_direct_registered LABELS registry ARGS PairRefused ${hider})
endforeach()

direct_executable(test_fallback_token SOURCES test_fallback_token.cpp)
foreach(section Parse Scope BadValue Declared RoundTrip)
    direct_ctest(Fallback_Token_${section} test_fallback_token LABELS state ARGS ${section})
endforeach()
direct_ctest(Fallback_Classic_NoEffect test_fallback_token LABELS state ARGS Classic_NoEffect)

# the helpers of the two bindings (skipped, not failed, where the interpreter is absent), as spec 034's
find_program(DR_PYTHON NAMES python3 python)
find_program(DR_LUA NAMES lua lua5.4 lua5.3 luajit)
file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/helpers_work/python ${CMAKE_CURRENT_BINARY_DIR}/helpers_work/lua)
if(DR_PYTHON)
    add_test(NAME Fallback_Token_Bindings_python COMMAND ${DR_PYTHON} ${CMAKE_SOURCE_DIR}/tests/python/test_prman_fallback.py
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/helpers_work/python)
    set_tests_properties(Fallback_Token_Bindings_python PROPERTIES TIMEOUT 60 LABELS "direct;helpers"
        ENVIRONMENT "PRMAN_PYTHON_DIR=${CMAKE_SOURCE_DIR}/src/python")
else()
    message(STATUS "Fallback_Token_Bindings_python skipped: no python3 found")
endif()
if(DR_LUA)
    add_test(NAME Fallback_Token_Bindings_lua COMMAND ${DR_LUA} ${CMAKE_SOURCE_DIR}/tests/lua/test_prman_fallback.lua
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/helpers_work/lua)
    set_tests_properties(Fallback_Token_Bindings_lua PROPERTIES TIMEOUT 60 LABELS "direct;helpers"
        ENVIRONMENT "PRMAN_LUA_DIR=${CMAKE_SOURCE_DIR}/src/lua")
else()
    message(STATUS "Fallback_Token_Bindings_lua skipped: no lua interpreter found")
endif()

direct_executable(test_sample_scope SOURCES test_sample_scope.cpp)
foreach(section StateRestored Nesting ClassicEquals Unavailable Atmosphere)
    direct_ctest(Direct_SampleScope_${section} test_sample_scope LABELS shading ARGS ${section})
endforeach()

direct_executable(test_plan_rows SOURCES test_plan_rows.cpp)
foreach(section NoSurface SurfaceEmission SurfaceHybrid SurfaceError BxdfConsumer)
    direct_ctest(Plan_Direct_${section} test_plan_rows LABELS closures ARGS ${section})
endforeach()
direct_ctest(Plan_Classic_Rows test_plan_rows LABELS closures ARGS ClassicRows)
# Phase 6: the same row asserted on the plan alone (a clean failure for the mutant that takes the consumer row with no consumer)
direct_ctest(Plan_Classic_BxdfNoConsumer test_plan_rows LABELS closures ARGS BxdfNoConsumer)

# one target; ClassicOrder's reference is the hash of the Phase 1 tree, captured with `emit` before shade() was edited
direct_executable(test_atmosphere_order SOURCES test_atmosphere_order.cpp)
direct_ctest(Direct_Atmosphere_Order test_atmosphere_order LABELS closures ARGS Order)
direct_ctest(Direct_Atmosphere_ClassicOrder test_atmosphere_order LABELS closures ARGS ClassicOrder)

direct_executable(test_light_evaldirect SOURCES test_light_evaldirect.cpp)
foreach(section Rect Sphere Environment BoundArea Mesh Moving Null)
    direct_ctest(LightKind_EvalDirect_${section} test_light_evaldirect LABELS "light_service;direct_mis" ARGS ${section})
endforeach()
direct_executable(test_emitter_intersect SOURCES test_emitter_intersect.cpp)
direct_ctest(Emitter_IntersectMatchesSample test_emitter_intersect LABELS "arealight;direct_mis" ARGS Intersect)
direct_ctest(Emitter_DefaultBody test_emitter_intersect LABELS "arealight;direct_mis" ARGS DefaultBody)
direct_ctest(Emitter_IntersectTrim test_emitter_intersect LABELS "arealight;direct_mis" ARGS Trim)
direct_test(Direct_LightAbi_1_1 SOURCES test_light_abi_1_1.cpp LABELS "light_service;direct_mis")

direct_executable(test_emissive_bxdf SOURCES test_emissive_bxdf.cpp)
direct_ctest(Bxdf_Emissive_Registry test_emissive_bxdf LABELS bxdf ARGS Registry)
direct_ctest(Bxdf_Emissive_ClassicSubstitute test_emissive_bxdf LABELS bxdf ARGS ClassicSubstitute)

direct_executable(test_estimator SOURCES test_estimator.cpp)
foreach(section Convention DeltaOneSample AreaLightSamples MisBothStrategies NoEvalDirectKind BoundLightC1 NonDiffuseNonSpecular PremultipliedOs PresenceOnce NoLightEmissionOnly
                GrazingBelowHorizon Notices Keys FilmExactlyOnce)
    direct_ctest(Direct_Estimator_${section} test_estimator LABELS direct_mis ARGS ${section})
endforeach()

# ---------------------------------------------------------------------------------------------------------------------------------
# Phase 3: US1 and US8 on the raytrace hider (tasks.md T065 to T070), registered RED by T071 (each failed on the Phase 2 tree: `direct` was refused on raytrace, or the
# executable did not build); T077 removed the keywords, so they are registered unconditionally. The scenes are tests/direct/scenes/*.rib (specs/042-direct-integrator/tools/gen_scenes.py).
# ---------------------------------------------------------------------------------------------------------------------------------

# the closed forms and the per-hit paths (T065, T066)
direct_executable(test_closed_forms SOURCES test_closed_forms.cpp)
foreach(section PointLightClosedForm BoundQuadIrradiance BoundQuadShadowRule SelfShadowingLight Eligibility NonDiffuseNonSpecular)
    direct_ctest(Direct_${section}_raytrace test_closed_forms TIMEOUT 300 ARGS ${section})
endforeach()
direct_ctest(Direct_DiffuseVsMatte_raytrace test_closed_forms TIMEOUT 300 LABELS "direct_parity" ARGS DiffuseVsMatte)
direct_executable(test_per_hit_paths SOURCES test_per_hit_paths.cpp)
foreach(section CameraHitsHits SecondaryHit PointHit CellFallbackHit VolumeNotice)
    direct_ctest(Direct_Hits_${section}_raytrace test_per_hit_paths TIMEOUT 300 ARGS ${section})
endforeach()
direct_ctest(Direct_Atmosphere_raytrace test_per_hit_paths TIMEOUT 300 ARGS Atmosphere cells)
direct_ctest(Direct_Atmosphere_hits test_per_hit_paths TIMEOUT 300 ARGS Atmosphere hits)

# D20 (T067): the render sections, and the unit sections that name the new types
direct_executable(test_d20_raytrace SOURCES test_d20_raytrace.cpp)
foreach(section DeferredEqualsInline Constant)
    direct_ctest(D20_${section}_raytrace test_d20_raytrace TIMEOUT 600 LABELS "direct_d20" ARGS ${section})
endforeach()
direct_ctest(D20_WoNotLensRay test_d20_raytrace TIMEOUT 300 LABELS "direct_d20" ARGS WoNotLensRay)
direct_executable(test_d20_units SOURCES test_d20_units.cpp)
direct_ctest(D20_FrameConsumerRefusesGrids test_d20_units LABELS "direct_d20" ARGS FrameConsumerRefusesGrids)
direct_ctest(D20_ReconstructCorners_raytrace test_d20_units LABELS "direct_d20" ARGS ReconstructCorners)
direct_ctest(D20_Motion_raytrace test_d20_units TIMEOUT 600 LABELS "direct_d20" ARGS Motion)
direct_ctest(D20_TreeFieldSize test_d20_units LABELS "direct_d20" ARGS TreeFieldSize)

# the AOV channels (T068)
direct_executable(test_aov_channels SOURCES test_aov_channels.cpp)
direct_ctest(Direct_AovChannels_raytrace test_aov_channels TIMEOUT 300 ARGS AovChannels)

# the thread and network identity (T069): orender on a complete scene, -t:1 against -t:4 and against -P:2, byte for byte, and the image is lit
find_package(TIFF REQUIRED)
add_executable(test_thread_identity_raytrace test_thread_identity_raytrace.cpp)
target_compile_features(test_thread_identity_raytrace PRIVATE cxx_std_20)
target_link_libraries(test_thread_identity_raytrace PRIVATE TIFF::TIFF)
function(direct_identity_test name threads_b)
    cmake_parse_arguments(ARG "RED" "SCENE" "LABELS" ${ARGN})
    if(ARG_RED AND NOT OPENRENDER_042_RED_TESTS)
        return()
    endif()
    if(NOT ARG_SCENE)
        set(ARG_SCENE dr-identity-raytrace)
    endif()
    set(work ${CMAKE_CURRENT_BINARY_DIR}/work/${name})
    file(MAKE_DIRECTORY ${work})
    add_test(NAME ${name} COMMAND ${CMAKE_COMMAND} -DORENDER=$<TARGET_FILE:orender> -DSCENE=${CMAKE_CURRENT_SOURCE_DIR}/scenes/${ARG_SCENE}.rib
        -DTHREADS_A=1 -DTHREADS_B=${threads_b} -DSTATS=$<TARGET_FILE:test_thread_identity_raytrace> -DMIN_LIT=0.5 -DMIN_LEVELS=16
        -P ${CMAKE_CURRENT_SOURCE_DIR}/render_identity.cmake WORKING_DIRECTORY ${work})
    set_tests_properties(${name} PROPERTIES TIMEOUT 900 LABELS "direct;${ARG_LABELS}"
        ENVIRONMENT "SHADERS=${DR_SHADERPATH};ORENDERHOME=${CMAKE_SOURCE_DIR};DISPLAYS=$<TARGET_FILE_DIR:file>")
endfunction()
direct_identity_test(Direct_ThreadIdentity_raytrace 4 LABELS "determinism")
direct_identity_test(Direct_NetIdentity_raytrace P:2 LABELS "determinism")

# the plastic measurement (T070; T080 runs it, the maintainer approves the tolerance it suggests, T081)
direct_executable(test_plastic_measure SOURCES test_plastic_measure.cpp)
direct_ctest(Direct_PlasticMeasure_raytrace test_plastic_measure TIMEOUT 900 LABELS "direct_parity" ARGS Measure)

# ---------------------------------------------------------------------------------------------------------------------------------
# Phase 4: the fallback and the cell rules on the raytrace hider (tasks.md T083 to T084), the RED keywords of T085 are removed by T088. The Phase 5 rows for reyes and
# zbuffer are the same executables with another hider argument (T097); the `classic` cell rules run on all three camera hiders from this phase.
# ---------------------------------------------------------------------------------------------------------------------------------

# the shader formats the byte-identity rows run: rslo always, slo with the JIT (a -slo entry is not registered in a JIT-less build, GitHub #281's rule: here the same
# test takes one more argument)
set(DR_FORMATS rslo)
if(OPENRENDER_HAVE_LLVM)
    list(APPEND DR_FORMATS slo)
endif()

direct_executable(test_fallback_images SOURCES test_fallback_images.cpp)
add_dependencies(test_fallback_images orender)
direct_ctest(Fallback_Emission_ByteIdentical_raytrace test_fallback_images TIMEOUT 600 ARGS Emission raytrace ${DR_FORMATS})
direct_ctest(Fallback_Hybrid_EqualsEmission_raytrace test_fallback_images TIMEOUT 300 ARGS Hybrid raytrace ${DR_FORMATS})
# Fallback_Error_Diagnostic_raytrace also runs orender itself (the harness captures the diagnostics, so RiLastError is not observable in process): its exit status and
# image are read from a real run of the scene of the same name, whose path the test takes as its third argument
direct_ctest(Fallback_Error_Diagnostic_raytrace test_fallback_images TIMEOUT 300 ARGS Error raytrace $<TARGET_FILE:orender>)
direct_ctest(Fallback_AttributeWins_raytrace test_fallback_images TIMEOUT 300 ARGS AttributeWins raytrace)
direct_ctest(Fallback_Classic_NoEffect_raytrace test_fallback_images TIMEOUT 300 ARGS ClassicNoEffect raytrace ${DR_FORMATS})
direct_ctest(Plan_Direct_RealFrame_raytrace test_fallback_images TIMEOUT 300 ARGS RealFramePlan raytrace)
direct_ctest(Direct_MixedSurfaceBxdf_raytrace test_fallback_images TIMEOUT 300 ARGS Mixed raytrace)

# the cell rules: the executable links the 035 delegating backend as it is (tests/closures/cldbl_backend.cpp) and reads its wrappers from that suite's shader directory
direct_executable(test_cell_rules_classic SOURCES test_cell_rules_classic.cpp ${CMAKE_SOURCE_DIR}/tests/closures/cldbl_backend.cpp)
add_dependencies(test_cell_rules_classic closures_shaders)
function(direct_cldbl_ctest name exe)
    direct_ctest(${name} ${exe} ${ARGN})
    if(TEST ${name})
        set_property(TEST ${name} PROPERTY ENVIRONMENT "SHADERS=${DR_SHADERPATH}:${CMAKE_BINARY_DIR}/tests/closures/shaders;ORENDERHOME=${CMAKE_SOURCE_DIR};DISPLAYS=$<TARGET_FILE_DIR:file>")
    endif()
endfunction()
foreach(hider reyes zbuffer raytrace)
    direct_ctest(Cell_Classic_Bxdf_Substitute_${hider} test_cell_rules_classic TIMEOUT 300 ARGS BxdfSubstitute ${hider})
    direct_cldbl_ctest(Cell_Classic_Surface_Closures_${hider} test_cell_rules_classic TIMEOUT 300 ARGS SurfaceClosures ${hider})
    direct_ctest(Cell_Classic_Emissive_Substitute_${hider} test_cell_rules_classic TIMEOUT 300 ARGS EmissiveSubstitute ${hider})
endforeach()
direct_ctest(Cell_Direct_IR017_NotFired_raytrace test_cell_rules_classic TIMEOUT 300 ARGS DirectIr017 raytrace)

# ---------------------------------------------------------------------------------------------------------------------------------
# Phase 5 (tasks.md T096 to T099): US1 on reyes and zbuffer, D20 on the grids. Registered RED by T099 (each failed on the Phase 4 tree: `direct` was refused on reyes and zbuffer,
# or the executable did not build: hiders/deferredReport.h and CTreeField::liveFields did not exist); the keywords were removed by T108. The rows of an existing executable are the
# same test with the hider as its trailing argument (T097); the scenes are the Phase 3 and 4 ones, plus the dr-d20-* and dr-identity-{reyes,zbuffer} scenes of gen_scenes.py.
# ---------------------------------------------------------------------------------------------------------------------------------
foreach(hider reyes zbuffer)
    foreach(section PointLightClosedForm BoundQuadIrradiance BoundQuadShadowRule SelfShadowingLight Eligibility NonDiffuseNonSpecular)
        direct_ctest(Direct_${section}_${hider} test_closed_forms TIMEOUT 300 ARGS ${section} ${hider})
    endforeach()
    direct_ctest(Direct_AovChannels_${hider} test_aov_channels TIMEOUT 300 ARGS AovChannels ${hider})
    direct_ctest(Direct_Atmosphere_${hider} test_per_hit_paths TIMEOUT 300 ARGS Atmosphere ${hider})
    direct_ctest(Fallback_Emission_ByteIdentical_${hider} test_fallback_images TIMEOUT 600 ARGS Emission ${hider} ${DR_FORMATS})
    direct_ctest(Fallback_Hybrid_EqualsEmission_${hider} test_fallback_images TIMEOUT 300 ARGS Hybrid ${hider} ${DR_FORMATS})
    direct_ctest(Fallback_Error_Diagnostic_${hider} test_fallback_images TIMEOUT 300 ARGS Error ${hider} $<TARGET_FILE:orender>)
    direct_ctest(Fallback_AttributeWins_${hider} test_fallback_images TIMEOUT 300 ARGS AttributeWins ${hider})
    direct_ctest(Fallback_Classic_NoEffect_${hider} test_fallback_images TIMEOUT 300 ARGS ClassicNoEffect ${hider} ${DR_FORMATS})
    direct_ctest(Direct_MixedSurfaceBxdf_${hider} test_fallback_images TIMEOUT 300 ARGS Mixed ${hider})
    direct_ctest(D20_FrameConsumerRefusesGrids_${hider} test_d20_units LABELS "direct_d20" ARGS FrameConsumerRefusesGrids ${hider})
endforeach()
direct_ctest(D20_Motion_reyes test_d20_units TIMEOUT 600 LABELS "direct_d20" ARGS Motion reyes)

# the D20 rows of the rasterizers (T096)
direct_executable(test_d20_grids SOURCES test_d20_grids.cpp)
direct_ctest(D20_HookClassicInert test_d20_grids TIMEOUT 300 LABELS "direct_d20" ARGS HookClassicInert)
direct_ctest(D20_TransparentLayers_reyes test_d20_grids TIMEOUT 300 LABELS "direct_d20" ARGS TransparentLayers reyes)
direct_ctest(D20_ZbufferTime0 test_d20_grids TIMEOUT 300 LABELS "direct_d20" ARGS ZbufferTime0)
direct_ctest(D20_TreeFieldLifetime test_d20_grids TIMEOUT 300 LABELS "direct_d20" ARGS TreeFieldLifetime)
direct_ctest(D20_RasterEndOnly test_d20_grids TIMEOUT 300 LABELS "direct_d20" ARGS RasterEndOnly)
foreach(hider reyes zbuffer)
    foreach(section MixedSurfaceOverBxdf PointsCaptured PinLifetime ReconstructCorners Constant)
        direct_ctest(D20_${section}_${hider} test_d20_grids TIMEOUT 300 LABELS "direct_d20" ARGS ${section} ${hider})
    endforeach()
endforeach()

# the thread and network identity (T098): the Phase 3 scene's recipe with Hider "reyes" and "zbuffer" (generated by gen_scenes.py)
foreach(hider reyes zbuffer)
    direct_identity_test(Direct_ThreadIdentity_${hider} 4 SCENE dr-identity-${hider} LABELS "determinism")
    direct_identity_test(Direct_NetIdentity_${hider} P:2 SCENE dr-identity-${hider} LABELS "determinism")
endforeach()

# ---------------------------------------------------------------------------------------------------------------------------------
# Phase 5 (tasks.md T091): the opt-in cost runs. Registered only when the tree is configured with -DOPENRENDER_042_COST_TESTS=ON (the gate runs and the SC-010 cost
# task), label direct-cost and nothing else, so no everyday, determinism or sweep command runs them. They never pass or fail on a number: each asserts that the runs
# exit 0 and that build/tests/direct/work/<name>/cost.txt (the median wall-clock seconds and the peak resident set size of three runs at -t:4) is written.
# The gate entries are the three runs of M1: classic reyes, direct reyes and direct raytrace on one scene, three headers (cost/gate-*.rib). The SC-010 entries add
# the zbuffer and the raytrace classic headers; Direct_Cost_{reyes,zbuffer}_direct run only once the hider provides the capabilities (T108).
# ---------------------------------------------------------------------------------------------------------------------------------
if(OPENRENDER_042_COST_TESTS)
    function(direct_cost_test name scene)
        set(work ${CMAKE_CURRENT_BINARY_DIR}/work/${name})
        file(MAKE_DIRECTORY ${work})
        add_test(NAME ${name} COMMAND ${CMAKE_COMMAND} -DNAME=${name} -DORENDER=$<TARGET_FILE:orender> -DSCENE=${CMAKE_CURRENT_SOURCE_DIR}/cost/${scene}.rib
            -DWORKDIR=${work} -DTHREADS=4 -DREPS=3 -P ${CMAKE_CURRENT_SOURCE_DIR}/cost/run_cost.cmake)
        set_tests_properties(${name} PROPERTIES TIMEOUT 2400 LABELS "direct-cost"
            ENVIRONMENT "SHADERS=${DR_SHADERPATH};ORENDERHOME=${CMAKE_SOURCE_DIR};DISPLAYS=$<TARGET_FILE_DIR:file>")
    endfunction()
    direct_cost_test(Direct_Cost_Gate_ClassicReyes gate-classic-reyes)
    direct_cost_test(Direct_Cost_Gate_ReyesDirect gate-direct-reyes)
    direct_cost_test(Direct_Cost_Gate_RaytraceDirect gate-direct-raytrace)
    direct_cost_test(Direct_Cost_reyes_classic gate-classic-reyes)
    direct_cost_test(Direct_Cost_reyes_direct gate-direct-reyes)
    direct_cost_test(Direct_Cost_raytrace_direct gate-direct-raytrace)
    direct_cost_test(Direct_Cost_zbuffer_classic cost-zbuffer-classic)
    direct_cost_test(Direct_Cost_zbuffer_direct cost-zbuffer-direct)
    direct_cost_test(Direct_Cost_raytrace_classic cost-raytrace-classic)
endif()

# ---------------------------------------------------------------------------------------------------------------------------------
# Phase 6 (tasks.md T113 to T118): US2 and US5. The matrix (one table, one driver, one ctest test per row), the hider parity, `diffuse` against `matte` and
# plastic. Registered RED by T118 (validation.md holds the record: all green on arrival) and moved out of the guard by T121.
# ---------------------------------------------------------------------------------------------------------------------------------
find_package(TIFF REQUIRED)
set(DR_ENV "SHADERS=${DR_SHADERPATH};ORENDERHOME=${CMAKE_SOURCE_DIR};DISPLAYS=$<TARGET_FILE_DIR:file>")

# the image properties of the matrix driver and of the parity wrapper
add_executable(test_matrix_image matrix/image_check.cpp)
target_compile_features(test_matrix_image PRIVATE cxx_std_20)
target_link_libraries(test_matrix_image PRIVATE TIFF::TIFF)

# the matrix: every row of matrix/cells.txt is one test named like the row (run_cell.cmake documents the table)
set(DR_CELLS ${CMAKE_CURRENT_SOURCE_DIR}/matrix/cells.txt)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${DR_CELLS})
file(STRINGS ${DR_CELLS} DR_CELL_LINES)
set(DR_CELL_COUNT 0)
foreach(line IN LISTS DR_CELL_LINES)
    if(line MATCHES "^[ \t]*#" OR line MATCHES "^[ \t]*$")
        continue()
    endif()
    if(NOT line MATCHES "^([a-z]+)[ \t]+([a-z]+)[ \t]+([A-Za-z]+)[ \t]+([^ \t]+)[ \t]+([^ \t]+)[ \t]+(.*)$")
        message(FATAL_ERROR "tests/direct/matrix/cells.txt: a row has fewer than six fields: ${line}")
    endif()
    set(cell DirectMatrix_${CMAKE_MATCH_1}_${CMAKE_MATCH_2}_${CMAKE_MATCH_3})
    if(NOT CMAKE_MATCH_4 STREQUAL "-")
        set(cell ${cell}_${CMAKE_MATCH_4})
    endif()
    set(work ${CMAKE_CURRENT_BINARY_DIR}/work/${cell})
    file(MAKE_DIRECTORY ${work})
    add_test(NAME ${cell} COMMAND ${CMAKE_COMMAND} -DTABLE=${DR_CELLS} -DROW=${cell} -DORENDER=$<TARGET_FILE:orender> -DIMG=$<TARGET_FILE:test_matrix_image>
             -DSCENEDIR=${CMAKE_CURRENT_SOURCE_DIR} -P ${CMAKE_CURRENT_SOURCE_DIR}/matrix/run_cell.cmake WORKING_DIRECTORY ${work})
    set_tests_properties(${cell} PROPERTIES TIMEOUT 300 LABELS "direct;direct_matrix" ENVIRONMENT "${DR_ENV}")
    math(EXPR DR_CELL_COUNT "${DR_CELL_COUNT} + 1")
endforeach()
message(STATUS "tests/direct: ${DR_CELL_COUNT} matrix rows")

# the driver's own failure capability (T114): the ctest entry passes only when the driver failed the fixture row for the stated reason
foreach(which black neither absent)
    if(which STREQUAL "absent")
        set(test_name DirectMatrix_Driver_FailsOnAbsent)
    elseif(which STREQUAL "black")
        set(test_name DirectMatrix_Driver_FailsOnBlack)
    else()
        set(test_name DirectMatrix_Driver_FailsOnNeither)
    endif()
    set(work ${CMAKE_CURRENT_BINARY_DIR}/work/${test_name})
    file(MAKE_DIRECTORY ${work})
    add_test(NAME ${test_name} COMMAND ${CMAKE_COMMAND} -DWHICH=${which} -DDRIVER=${CMAKE_CURRENT_SOURCE_DIR}/matrix/run_cell.cmake -DORENDER=$<TARGET_FILE:orender>
             -DIMG=$<TARGET_FILE:test_matrix_image> -DSCENEDIR=${CMAKE_CURRENT_SOURCE_DIR} -P ${CMAKE_CURRENT_SOURCE_DIR}/matrix/test_driver_fixture.cmake WORKING_DIRECTORY ${work})
    set_tests_properties(${test_name} PROPERTIES TIMEOUT 300 LABELS "direct;direct_matrix" ENVIRONMENT "${DR_ENV}")
endforeach()

# the hider parity (T115, SC-005): test_hider_parity of tests/visual, used as it is, at the threshold recorded for the pair in parity/thresholds.txt
set(DR_PARITY_DIR ${CMAKE_CURRENT_SOURCE_DIR}/parity)
function(direct_parity_test a b)
    set(name Parity_direct-diffuse-${a}-${b})
    set(work ${CMAKE_CURRENT_BINARY_DIR}/work/${name})
    file(MAKE_DIRECTORY ${work})
    add_test(NAME ${name} COMMAND ${CMAKE_COMMAND} -DORENDER=$<TARGET_FILE:orender> -DPARITY=$<TARGET_FILE:test_hider_parity> -DIMG=$<TARGET_FILE:test_matrix_image>
             -DTHRESHOLDS=${DR_PARITY_DIR}/thresholds.txt -DKEY=${name} -DRIB_A=${DR_PARITY_DIR}/direct-diffuse-${a}.rib -DTIF_A=direct-diffuse-${a}.tif
             -DRIB_B=${DR_PARITY_DIR}/direct-diffuse-${b}.rib -DTIF_B=direct-diffuse-${b}.tif -P ${DR_PARITY_DIR}/run_parity.cmake WORKING_DIRECTORY ${work})
    set_tests_properties(${name} PROPERTIES TIMEOUT 600 LABELS "direct;direct_parity" ENVIRONMENT "${DR_ENV}")
endfunction()
direct_parity_test(reyes zbuffer)
direct_parity_test(reyes raytrace)
direct_parity_test(zbuffer raytrace)

# Bxdf diffuse against Surface matte on the grid hiders (the raytrace row is Phase 3's), and plastic against Surface plastic on every camera hider (T116)
foreach(hider reyes zbuffer)
    direct_ctest(Direct_DiffuseVsMatte_${hider} test_closed_forms TIMEOUT 300 LABELS "direct_parity" ARGS DiffuseVsMatte ${hider})
endforeach()
direct_executable(test_plastic_vs_classic SOURCES test_plastic_vs_classic.cpp)
foreach(hider reyes zbuffer raytrace)
    direct_ctest(Direct_PlasticVsClassic_Diffuse_${hider} test_plastic_vs_classic TIMEOUT 900 LABELS "direct_parity" ARGS Diffuse ${hider})
    direct_ctest(Direct_PlasticVsClassic_Full_${hider} test_plastic_vs_classic TIMEOUT 900 LABELS "direct_parity" ARGS Full ${hider})
endforeach()
direct_ctest(Direct_PlasticVsClassic_ToleranceFile test_plastic_vs_classic LABELS "direct_parity" ARGS ToleranceFile)
# the noise measurement of T117 (opt-in, with the other measurements: label direct-cost only, never a pass or fail on a number)
if(OPENRENDER_042_COST_TESTS)
    foreach(hider reyes zbuffer raytrace)
        set(work ${CMAKE_CURRENT_BINARY_DIR}/work/Direct_Measure_PlasticDiffuse_${hider})
        file(MAKE_DIRECTORY ${work})
        add_test(NAME Direct_Measure_PlasticDiffuse_${hider} COMMAND test_plastic_vs_classic Measure ${hider} WORKING_DIRECTORY ${work})
        set_tests_properties(Direct_Measure_PlasticDiffuse_${hider} PROPERTIES TIMEOUT 2400 LABELS "direct-cost" ENVIRONMENT "${DR_ENV}")
    endforeach()
endif()

# ---------------------------------------------------------------------------------------------------------------------------------
# Phase 7 (tasks.md T124, T125): US6. Emission, presence and holdout of a closure tree on the test Bxdf tables of test_tree_vehicle.cpp (registered with registerBxdf: the
# cldbl backend of spec 035 feeds no tree to `direct`), and the built-in `emissive` end to end. Seven sections on each of the three camera hiders. Registered RED by
# T125 (validation.md holds the record); out of the guard since T128.
# ---------------------------------------------------------------------------------------------------------------------------------
direct_executable(test_emission_presence_holdout SOURCES test_emission_presence_holdout.cpp test_tree_vehicle.cpp)
foreach(hider reyes zbuffer raytrace)
    direct_ctest(Direct_Emission_${hider} test_emission_presence_holdout ARGS Emission ${hider})
    direct_ctest(Direct_EmissionPlusDiffuse_${hider} test_emission_presence_holdout ARGS EmissionPlusDiffuse ${hider})
    direct_ctest(Direct_Presence_${hider} test_emission_presence_holdout ARGS Presence ${hider})
    direct_ctest(Direct_Holdout_Full_${hider} test_emission_presence_holdout ARGS HoldoutFull ${hider})
    direct_ctest(Direct_Holdout_Partial_${hider} test_emission_presence_holdout ARGS HoldoutPartial ${hider})
    direct_ctest(Direct_Emissive_Radiance_${hider} test_emission_presence_holdout ARGS EmissiveRadiance ${hider})
    direct_ctest(Direct_Emissive_IgnoresLights_${hider} test_emission_presence_holdout ARGS EmissiveIgnoresLights ${hider})
endforeach()

# ---------------------------------------------------------------------------------------------------------------------------------
# Phase 8 (tasks.md T131, T132, T135): US7, MIS end to end. One executable, four sections on each of the three camera hiders (the part label direct_mis; contracts/tests.md names
# Direct_MisAgreement, Direct_Mis_{hider}, Direct_Mis_DeltaLobe and Direct_Mis_NoEvalDirectNotice: the SC-008 row and the two single rows carry the hider suffix too, because
# the checkpoint asks for the three hiders). Registered RED by T132 (validation.md holds the record); out of the guard at T135.
# ---------------------------------------------------------------------------------------------------------------------------------
direct_executable(test_mis_end_to_end SOURCES test_mis_end_to_end.cpp)
foreach(hider reyes zbuffer raytrace)
    direct_ctest(Direct_MisAgreement_${hider} test_mis_end_to_end TIMEOUT 900 LABELS direct_mis ARGS MisAgreement ${hider})
    direct_ctest(Direct_Mis_${hider} test_mis_end_to_end TIMEOUT 900 LABELS direct_mis ARGS Mis ${hider})
    direct_ctest(Direct_Mis_DeltaLobe_${hider} test_mis_end_to_end TIMEOUT 900 LABELS direct_mis ARGS DeltaLobe ${hider})
    direct_ctest(Direct_Mis_NoEvalDirectNotice_${hider} test_mis_end_to_end LABELS direct_mis ARGS NoEvalDirectNotice ${hider})
endforeach()

# ---------------------------------------------------------------------------------------------------------------------------------
# Phase 9 (tasks.md T138 to T141, T147, T148): US9, the documents and the sweep. Registered RED by T140 (validation.md holds the record); out of the guard since T147 (the doc
# checks), T148 (the sweep entries) and T141a (the per-hit holdout row).
#   Direct_DocPaths, Direct_DocPaths_Mutation: the guide DEVNOTES_DETAILS/DIRECT_INTEGRATOR.md against the headers and the contracts (check_doc_paths.cmake), and the check
#   against 24 broken scratch copies (check_doc_paths_mutation.cmake; the scratch tree is under the build tree).
#   Direct_Holdout_Full_raytrace_hits: the full-holdout plane of Phase 7 under `camerahits` `hits` (the maintainer's decision of 2026-12-16), against the Matte frame under the same option.
#   DeterminismSweep_direct-*: the 36 sweep entries (determinism-scenes.cmake).
# ---------------------------------------------------------------------------------------------------------------------------------
add_test(NAME Direct_DocPaths COMMAND ${CMAKE_COMMAND} -DSOURCE_DIR=${CMAKE_SOURCE_DIR} -P ${CMAKE_CURRENT_SOURCE_DIR}/check_doc_paths.cmake)
add_test(NAME Direct_DocPaths_Mutation COMMAND ${CMAKE_COMMAND} -DSOURCE_DIR=${CMAKE_SOURCE_DIR} -DSCRATCH_DIR=${CMAKE_CURRENT_BINARY_DIR}/work/Direct_DocPaths_Mutation
    -P ${CMAKE_CURRENT_SOURCE_DIR}/check_doc_paths_mutation.cmake)
set_tests_properties(Direct_DocPaths Direct_DocPaths_Mutation PROPERTIES TIMEOUT 180 LABELS "direct")
direct_ctest(Direct_Holdout_Full_raytrace_hits test_emission_presence_holdout ARGS HoldoutFull raytrace hits)
# Direct_Holdout_Full_CellFallback_raytrace (converge, 2026-12-17): the same full holdout on an implicit surface under the default `camerahits` "cells", where the surface has no cell and
# its camera hit takes the per-hit fallback, against the Matte frame. Spec 037's implicit fixture module is the surface (the test reads its directory from the command line).
direct_ctest(Direct_Holdout_Full_CellFallback_raytrace test_emission_presence_holdout ARGS HoldoutFullCellFallback raytrace $<TARGET_FILE_DIR:plugin_implicit_good>)
add_dependencies(test_emission_presence_holdout plugin_implicit_good)
include(${CMAKE_CURRENT_SOURCE_DIR}/determinism-scenes.cmake)
