# Spec 057 (area-light geometry): the arealight tests. Label `arealight` on every test here (ctest -L arealight), plus
# the suite label each test names (state, geometry, shading_parity, visual, parity, determinism, common). Names as in
# specs/057-area-light-geometry/contracts/tests.md.
#
# Red-first convention (tasks.md "Conventions"), kept as spec 030's is: a test that cannot compile yet lives in its OWN executable
# inside `if(OPENRENDER_057_RED_TESTS)` (default OFF, tests/CMakeLists.txt), so it never breaks the build or another test; its
# red evidence is the build failure of that one target. The task of the phase that creates the API moves the test's definition
# out of the block. A test that compiles (a render pair, a script, a scene check) is registered at once and its red evidence is
# a failing run. No block uses the option now: every test below is registered unconditionally.
#
# Every test runs in its own working directory (build/tests/arealight/work/<ctest name>): the images and scenes they
# write never collide when ctest runs them in parallel. ORENDERHOME is the source root (no .orenderrc), SHADERS the
# test-local shaders then the build's compiled shaders, DISPLAYS the file driver, as the registry tests do. No shader
# is added to shaders/ (FR-021): the probe lights and surfaces live in tests/arealight/shaders and are build steps here.

set(AL_INCLUDES
    ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/ri ${CMAKE_SOURCE_DIR}/src/ri/parse
    ${CMAKE_SOURCE_DIR}/src/ri/state ${CMAKE_SOURCE_DIR}/src/ri/render ${CMAKE_SOURCE_DIR}/src/ri/hiders
    ${CMAKE_SOURCE_DIR}/src/ri/transport ${CMAKE_SOURCE_DIR}/src/ri/geometry ${CMAKE_SOURCE_DIR}/src/ri/texture
    ${CMAKE_SOURCE_DIR}/src/ri/output ${CMAKE_SOURCE_DIR}/src/ri/core ${CMAKE_SOURCE_DIR}/src/ri/dataviewer
    ${CMAKE_SOURCE_DIR}/src/libshader/shading ${CMAKE_CURRENT_SOURCE_DIR}
    # the Geometry-only tests reuse the contract fixtures (spec 031) and the CSG session helper (spec 021)
    ${CMAKE_SOURCE_DIR}/tests/geometry_contract ${CMAKE_SOURCE_DIR}/tests/unit/csg)
set(AL_SHADER_DIR ${CMAKE_CURRENT_BINARY_DIR}/shaders)
set(AL_ENV "SHADERS=${AL_SHADER_DIR}:${OPENRENDER_TEST_SHADERPATH};ORENDERHOME=${CMAKE_SOURCE_DIR};DISPLAYS=$<TARGET_FILE_DIR:file>")
file(MAKE_DIRECTORY ${AL_SHADER_DIR})

find_program(AL_PYTHON NAMES python3 python)

# al_executable(<target> <source>...)
function(al_executable target)
    add_executable(${target} ${ARGN})
    target_compile_features(${target} PRIVATE cxx_std_20)
    target_include_directories(${target} PRIVATE ${AL_INCLUDES})
    target_link_libraries(${target} PRIVATE ribRender libshader_shading openrendercommon)
    add_dependencies(${target} arealight_shaders openrender_shaders)
endfunction()

# al_test(<ctest name> <executable> [TIMEOUT s] [LABELS l...] [ARGS a...])
function(al_test name exe)
    cmake_parse_arguments(ARG "" "TIMEOUT" "LABELS;ARGS" ${ARGN})
    if(NOT ARG_TIMEOUT)
        set(ARG_TIMEOUT 120)
    endif()
    set(work ${CMAKE_CURRENT_BINARY_DIR}/work/${name})
    file(MAKE_DIRECTORY ${work})
    add_test(NAME ${name} COMMAND ${exe} ${ARG_ARGS} WORKING_DIRECTORY ${work})
    set_tests_properties(${name} PROPERTIES TIMEOUT ${ARG_TIMEOUT} LABELS "arealight;${ARG_LABELS}" ENVIRONMENT "${AL_ENV}")
endfunction()

# al_shader(<name>): compiles tests/arealight/shaders/<name>.sl into ${AL_SHADER_DIR}: <name>.rslo always, <name>.slo with
# the JIT (as tests/shading_contract/CMakeLists.txt does for its contract shaders). Collected in the arealight_shaders target.
set_property(GLOBAL PROPERTY AL_SHADER_OUTPUTS "")
function(al_shader name)
    set(sl ${CMAKE_CURRENT_SOURCE_DIR}/shaders/${name}.sl)
    set(outs ${AL_SHADER_DIR}/${name}.rslo)
    add_custom_command(
        OUTPUT ${AL_SHADER_DIR}/${name}.rslo
        COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${sl} -DOUT=${AL_SHADER_DIR}/${name}.rslo
                -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
        DEPENDS ${sl} oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
        WORKING_DIRECTORY ${AL_SHADER_DIR}
        COMMENT ""
        VERBATIM)
    if(OPENRENDER_HAVE_LLVM)
        add_custom_command(
            OUTPUT ${AL_SHADER_DIR}/${name}.slo
            COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${sl} -DOUT=${AL_SHADER_DIR}/${name}.slo
                    -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes -DJIT=ON -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
            DEPENDS ${sl} oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
            WORKING_DIRECTORY ${AL_SHADER_DIR}
            COMMENT ""
            VERBATIM)
        list(APPEND outs ${AL_SHADER_DIR}/${name}.slo)
    endif()
    set_property(GLOBAL APPEND PROPERTY AL_SHADER_OUTPUTS ${outs})
endfunction()

# al_render_pair_test(<ctest name> PAIRS <sceneA|sceneB[|ALLOW_ERROR_EXIT]>... [EXPECT_EQUAL|EXPECT_DIFFERENT] [LABELS l...] [THREADS n]
#                     [HIDER h] [SHADERFORMAT f] [TIMEOUT s])
# Scenes are paths relative to this directory. Drives render_pair.cmake: every pair is rendered with orender and compared
# byte for byte; EXPECT_EQUAL (default) passes when every pair is identical, EXPECT_DIFFERENT when every pair differs.
# A pair ending in |ALLOW_ERROR_EXIT accepts orender's exit 255 (a scene that reports an error by design) when the image
# was still written; nothing else about the comparison changes.
function(al_render_pair_test name)
    cmake_parse_arguments(ARG "EXPECT_EQUAL;EXPECT_DIFFERENT" "THREADS;THREADS_B;SUPPORT_FILES;HIDER;SHADERFORMAT;TIMEOUT" "PAIRS;LABELS" ${ARGN})
    if(NOT ARG_TIMEOUT)
        set(ARG_TIMEOUT 300)
    endif()
    if(ARG_EXPECT_DIFFERENT)
        set(expect DIFFERENT)
    else()
        set(expect EQUAL)
    endif()
    # the pairs go to the script as one argument: "a|b,c|d" (a semicolon in an add_test argument would split it)
    set(pairs "")
    foreach(p IN LISTS ARG_PAIRS)
        string(REPLACE "|" ";" ab "${p}")
        list(GET ab 0 a)
        list(GET ab 1 b)
        set(opt "")
        list(LENGTH ab ablen)
        if(ablen GREATER 2)
            list(GET ab 2 opt)
            set(opt "|${opt}")
        endif()
        list(APPEND pairs "${CMAKE_CURRENT_SOURCE_DIR}/${a}|${CMAKE_CURRENT_SOURCE_DIR}/${b}${opt}")
    endforeach()
    string(REPLACE ";" "," pairs "${pairs}")
    set(work ${CMAKE_CURRENT_BINARY_DIR}/work/${name})
    file(MAKE_DIRECTORY ${work})
    set(args -DORENDER=$<TARGET_FILE:orender> "-DPAIRS=${pairs}" -DEXPECT=${expect})
    if(ARG_THREADS)
        list(APPEND args -DTHREADS=${ARG_THREADS})
    endif()
    if(ARG_THREADS_B)
        list(APPEND args -DTHREADS_B=${ARG_THREADS_B})
    endif()
    if(ARG_SUPPORT_FILES)
        string(REPLACE ";" "\\;" _support "${ARG_SUPPORT_FILES}")
        list(APPEND args "-DSUPPORT_FILES=${_support}")
    endif()
    if(ARG_HIDER)
        list(APPEND args -DHIDER=${ARG_HIDER})
    endif()
    if(ARG_SHADERFORMAT)
        list(APPEND args -DSHADERFORMAT=${ARG_SHADERFORMAT})
    endif()
    if(AL_PYTHON)
        list(APPEND args -DPYTHON=${AL_PYTHON} -DIMGDIFF=${CMAKE_CURRENT_SOURCE_DIR}/tools/imgdiff.py)
    endif()
    add_test(NAME ${name} COMMAND ${CMAKE_COMMAND} ${args} -P ${CMAKE_CURRENT_SOURCE_DIR}/render_pair.cmake
        WORKING_DIRECTORY ${work})
    set_tests_properties(${name} PROPERTIES TIMEOUT ${ARG_TIMEOUT} LABELS "arealight;${ARG_LABELS}" ENVIRONMENT "${AL_ENV}")
endfunction()

# ---- Phase 1: the instance-key leak (FR-004, SC-010; contracts/tests.md LightKey_NoLeakAcrossFailedLight) ---------------
al_shader(al_random_surface)
# Phase 4: the probe lights and receivers (tests/arealight/shaders; none is added to shaders/, FR-021)
foreach(_al_name al_light_constant al_light_p al_light_n al_light_uv al_light_st al_light_facing
        al_surface_matte al_surface_matte_n al_surface_lightsum al_surface_check)
    al_shader(${_al_name})
endforeach()

# LightKey_NoLeakAcrossFailedLight: a Surface that draws random() after a failed light statement takes the key it would
# have taken without that statement. Seven checks in one entry: the control rendered twice (the scene is deterministic,
# so a red result is a key and not noise) and each of the six variants (LightSource / AreaLightSource with "null", a
# missing shader and a wrong-type shader, handle 7) against the control. One pass condition for all: byte-identical.
# The missing and wrong-type variants report an error by design, so orender exits 255 on them after writing the image:
# their pairs carry ALLOW_ERROR_EXIT (the "null" variants exit 0 and do not).
set(_leak_dir scenes/leak)
set(_leak_pairs "${_leak_dir}/leak-control.rib|${_leak_dir}/leak-control.rib")
foreach(_kind null missing wrongtype)
    set(_leak_opt "")
    if(NOT _kind STREQUAL "null")
        set(_leak_opt "|ALLOW_ERROR_EXIT")
    endif()
    foreach(_stmt light arealight)
        list(APPEND _leak_pairs "${_leak_dir}/leak-control.rib|${_leak_dir}/leak-${_kind}-${_stmt}.rib${_leak_opt}")
    endforeach()
endforeach()
al_render_pair_test(LightKey_NoLeakAcrossFailedLight PAIRS ${_leak_pairs} EXPECT_EQUAL LABELS "state")

# ---- Phase 4: FR-014, the keyed draws make an image independent of the thread count (needs more than one bucket: 128 x 128 at the
# default 16 x 16 bucket size; the 8 x 8 probe scenes are one bucket and cannot see a shared draw sequence) -----------------
al_render_pair_test(AreaLight_ThreadsIdentical PAIRS scenes/threads/arealight-threads-quad-raytrace.rib|scenes/threads/arealight-threads-quad-raytrace.rib
    THREADS 1 THREADS_B 4 EXPECT_EQUAL LABELS "arealight;shading_parity")

# ---- Phase 4: Shading, the light-surface globals and the area estimator, moved out of the red block by T074 -------------------
# State_AreaLightVocabularyMirror: AreaLightMode (Shading) equals EAreaLightMode (Graphics State) value for value
al_executable(test_arealight_vocabulary_mirror test_vocabulary_mirror.cpp)
al_test(State_AreaLightVocabularyMirror test_arealight_vocabulary_mirror LABELS state)
# (the contract program ShadingContract_AreaLight{Interp,Jit} is registered by tests/shading_contract/CMakeLists.txt)


# ---- Phase 2: binding and the emitter registry (US1; FR-001 to FR-005), moved out of the red block by T029 and T036 --------
# AreaLightBinding_Scope: the slot and the registry across scopes, "null", nesting, two lights, D-9 (a failed statement closes the scope)
al_executable(test_arealight_binding_scope test_binding_scope.cpp)
al_test(AreaLightBinding_Scope test_arealight_binding_scope LABELS state)
# AreaLightBinding_ProceduralInstanceSolid: a DelayedReadArchive, an ObjectInstance and a solid each add one root.
# Registry half, and the resolution half (AL_057_RESOLUTION_HALF, enabled at T053 in Phase 3).
al_executable(test_arealight_binding_resolve test_binding_resolve.cpp)
target_compile_definitions(test_arealight_binding_resolve PRIVATE AL_057_RESOLUTION_HALF)
al_test(AreaLightBinding_ProceduralInstanceSolid test_arealight_binding_resolve LABELS state
    ARGS ${CMAKE_CURRENT_SOURCE_DIR}/scenes/archives)
# AreaLightBinding_NoFrame: AreaLightSource before WorldBegin warns once and binds nothing; no declaration with servers (A9)
al_executable(test_arealight_binding_noframe test_binding_noframe.cpp)
al_test(AreaLightBinding_NoFrame test_arealight_binding_noframe LABELS state)
# AreaLight_SamplingSites: the renderer-side call-site constants are distinct and above the compiler's ordinals (FR-008)
al_executable(test_arealight_sampling_sites test_area_light_sites.cpp)
al_test(AreaLight_SamplingSites test_arealight_sampling_sites LABELS common)

# ---- Phase 3: area sampling of polygons, meshes and subdivision surfaces (US2; FR-006 to FR-009), moved out of the red block by T053 ----
# Geometry only: primitives built directly, recorded as one light's roots, resolved and sampled through CEmitterSet.
# The shared checks and their pre-declared bounds: area_sampling_checks.h.
al_executable(test_arealight_area_sampling_polygon test_area_sampling_polygon.cpp)
al_test(AreaSampling_Polygon test_arealight_area_sampling_polygon LABELS geometry)
al_executable(test_arealight_area_sampling_mesh test_area_sampling_mesh.cpp)
al_test(AreaSampling_Mesh test_arealight_area_sampling_mesh LABELS geometry)
al_executable(test_arealight_area_sampling_subdiv test_area_sampling_subdiv.cpp)
al_test(AreaSampling_Subdivision test_arealight_area_sampling_subdiv LABELS geometry)
al_executable(test_arealight_area_sampling_reports test_area_sampling_reports.cpp)
al_test(AreaSampling_Reports test_arealight_area_sampling_reports LABELS geometry)

# ---- Phase 5: the controls, Option "arealight" and Attribute "arealight" (US5; FR-018 to FR-020, FR-027) --------------------------
# ShadingContract_AreaLightControls: the precedence table of resolveAreaLightControls (a pure function: it compiles on the Phase 4 tree)
al_executable(test_arealight_controls_resolve test_controls_resolve.cpp)
al_test(ShadingContract_AreaLightControls test_arealight_controls_resolve LABELS shading_parity)
# AreaLight_Controls_Render: the probes (tests/visual/arealight-probes.cmake, AreaLight_Controls_Render_*) and these byte-for-byte pairs:
# the draws depend on the resolved count only, so a precedence scene and a fast scene equal their twin that sets the count directly
foreach(_sfx "" "-slo")
    set(_c ../../examples/rib/tests)
    al_render_pair_test(AreaLight_Controls_Render_Pairs${_sfx}
        PAIRS ${_c}/arealight-controls-precedence-object${_sfx}.rib|${_c}/arealight-controls-samples-64${_sfx}.rib
              ${_c}/arealight-controls-precedence-light${_sfx}.rib|${_c}/arealight-controls-samples-64${_sfx}.rib
              ${_c}/arealight-controls-fast-16${_sfx}.rib|${_c}/arealight-controls-samples-4${_sfx}.rib
              ${_c}/arealight-controls-fast-object${_sfx}.rib|${_c}/arealight-controls-samples-4${_sfx}.rib
        EXPECT_EQUAL LABELS "arealight")
    # an -slo scene without the JIT would silently run the interpreter, a guaranteed pass: disabled then (GitHub #281)
    if("${_sfx}" STREQUAL "-slo" AND NOT OPENRENDER_HAVE_LLVM)
        set_tests_properties(AreaLight_Controls_Render_Pairs${_sfx} PROPERTIES DISABLED TRUE)
    endif()
endforeach()

# AreaLight_Controls_Parse: tokens, errors, read-back, the writer round trip (moved out of the red block by T087)
al_executable(test_arealight_controls_parse test_controls_parse.cpp)
al_test(AreaLight_Controls_Parse test_arealight_controls_parse LABELS state)

# ---- Phase 6: soft shadows, self-exclusion, determinism (US4; FR-017, FR-018, FR-023 to FR-025) --------------------------------------
# The probes (AreaLightProbe_SoftShadow_*, AreaLight_SelfExclusion_*, AreaLight_Orientation_*, AreaLight_EmptySet_*) are generated into
# tests/visual/arealight-probes.cmake. The byte-for-byte tests:
set(_c ../../examples/rib/tests)
# AreaLight_ThreadIdentity: an image does not depend on the thread count (256 x 256 is 256 buckets): -t:1 against -t:4 on every hider
set(_ti_pairs "")
foreach(_kind quad mesh subdiv)
    foreach(_h reyes zbuffer raytrace)
        list(APPEND _ti_pairs ${_c}/arealight-softshadow-${_kind}-${_h}.rib|${_c}/arealight-softshadow-${_kind}-${_h}.rib)
    endforeach()
endforeach()
al_render_pair_test(AreaLight_ThreadIdentity PAIRS ${_ti_pairs} THREADS 1 THREADS_B 4 EXPECT_EQUAL LABELS "arealight;determinism" TIMEOUT 900)
# ... and two renders at -t:4 are identical (no race in the resolution or the draws)
al_render_pair_test(AreaLight_ThreadIdentity_Repeat PAIRS ${_ti_pairs} THREADS 4 EXPECT_EQUAL LABELS "arealight;determinism" TIMEOUT 900)
# AreaLight_ThreadIdentity_Delayed (research R4, the early-expansion risk): the emitter is a Procedural "DelayedReadArchive" of an archive that
# binds a Surface drawing random(); -t:1 against -t:4 on every hider, byte-identical
set(_dl_dir ${CMAKE_CURRENT_SOURCE_DIR}/scenes/delayed)
al_render_pair_test(AreaLight_ThreadIdentity_Delayed
    PAIRS scenes/delayed/arealight-threadid-delayed-reyes.rib|scenes/delayed/arealight-threadid-delayed-reyes.rib
          scenes/delayed/arealight-threadid-delayed-zbuffer.rib|scenes/delayed/arealight-threadid-delayed-zbuffer.rib
          scenes/delayed/arealight-threadid-delayed-raytrace.rib|scenes/delayed/arealight-threadid-delayed-raytrace.rib
    THREADS 1 THREADS_B 4 SUPPORT_FILES ${_dl_dir}/arealight-delayed-emitter.rib EXPECT_EQUAL LABELS "arealight;determinism" TIMEOUT 900)
# AreaLight_OccluderFlag (FR-023): AreaLight_OccluderFlag_{unflagged,optout}_{penumbra,umbra} (generated probes): an unflagged occluder and
# the transmission 0 opt-out leave the floor at the unoccluded closed form; the flagged one shades it (AreaLightProbe_SoftShadow_*, umbra)

# ---- Phase 7: quadric emitters (US6; FR-009 P2) -------------------------------------------------------------------------------
# AreaSampling_Quadrics (the seven quadrics, partial sweeps, the empty sphere, transforms that keep or lose the analytic sampler; it was red-first
# until the quadric samplers existed). The disk and sphere probes are generated (tests/visual/arealight-probes.cmake,
# AreaLightProbe_{Disk,Sphere}Irradiance[-slo]_*).
al_executable(test_arealight_area_sampling_quadrics test_area_sampling_quadrics.cpp)
al_test(AreaSampling_Quadrics test_arealight_area_sampling_quadrics LABELS geometry)

# ---- Phase 8: photon emission from a bound light (US8; FR-013) -----------------------------------------------------------------
# AreaLight_PhotonSmoke: two orender processes (a classic spotlight alone, and the spotlight plus a bound quad light) and the photon maps they
# write (.gpm, read with tests/gi_determinism/gi_detkit.h); it needs no new API, so it is registered at once and its red evidence is a failing run.
add_executable(test_arealight_photon_smoke test_photon_smoke.cpp)
target_compile_features(test_arealight_photon_smoke PRIVATE cxx_std_20)
target_include_directories(test_arealight_photon_smoke PRIVATE ${CMAKE_SOURCE_DIR}/tests)
al_test(AreaLight_PhotonSmoke test_arealight_photon_smoke LABELS "photon_map" TIMEOUT 300
    ARGS $<TARGET_FILE:orender> ${CMAKE_CURRENT_SOURCE_DIR}/scenes/photon ${CMAKE_CURRENT_BINARY_DIR}/work/AreaLight_PhotonSmoke)
set_property(TEST AreaLight_PhotonSmoke APPEND PROPERTY DEPENDS orender)
# The .slo twin (tasks.md T159; FR-013: the illumination-hook path is honoured by the interpreter and by the JIT): the same program, the
# same pre-declared bounds, on the scenes of the same names with `-slo` that load their shaders as .slo. Disabled without the JIT, where a .slo scene
# would silently run the interpreter.
al_test(AreaLight_PhotonSmoke-slo test_arealight_photon_smoke LABELS "photon_map" TIMEOUT 300
    ARGS $<TARGET_FILE:orender> ${CMAKE_CURRENT_SOURCE_DIR}/scenes/photon ${CMAKE_CURRENT_BINARY_DIR}/work/AreaLight_PhotonSmoke-slo -slo)
set_property(TEST AreaLight_PhotonSmoke-slo APPEND PROPERTY DEPENDS orender)
if(NOT OPENRENDER_HAVE_LLVM)
    set_tests_properties(AreaLight_PhotonSmoke-slo PROPERTIES DISABLED TRUE)
endif()

# ---- Phase 12: the emitter seen and lit (tasks.md T164, T165; FR-024, FR-025, T092 (c)) -------------------------------------------------
# AreaLight_EmitterPixels: a camera-visible emitter's pixels are what its own Surface makes of them, with the light bound, with
# `Attribute "arealight" "string mode" ["off"]` and with the same quad unbound (byte-identical images on the three hiders, constant and lit
# surfaces; the generated probes AreaLightProbe_EmitterPixels_* pin the values). AreaLight_EmitterClassicLight: the emitter still receives a
# classic light (bound against unbound, byte-identical; AreaLightProbe_EmitterClassicLight-* pin the value).
set(_c ../../examples/rib/tests)
set(_ep_pairs "")
set(_ec_pairs "")
foreach(_h reyes zbuffer raytrace)
    foreach(_t constant matte)
        list(APPEND _ep_pairs ${_c}/arealight-emitterpixels-${_t}-lit-${_h}.rib|${_c}/arealight-emitterpixels-${_t}-unbound-${_h}.rib
                              ${_c}/arealight-emitterpixels-${_t}-off-${_h}.rib|${_c}/arealight-emitterpixels-${_t}-unbound-${_h}.rib)
    endforeach()
    list(APPEND _ec_pairs ${_c}/arealight-emitterclassic-lit-${_h}.rib|${_c}/arealight-emitterclassic-unbound-${_h}.rib)
endforeach()
al_render_pair_test(AreaLight_EmitterPixels PAIRS ${_ep_pairs} EXPECT_EQUAL LABELS "arealight")
al_render_pair_test(AreaLight_EmitterClassicLight PAIRS ${_ec_pairs} EXPECT_EQUAL LABELS "arealight")

# AreaLight_EmitterBoundLight (T092 (c), second half): the emitter of one bound light receives another bound light (the generated probes
# AreaLightProbe_EmitterBoundLight_*: closed form of the other leaf's irradiance, light A off darkens leaf B only), and the image does not depend on the
# thread count (-t:1 against -t:4 on the 256 x 256 scene, every hider).
set(_eb_pairs "")
foreach(_h reyes zbuffer raytrace)
    list(APPEND _eb_pairs ${_c}/arealight-emitterbound-threads-${_h}.rib|${_c}/arealight-emitterbound-threads-${_h}.rib)
endforeach()
al_render_pair_test(AreaLight_EmitterBoundLight_ThreadIdentity PAIRS ${_eb_pairs} THREADS 1 THREADS_B 4 EXPECT_EQUAL LABELS "arealight;determinism" TIMEOUT 900)

# AreaLight_EmitterGrazing (T092, the curved-emitter case): one twisted bilinear patch as the emitter, seen by receivers at grazing angles, its own
# folds hiding part of it: the raytrace probes pin the closed form of the surface integral for the flagged (transmission 1) and the unflagged patch
# (AreaLightProbe_EmitterGrazing_*), and the flagged image equals the unflagged one byte for byte on every hider (the identity exclusion, not a ray bias).
set(_eg_pairs "")
foreach(_h reyes zbuffer raytrace)
    list(APPEND _eg_pairs ${_c}/arealight-emittergrazing-flagged-${_h}.rib|${_c}/arealight-emittergrazing-unflagged-${_h}.rib)
endforeach()
al_render_pair_test(AreaLight_EmitterGrazing PAIRS ${_eg_pairs} EXPECT_EQUAL LABELS "arealight")

# AreaLight_EmitterMotion (T095, assumption A8): a MotionBegin translating emitter under Shutter 0 1. The raytrace probes pin the time average of the
# closed forms of the emitter's pose (AreaLightProbe_EmitterMotion-raytrace_*: not the t = 0 pose's value), the raytrace image differs from the static
# t = 0 image, and the image does not depend on the thread count (-t:1 against -t:4, 128 x 128, every hider). Reyes and zbuffer shade a static receiver's
# grid once, at time 0 (the grid's shading time is a property of the receiver, not of the pixel sample), so on them the moving emitter acts at its t = 0 pose:
# AreaLight_EmitterMotion_GridTime records that as the behaviour with Option "shadingrate" "camerahits" "hits" (images equal the static t = 0 ones; GitHub #196,
# validation.md section 40). Spec 054 moved the registration to tests/cellshading/emittermotion.cmake, where the Option can be set; with "cells" reyes shades the
# receiver over the shutter (AreaLight_EmitterMotion_ShutterIntegrated).
set(_emt_pairs "")
foreach(_h reyes zbuffer raytrace)
    list(APPEND _emt_pairs ${_c}/arealight-emittermotion-threads-${_h}.rib|${_c}/arealight-emittermotion-threads-${_h}.rib)
endforeach()
al_render_pair_test(AreaLight_EmitterMotion PAIRS ${_c}/arealight-emittermotion-moving-raytrace.rib|${_c}/arealight-emittermotion-static0-raytrace.rib EXPECT_DIFFERENT LABELS "arealight")
al_render_pair_test(AreaLight_EmitterMotion_ThreadIdentity PAIRS ${_emt_pairs} THREADS 1 THREADS_B 4 EXPECT_EQUAL LABELS "arealight;determinism" TIMEOUT 900)

# ---- Phase 10: patches, patch meshes and NURBS (US7; FR-009 P3), design in validation.md section 28 ---------------------------------
# AreaSampling_Patches compiled on the Phase 9 tree and was red by a failing run; AreaSampling_PatchReports needed CEmitterSet::numFullyTrimmed and
# was red-first (its red evidence was the compile failure): both are plain tests now. The bilinear-patch probes are generated
# (tests/visual/arealight-probes.cmake, AreaLightProbe_PatchIrradiance[-slo]_*).
al_executable(test_arealight_area_sampling_patches test_area_sampling_patches.cpp)
al_test(AreaSampling_Patches test_arealight_area_sampling_patches LABELS geometry)
al_executable(test_arealight_area_sampling_patch_reports test_area_sampling_patch_reports.cpp)
al_test(AreaSampling_PatchReports test_arealight_area_sampling_patch_reports LABELS geometry)

# ---- Phase 11: the documents (US11; FR-033) -------------------------------------------------------------------------------------
# AreaLight_DocPaths: a cmake -P script over the maintained pages (no git call, no build tree); red until the documents are edited (T139 to T143).
add_test(NAME AreaLight_DocPaths COMMAND ${CMAKE_COMMAND} -DROOT=${CMAKE_SOURCE_DIR} -P ${CMAKE_CURRENT_SOURCE_DIR}/check_doc_paths.cmake)
set_tests_properties(AreaLight_DocPaths PROPERTIES TIMEOUT 60 LABELS "arealight;docs")

# ---- the test-local shaders ------------------------------------------------------------------------------------------------
get_property(_al_shader_outputs GLOBAL PROPERTY AL_SHADER_OUTPUTS)
add_custom_target(arealight_shaders ALL DEPENDS ${_al_shader_outputs})
