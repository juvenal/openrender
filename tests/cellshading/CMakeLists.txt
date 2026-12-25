# Spec 054 (ShadingRate in every hider): the cellshading tests. Label `cellshading` on every test here (ctest -L cellshading), plus
# the suite label each test names (state, geometry_contract, visual, parity, determinism, ...). Names as in
# specs/054-shading-rate-all-hiders/contracts/tests.md.
#
# Red-first convention (tasks.md "Conventions"), kept as specs 030 and 057 keep it: a test that cannot compile yet lives in its OWN
# executable inside `if(OPENRENDER_054_RED_TESTS)` (default OFF, tests/CMakeLists.txt), so it never breaks the build or another test; its
# red evidence is the build failure of that one target (configure with the option ON, build the target, then configure with it OFF; no
# second build tree). The task of the phase that creates the API moves the test's definition out of the block. A test that compiles (a
# render pair, a script, a scene check, a characterisation) is registered at once and its red evidence is a failing run.
#
# Every test runs in its own working directory (build/tests/cellshading/work/<ctest name>): the images and scenes they write never
# collide when ctest runs them in parallel. ORENDERHOME is the source root (no .orenderrc), SHADERS the test-local shaders then the
# build's compiled shaders, DISPLAYS the file driver, as the arealight tests do. No shader is added to shaders/ (the 137-shader count,
# tests/shaders/references and both shaders.sha256 files do not change): the test shaders live in tests/cellshading/shaders and are
# build steps here.

set(CELL_INCLUDES
    ${CMAKE_SOURCE_DIR}/src ${CMAKE_SOURCE_DIR}/src/ri ${CMAKE_SOURCE_DIR}/src/ri/parse
    ${CMAKE_SOURCE_DIR}/src/ri/state ${CMAKE_SOURCE_DIR}/src/ri/render ${CMAKE_SOURCE_DIR}/src/ri/hiders
    ${CMAKE_SOURCE_DIR}/src/ri/transport ${CMAKE_SOURCE_DIR}/src/ri/geometry ${CMAKE_SOURCE_DIR}/src/ri/texture
    ${CMAKE_SOURCE_DIR}/src/ri/output ${CMAKE_SOURCE_DIR}/src/ri/core ${CMAKE_SOURCE_DIR}/src/ri/dataviewer
    ${CMAKE_SOURCE_DIR}/src/libshader/shading ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/tests/geometry_contract ${CMAKE_SOURCE_DIR}/tests/unit/csg)
set(CELL_SHADER_DIR ${CMAKE_CURRENT_BINARY_DIR}/shaders)
# The shader path also lists the visual and arealight suites' test shaders (a scene of theirs binds them). GEOMETRIES and TEXTURES are the visual suite's (tests/visual/CMakeLists.txt): a scene may name a geometry file or a texture that lives beside the scenes
set(CELL_ENV "SHADERS=${CELL_SHADER_DIR}:${CMAKE_BINARY_DIR}/tests/visual/shaders:${CMAKE_BINARY_DIR}/tests/arealight/shaders:${OPENRENDER_TEST_SHADERPATH};ORENDERHOME=${CMAKE_SOURCE_DIR};DISPLAYS=$<TARGET_FILE_DIR:file>;GEOMETRIES=${CMAKE_SOURCE_DIR}/geometry;TEXTURES=${CMAKE_SOURCE_DIR}/examples/rib/tests:${CMAKE_SOURCE_DIR}/tests/unit/image_input/fixtures:${CMAKE_SOURCE_DIR}/tests/unit/texture_tile/fixtures")
file(MAKE_DIRECTORY ${CELL_SHADER_DIR})

# cell_executable(<target> <source>...): a test program that links the renderer (the Phase 1 tests and later)
function(cell_executable target)
    add_executable(${target} ${ARGN})
    target_compile_features(${target} PRIVATE cxx_std_20)
    target_include_directories(${target} PRIVATE ${CELL_INCLUDES})
    target_link_libraries(${target} PRIVATE ribRender libshader_shading openrendercommon)
    add_dependencies(${target} cellshading_shaders openrender_shaders)
endfunction()

# cell_test(<ctest name> <executable> [TIMEOUT s] [LABELS l...] [ARGS a...])
function(cell_test name exe)
    cmake_parse_arguments(ARG "" "TIMEOUT" "LABELS;ARGS" ${ARGN})
    if(NOT ARG_TIMEOUT)
        set(ARG_TIMEOUT 120)
    endif()
    set(work ${CMAKE_CURRENT_BINARY_DIR}/work/${name})
    file(MAKE_DIRECTORY ${work})
    add_test(NAME ${name} COMMAND ${exe} ${ARG_ARGS} WORKING_DIRECTORY ${work})
    set_tests_properties(${name} PROPERTIES TIMEOUT ${ARG_TIMEOUT} LABELS "cellshading;${ARG_LABELS}" ENVIRONMENT "${CELL_ENV}")
endfunction()

# cell_shader(<name>): compiles tests/cellshading/shaders/<name>.sl into ${CELL_SHADER_DIR}: <name>.rslo always, <name>.slo with the
# JIT (the way tests/arealight/CMakeLists.txt does). Collected in the cellshading_shaders target.
set_property(GLOBAL PROPERTY CELL_SHADER_OUTPUTS "")
function(cell_shader name)
    set(sl ${CMAKE_CURRENT_SOURCE_DIR}/shaders/${name}.sl)
    set(outs ${CELL_SHADER_DIR}/${name}.rslo)
    add_custom_command(
        OUTPUT ${CELL_SHADER_DIR}/${name}.rslo
        COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${sl} -DOUT=${CELL_SHADER_DIR}/${name}.rslo
                -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
        DEPENDS ${sl} oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
        WORKING_DIRECTORY ${CELL_SHADER_DIR}
        COMMENT ""
        VERBATIM)
    if(OPENRENDER_HAVE_LLVM)
        add_custom_command(
            OUTPUT ${CELL_SHADER_DIR}/${name}.slo
            COMMAND ${CMAKE_COMMAND} -DOSHADER=$<TARGET_FILE:oshader> -DSRC=${sl} -DOUT=${CELL_SHADER_DIR}/${name}.slo
                    -DINCDIR=${CMAKE_SOURCE_DIR}/shaders/includes -DJIT=ON -P ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
            DEPENDS ${sl} oshader ${CMAKE_SOURCE_DIR}/CMake/CompileShader.cmake
            WORKING_DIRECTORY ${CELL_SHADER_DIR}
            COMMENT ""
            VERBATIM)
        list(APPEND outs ${CELL_SHADER_DIR}/${name}.slo)
    endif()
    set_property(GLOBAL APPEND PROPERTY CELL_SHADER_OUTPUTS ${outs})
endfunction()

# cell_render_pair_test(<ctest name> PAIRS <sceneA|sceneB>... [EXPECT_EQUAL|EXPECT_DIFFERENT] [LABELS l...] [THREADS n] [TIMEOUT s])
# Scenes are paths relative to this directory. Drives render_pair.cmake: every pair is rendered with orender and compared byte
# for byte; EXPECT_EQUAL (default) passes when every pair is identical, EXPECT_DIFFERENT when every pair differs. No Phase 0 test uses
# it; the later phases' render pairs do (the function is defined here so they add no scaffolding).
function(cell_render_pair_test name)
    cmake_parse_arguments(ARG "EXPECT_EQUAL;EXPECT_DIFFERENT" "THREADS;THREADS_B;TIMEOUT;PREPEND_A;PREPEND_B" "PAIRS;LABELS" ${ARGN})
    if(NOT ARG_TIMEOUT)
        set(ARG_TIMEOUT 300)
    endif()
    if(ARG_EXPECT_DIFFERENT)
        set(expect DIFFERENT)
    else()
        set(expect EQUAL)
    endif()
    set(pairs "")
    foreach(p IN LISTS ARG_PAIRS)
        string(REPLACE "|" ";" ab "${p}")
        list(GET ab 0 a)
        list(GET ab 1 b)
        list(APPEND pairs "${CMAKE_CURRENT_SOURCE_DIR}/${a}|${CMAKE_CURRENT_SOURCE_DIR}/${b}")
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
    if(ARG_PREPEND_A)
        list(APPEND args "-DPREPEND_A=${ARG_PREPEND_A}")
    endif()
    if(ARG_PREPEND_B)
        list(APPEND args "-DPREPEND_B=${ARG_PREPEND_B}")
    endif()
    add_test(NAME ${name} COMMAND ${CMAKE_COMMAND} ${args} -P ${CMAKE_CURRENT_SOURCE_DIR}/render_pair.cmake
        WORKING_DIRECTORY ${work})
    set_tests_properties(${name} PROPERTIES TIMEOUT ${ARG_TIMEOUT} LABELS "cellshading;${ARG_LABELS}" ENVIRONMENT "${CELL_ENV}")
endfunction()

# ---- Phase 0: the characterisation tests (tasks.md T018, T019): they pin today's behaviour and are green on arrival ------------
# Thresholds, from the first run on the synced tree (validation.md section 3). Q11: the raytrace (u, v) of a 2 x 2 bilinear mesh is up to 0.25 off
# the true parameter, reyes's within a pixel, a single patch agrees to 6e-8. Q12: the static AOV differs from the colour by 0.0607 (the
# micropolygon's step 1/16 times u v), the moving frame by exactly 0. Each test is written to flip when its defect is fixed.
set(CELL_BILINEAR_MESH_MIN 0.1)
set(CELL_BILINEAR_SINGLE_MAX 1e-5)
set(CELL_AOV_MOVING_MAX 1e-6)
cell_shader(cell_uv_surface)
cell_shader(cell_aov_surface)
cell_shader(cell_probe_surface)
cell_shader(cell_p_surface)
cell_shader(cell_width_surface)
cell_shader(cell_deriv_surface)
cell_shader(cell_mirror_surface)
cell_shader(cell_hidden_trace_surface)
cell_shader(cell_time_surface)
cell_shader(cell_time_light)
cell_shader(cell_shadow_surface)
cell_shader(cell_env_surface)
cell_shader(cell_transmission_surface)
cell_shader(cell_visibility_surface)
cell_shader(cell_dtime_surface)
cell_shader(cell_shutter_time_surface)
cell_shader(cell_dpdtime_surface)
cell_shader(cell_shadow_light)
cell_shader(cell_transmission_light)
cell_shader(cell_visibility_light)
cell_shader(cell_space_surface)
cell_shader(cell_space_default_surface)
cell_shader(cell_space_default_light)
cell_shader(cell_space_light_probe_surface)
cell_shader(cell_ambient_default_light)
cell_shader(cell_ambient_probe_surface)

add_executable(test_characterize test_characterize.cpp)
target_compile_features(test_characterize PRIVATE cxx_std_20)
target_include_directories(test_characterize PRIVATE ${CMAKE_SOURCE_DIR}/tests/visual)
target_link_libraries(test_characterize PRIVATE TIFF::TIFF)

# Q11 (research R2; GitHub #224): the bilinear patch mesh parameter. Arguments: <min mesh difference> <max single-patch difference>.
cell_test(Cell_Characterize_BilinearMeshParameter test_characterize
    LABELS "visual;characterization"
    ARGS bilinear-mesh $<TARGET_FILE:orender> ${CMAKE_CURRENT_SOURCE_DIR}/scenes ${CELL_BILINEAR_MESH_MIN} ${CELL_BILINEAR_SINGLE_MAX})
# Q12 (research R8, GitHub #210): the static fourth corner, fixed on master at sync 3: both frames are held to the moving bound. Arguments: <max static difference> <max moving difference>.
cell_test(Cell_Characterize_StaticAovFourthCorner test_characterize
    LABELS "visual;characterization"
    ARGS static-aov $<TARGET_FILE:orender> ${CMAKE_CURRENT_SOURCE_DIR}/scenes ${CELL_AOV_MOVING_MAX} ${CELL_AOV_MOVING_MAX})

# ---- Phase 1 (tasks.md T027 to T030): tests that compile against the starting tree ------------------------------------------------
# CellShade_ReyesByteIdentical: every scene of reyes-identity-scenes.txt renders to the hashes recorded before the Phase 1 refactor
# (reference/<platform>/reyes-hashes.sha256, one file per platform). Green on arrival; red by a mutation of CReyes::shadeGrid.
find_program(CELL_PYTHON NAMES python3 python)
if(CELL_PYTHON)
    if(APPLE)
        set(_cell_platform macos)
    else()
        set(_cell_platform linux)
    endif()
    add_test(NAME CellShade_ReyesByteIdentical
        COMMAND ${CELL_PYTHON} -I ${CMAKE_CURRENT_SOURCE_DIR}/reyes_identity.py $<TARGET_FILE:orender> ${CMAKE_SOURCE_DIR} ${CMAKE_BINARY_DIR} ${_cell_platform}
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/work)
    set_tests_properties(CellShade_ReyesByteIdentical PROPERTIES TIMEOUT 600 LABELS "cellshading;visual" ENVIRONMENT "${CELL_ENV}")
endif()
file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/work)

# CellOption_ReyesStaticFrames (FR-050, US4): reyes and zbuffer scenes that are static for shading render byte for byte the same with
# `hits` and with `cells`, the open-shutter controls (arealight-emittermotion-static0-*, blobby-motion-still-*; NQ1) among them. Phase 5 tightens the list to
# the frames that are static for shading (FR-050: the others differ with `cells` from the flip on) and adds an open shutter with nothing moving and a moving object
# under a closed shutter (cell-strata-static-reyes, cell-strata-closed-reyes). Red
# today by a failing run: the Option does not exist, so a prepended line makes orender exit with an error.
set(_c ../../examples/rib/tests)
set(_cell_static_pairs "")
foreach(_s torus-reyes torus-partial-reyes teapot-matte-reyes blobby-tube-reyes blobby-tube-zbuffer csg-hero-displaced-reyes
           csg-coincident-union-zbuffer camerahitmode-primitive-points-zbuffer points-shaded-zbuffer shading-interpolation-constant-zbuffer
           shading-interpolation-opacity-reyes depth-analytic-mid-reyes dof-shading-rate-default-zbuffer nupatch-vase-untrimmed
           sphere-gather-reyes subdiv-facevarying-seam-reyes arealight-emittermotion-static0-reyes arealight-emittermotion-static0-zbuffer
           blobby-motion-still-reyes blobby-motion-still-zbuffer cell-strata-static-reyes cell-strata-closed-reyes)
    list(APPEND _cell_static_pairs ${_c}/${_s}.rib|${_c}/${_s}.rib)
endforeach()
cell_render_pair_test(CellOption_ReyesStaticFrames PAIRS ${_cell_static_pairs}
    PREPEND_A "Option \"shadingrate\" \"string camerahits\" [\"hits\"]" PREPEND_B "Option \"shadingrate\" \"string camerahits\" [\"cells\"]"
    EXPECT_EQUAL LABELS "state;visual" TIMEOUT 900)

# ---- Phase 1 (tasks.md T033 to T042): the tests whose API the phase creates; each left the red-tests block with the task that made it compile ----
set(_cell_include_extra ${CMAKE_SOURCE_DIR}/tests/unit/motion ${CMAKE_SOURCE_DIR}/src/ri/state ${CMAKE_SOURCE_DIR}/src/ri/geometry)

# CellOption_Parse, _RibRoundTrip, _FrameParams (T027): RI_SHADINGRATE_OPTION, CameraHitShading, COptions::cameraHits, FrameParams::cameraHits
cell_executable(test_cell_option test_option.cpp)
foreach(_mode parse:Parse roundtrip:RibRoundTrip frameparams:FrameParams)
    string(REPLACE ":" ";" _m ${_mode})
    list(GET _m 0 _arg)
    list(GET _m 1 _n)
    cell_test(CellOption_${_n} test_cell_option LABELS state ARGS ${_arg})
endforeach()

# Geometry_FrustumEquivalence (T028): inFrustum(const CGeometryFrame &, ...)
cell_executable(test_cell_frustum_equivalence test_frustum_equivalence.cpp)
cell_test(Geometry_FrustumEquivalence test_cell_frustum_equivalence LABELS geometry_contract TIMEOUT 300)

# CellMap_Locate (T028): cellMap.h
cell_executable(test_cell_cellmap_locate test_cellmap_locate.cpp)
cell_test(CellMap_Locate test_cell_cellmap_locate LABELS geometry_contract)
cell_test(CellMap_LocateCached test_cell_cellmap_locate LABELS geometry_contract ARGS cached) # Q10 (Phase 7): the hinted lookup equals the lookup from the root

# CellMap_RoundTrip_<kind> (T029): cellMap.h and CSurface::hitParameters
cell_executable(test_cell_cellmap_roundtrip test_cellmap_roundtrip.cpp)
target_include_directories(test_cell_cellmap_roundtrip PRIVATE ${_cell_include_extra})
foreach(_kind triangle quad sphere cone cylinder disk paraboloid hyperboloid torus bilinear bilinear-mesh bicubic nurbs nurbs-trimmed subdiv blobby)
    cell_test(CellMap_RoundTrip_${_kind} test_cell_cellmap_roundtrip LABELS geometry_contract ARGS ${_kind})
endforeach()

# ---- the red-tests block: each later test whose API does not exist yet is its own executable in here ----------------------------
# CellHidden_TraceBound (GitHub #279): a mirror traces from the vertices of the quads the camera hits, not from every vertex of the cells it shades (the far side of a
# closed surface at its silhouette, back-facing vertices). The scene is the replay scene of spec 026 with a mirror sphere; the bound is 5 times what `hits` traces (36 rays; master with `cells` traces 30,036, the fix 116).
set(CELL_TRACE_BOUND_RATIO 5)
add_test(NAME CellHidden_TraceBound
    COMMAND ${CMAKE_COMMAND} -DORENDER=$<TARGET_FILE:orender> -DSCENE=${CMAKE_CURRENT_SOURCE_DIR}/scenes/hidden-vertices-trace-raytrace.rib
            -DMAX_RATIO=${CELL_TRACE_BOUND_RATIO} -P ${CMAKE_CURRENT_SOURCE_DIR}/trace_bound.cmake
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/work)
file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/work/CellHidden_TraceBound)
set_tests_properties(CellHidden_TraceBound PROPERTIES TIMEOUT 600 LABELS "cellshading;raytrace" ENVIRONMENT "${CELL_ENV}"
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/work/CellHidden_TraceBound)

# CellShade_GridObserver (T039): the grid-shade observer reports every full grid shading and no displacement-only one (own test: T032 approval)
cell_executable(test_cell_grid_observer test_grid_observer.cpp)
cell_test(CellShade_GridObserver test_cell_grid_observer LABELS visual TIMEOUT 300)

# ---- Phase 2 (tasks.md T051 to T054): the cell scenes through the grid-shade observer. Red on the starting tree: a raytrace camera hit is shaded
# per hit, so no raytrace run reports a grid. One program, one mode per test (test_cell_shading.cpp)
find_package(TIFF REQUIRED)
cell_executable(test_cell_shading test_cell_shading.cpp)
target_link_libraries(test_cell_shading PRIVATE TIFF::TIFF)
add_dependencies(test_cell_shading implicit_moving_sphere dlo_sphere)
set(_cell_scene_dir ${CMAKE_SOURCE_DIR}/examples/rib/tests)
function(cell_shading_test name)
    cell_test(${name} test_cell_shading LABELS visual TIMEOUT 600 ARGS ${_cell_scene_dir} ${ARGN})
endfunction()
foreach(_kind triangle quad bilinear bicubic patchmesh nurbs nurbs-trimmed sphere cone cylinder disk paraboloid hyperboloid torus subdiv blobby instance procedural csgleaf
              displaced defaultsurface)
    string(SUBSTRING ${_kind} 0 1 _first)
    string(TOUPPER ${_first} _first)
    string(SUBSTRING ${_kind} 1 -1 _rest)
    cell_shading_test(CellSet_${_first}${_rest} set ${_kind})
endforeach()
cell_shading_test(CellSet_Silhouette silhouette)
cell_shading_test(CellShade_Transparency transparency)
cell_shading_test(CellShade_AovChannels aov)
cell_shading_test(CellFoot_Width foot-width $<TARGET_FILE:implicit_moving_sphere> $<TARGET_FILE:dlo_sphere>)
cell_shading_test(CellShade_OneHitPerPixel one-hit)
cell_shading_test(CellFoot_Deriv foot-deriv)
include(${CMAKE_CURRENT_SOURCE_DIR}/emittermotion.cmake) # T077: spec 057's emitter-motion probes on the cells copy of the scene
include(${CMAKE_CURRENT_SOURCE_DIR}/shutterspace.cmake) # GitHub #278: coordinate systems at the shading time
include(${CMAKE_CURRENT_SOURCE_DIR}/shuttertime.cmake) # GitHub #107: `time` on a shutter that is not one unit long
# ---- Phase 4 (tasks.md T075, T076): the time strata, the GI cache and the crop ----
cell_shading_test(CellTime_Static time-static)
cell_shading_test(CellTime_Motion time-motion)
cell_shading_test(CellGi_RecordsAgree gi)
cell_shading_test(CellCrop_Equals crop)
cell_shading_test(CellFoot_SecondaryUnchanged foot-secondary)
cell_shading_test(CellMap_LayoutEqualsReyes layout)
cell_shading_test(CellRate_CountsIndependentOfSamples rate)
cell_shading_test(CellShade_OncePerGrid once)
cell_shading_test(CellShade_Fallback fallback $<TARGET_FILE:implicit_moving_sphere> $<TARGET_FILE:dlo_sphere>)
cell_shading_test(CellShade_SparseLargeObject sparse)
cell_shading_test(CellInterp_TiltedPlaneResidual tilted)
cell_shading_test(CellMap_ConstantInterpolation constant)
cell_shading_test(CellShade_MatteDepth matte)

# ---- Phase 5 (tasks.md T092 to T094): REYES over the shutter. The first four are registered at once and red by a failing run; ShadingTime_StaticDecision needs
# frameShadingTime.h, so it was the block's one executable until T098 created the header ----
cell_shading_test(CellTime_OpenShutterStatic time-openstatic)
cell_shading_test(ReyesStrata_Times strata-times)
cell_shading_test(ZbufferTime0_Unchanged strata-zbuffer)
cell_shading_test(ReyesStrata_ConstantComposes strata-constant)
# ReyesStrata_StaticFramesByteIdentical (FR-050, FR-061): every reyes frame that is static for shading renders byte for byte the same with `cells` and with
# `hits`: the open-shutter controls of the shutter-scene list (arealight-emittermotion-static0, blobby-motion-still), an open shutter with nothing moving and a
# moving object under a closed shutter (cell-strata-static, cell-strata-closed). Green on arrival; red by a mutation that applies the strata to a static frame.
set(_cell_strata_static_pairs "")
foreach(_s arealight-emittermotion-static0-reyes blobby-motion-still-reyes cell-strata-static-reyes cell-strata-closed-reyes)
    list(APPEND _cell_strata_static_pairs ${_c}/${_s}.rib|${_c}/${_s}.rib)
endforeach()
cell_render_pair_test(ReyesStrata_StaticFramesByteIdentical PAIRS ${_cell_strata_static_pairs}
    PREPEND_A "Option \"shadingrate\" \"string camerahits\" [\"hits\"]" PREPEND_B "Option \"shadingrate\" \"string camerahits\" [\"cells\"]"
    EXPECT_EQUAL LABELS "state;visual" TIMEOUT 900)

# CellShade_NetworkIdentity (Phase 7, the -P:N note of Phase 5): a frame that is not static for shading, rendered with cells at -t:1 and by two network
# servers (-P:2), byte for byte. A server reads the same scene and makes the same "static for shading" decision from its own addObject; nothing travels on
# the wire for it. The reyes strata, the raytrace strata and the deforming patch mesh of the line-up's FINDING
cell_render_pair_test(CellShade_NetworkIdentity PAIRS
    ${_c}/cell-strata-motion-reyes-cells.rib|${_c}/cell-strata-motion-reyes-cells.rib
    ${_c}/cell-strata-constant-raytrace.rib|${_c}/cell-strata-constant-raytrace.rib
    ${_c}/parity/motion-patches-deform-cells-raytrace.rib|${_c}/parity/motion-patches-deform-cells-raytrace.rib
    THREADS 1 THREADS_B P:2 EXPECT_EQUAL LABELS "state;visual" TIMEOUT 600)

# ShadingTime_StaticDecision (T092; left the red-tests block with T098, which created frameShadingTime.h)
cell_executable(test_cell_static_decision test_static_decision.cpp)
cell_test(ShadingTime_StaticDecision test_cell_static_decision LABELS state TIMEOUT 300)

if(OPENRENDER_054_RED_TESTS)
    # (empty: the Phase 5 tests have moved out)
endif()

# ShadingTime_ShadowStill_<format> (spec 060, Phase 7, T104): a shader that only calls shadow(), environment(), transmission() or visibility() does not make a still
# frame non-static for shading; an explicit read of time, dtime or dPdtime and any motion still do.
cell_executable(test_cell_shadow_still test_shadow_still.cpp)
cell_test(ShadingTime_ShadowStill_rslo test_cell_shadow_still LABELS state TIMEOUT 600 ARGS rslo)
if(OPENRENDER_HAVE_LLVM)
    cell_test(ShadingTime_ShadowStill_slo test_cell_shadow_still LABELS state TIMEOUT 600 ARGS slo)
endif()

# ---- Phase 6 (tasks.md T111, T112): the documents and the parity measurement of the cell path (inert: no source or reference changes) ----
# Cell_DocPaths: a cmake -P script over the four documents (no git call, no build tree); red until the documents are written (T115 to T118)
add_test(NAME Cell_DocPaths COMMAND ${CMAKE_COMMAND} -DROOT=${CMAKE_SOURCE_DIR} -P ${CMAKE_CURRENT_SOURCE_DIR}/check_doc_paths.cmake)
set_tests_properties(Cell_DocPaths PROPERTIES TIMEOUT 60 LABELS "cellshading;docs")

# The parity of the cell path (SC-003): REYES against the raytrace hider with Option "shadingrate" "camerahits" "cells" in the scene (tests/visual's test_hider_parity,
# 8 x 8 block-average difference). All three register at threshold 20, never widened: Parity_flatshade-cells and Parity_aov-cells keep the threshold of the original tests,
# Parity_hifreq-cells takes the default one (a tighter one is proposed at the flip's PAUSE after the scene's run-to-run noise is measured). The `hits` twin of the
# high-frequency scene (examples/rib/tests/parity/hifreq-raytrace.rib) is NOT a test: its measurement (21.92 against the cells' 0.02) is the evidence recorded in validation.md and
# HIDER_PARITY.md; `test_hider_parity <orender> hifreq-reyes.rib hifreq-reyes.tif hifreq-raytrace.rib hifreq-raytrace.tif` repeats it.
function(cell_parity_test name ribA outA ribB outB threshold)
    set(work ${CMAKE_CURRENT_BINARY_DIR}/work/Parity_${name})
    file(MAKE_DIRECTORY ${work})
    add_test(NAME Parity_${name}
        COMMAND test_hider_parity $<TARGET_FILE:orender> ${CMAKE_SOURCE_DIR}/${ribA} ${outA} ${CMAKE_SOURCE_DIR}/${ribB} ${outB} ${threshold}
        WORKING_DIRECTORY ${work})
    set_tests_properties(Parity_${name} PROPERTIES TIMEOUT 360 LABELS "cellshading;parity;regression" ENVIRONMENT "${CELL_ENV}" DEPENDS orender)
endfunction()
set(_cp examples/rib/tests/parity)
cell_parity_test(flatshade-cells ${_cp}/flatshade-reyes.rib flatshade-reyes.tif ${_cp}/flatshade-cells-raytrace.rib flatshade-cells-raytrace.tif 20)
cell_parity_test(aov-cells ${_cp}/aov-reyes.rib aov-reyes.tif ${_cp}/aov-cells-raytrace.rib aov-cells-raytrace.tif 20)
cell_parity_test(hifreq-cells ${_cp}/hifreq-reyes.rib hifreq-reyes.tif ${_cp}/hifreq-cells-raytrace.rib hifreq-cells-raytrace.tif 2) # T133 (maintainer, 2026-11-28): lowered from 20; measured 0.02 at every seed, reseeded noise 0.72 to 0.80
# Phase 7 (the line-up's FINDING): a deforming bicubic patch with camera hits on cells on both hiders, at the threshold of Parity_motion-patches-deform (20, not
# widened). Red on the tree before the fix (64.14): the deforming mesh's vertex motion keys were not seen by the frame's "static for shading" decision, so the
# frame was shaded at time 0 only on reyes and on cells
cell_parity_test(motion-patches-deform-cells ${_cp}/motion-patches-deform-cells-reyes.rib motion-patches-deform-cells-reyes.tif ${_cp}/motion-patches-deform-cells-raytrace.rib motion-patches-deform-cells-raytrace.tif 20)

get_property(_cell_shader_outputs GLOBAL PROPERTY CELL_SHADER_OUTPUTS)
add_custom_target(cellshading_shaders ALL DEPENDS ${_cell_shader_outputs})
