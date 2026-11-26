# Spec 054 Phase 4 (tasks.md T077, FR-017a): spec 057's three AreaLightProbe_EmitterMotion-raytrace pixel probes, run on the cells copy of the scene
# (examples/rib/tests/cell-emittermotion-moving-raytrace.rib: 057's arealight-emittermotion-moving-raytrace.rib with the Option prepended; 057's scene and
# generator are unchanged). The expected values and the tolerances are spec 057's, copied unchanged from tests/visual/arealight-probes.cmake: the pixel
# is the time average of the closed forms of the emitter's pose. R7's prediction: all three pass (worst margin 4.4 sd). A failure is an FR-017a finding:
# reported, never re-captured and never a widened tolerance. Each probe runs in a directory of its own (Phase 5, T108: the three probes of one scene wrote and read the
# same TIFF, and under -j2 one test's render removed the file another was about to read: "Output TIF not found", no assertion changed).
set(_cell_em_dir ${CMAKE_CURRENT_BINARY_DIR}/work/emittermotion)
file(MAKE_DIRECTORY ${_cell_em_dir})
macro(add_cell_emittermotion_probe TEST X Y TOL)
    file(MAKE_DIRECTORY ${_cell_em_dir}/${TEST})
    add_test(NAME ${TEST}
        COMMAND test_pixel_probe $<TARGET_FILE:orender> ${CMAKE_SOURCE_DIR}/examples/rib/tests/cell-emittermotion-moving-raytrace.rib cell-emittermotion-moving-raytrace.tif ${X} ${Y} ${TOL} ${ARGN}
        WORKING_DIRECTORY ${_cell_em_dir}/${TEST})
    set_tests_properties(${TEST} PROPERTIES TIMEOUT 120 LABELS "cellshading;arealight;shading_parity" ENVIRONMENT "${CELL_ENV}" DEPENDS orender)
endmacro()
add_cell_emittermotion_probe(AreaLightProbe_EmitterMotion-raytrace-cells_x6y7 6 7 0.05653222336827297 1.0757231311666093)
add_cell_emittermotion_probe(AreaLightProbe_EmitterMotion-raytrace-cells_x5y7 5 7 0.04607348771196833 0.9753490480421482)
add_cell_emittermotion_probe(AreaLightProbe_EmitterMotion-raytrace-cells_x7y7 7 7 0.06958285773598295 1.1772186405419949)

# Spec 054 Phase 5 (tasks.md T094, NQ8, FR-017a): the same three pixel probes on REYES. examples/rib/tests/cell-emittermotion-moving-reyes.rib is 057's
# arealight-emittermotion-moving-reyes.rib with the Option prepended (gen_scenes.py); the scene is the raytrace one with `Hider "reyes"`, so the closed forms,
# the tolerances and the expected values are the three above (057's tools/probe_expected.py computed them; read, not edited). With cells the frame is not static
# for shading (the emitter moves), reyes shades the receiver at the strata and the pixel is the time average of the closed forms of the emitter's pose, as on
# raytrace; on the starting tree (and with hits) reyes shades at the t = 0 pose and the pixel is the t = 0 closed form (1.6065, 1.4071, 1.8274). R7 and R16
# predict a pass (worst margin about 4.4 sd); a failure is an FR-017a finding: reported, never re-captured and never a widened tolerance.
macro(add_cell_emittermotion_reyes_probe TEST X Y TOL)
    file(MAKE_DIRECTORY ${_cell_em_dir}/${TEST})
    add_test(NAME ${TEST}
        COMMAND test_pixel_probe $<TARGET_FILE:orender> ${CMAKE_SOURCE_DIR}/examples/rib/tests/cell-emittermotion-moving-reyes.rib cell-emittermotion-moving-reyes.tif ${X} ${Y} ${TOL} ${ARGN}
        WORKING_DIRECTORY ${_cell_em_dir}/${TEST})
    set_tests_properties(${TEST} PROPERTIES TIMEOUT 120 LABELS "cellshading;arealight;shading_parity" ENVIRONMENT "${CELL_ENV}" DEPENDS orender)
endmacro()
add_cell_emittermotion_reyes_probe(AreaLightProbe_EmitterMotion-reyes-cells_x6y7 6 7 0.05653222336827297 1.0757231311666093)
add_cell_emittermotion_reyes_probe(AreaLightProbe_EmitterMotion-reyes-cells_x5y7 5 7 0.04607348771196833 0.9753490480421482)
add_cell_emittermotion_reyes_probe(AreaLightProbe_EmitterMotion-reyes-cells_x7y7 7 7 0.06958285773598295 1.1772186405419949)

# AreaLight_EmitterMotion_ShutterIntegrated (NQ8): with cells, the moving emitter's reyes image differs from the static t = 0 one (the receiver is shaded over the
# shutter). 057's `AreaLight_EmitterMotion_GridTime` (tests/arealight) pins the same pair with hits, where the two are equal: it stays true for hits and is
# replaced at T104 only if the maintainer approves the diff.
cell_render_pair_test(AreaLight_EmitterMotion_ShutterIntegrated
    PAIRS ${_c}/arealight-emittermotion-moving-reyes.rib|${_c}/arealight-emittermotion-static0-reyes.rib
    PREPEND_A "Option \"shadingrate\" \"string camerahits\" [\"cells\"]" PREPEND_B "Option \"shadingrate\" \"string camerahits\" [\"cells\"]"
    EXPECT_DIFFERENT LABELS "arealight;state;visual")

# AreaLight_EmitterMotion_GridTime (spec 057's test, moved here by spec 054 T104): with Option "shadingrate" "camerahits" "hits" reyes and zbuffer shade a receiver's
# grid once, at time 0, so a moving emitter acts at its t = 0 pose: the moving and the static0 images are byte-identical (GitHub #196). Pinned to hits so that it stays
# true after the default flips; zbuffer's pair is equal under both values (RQ5), and the cells counterpart for reyes is AreaLight_EmitterMotion_ShutterIntegrated.
cell_render_pair_test(AreaLight_EmitterMotion_GridTime
    PAIRS ${_c}/arealight-emittermotion-moving-reyes.rib|${_c}/arealight-emittermotion-static0-reyes.rib
          ${_c}/arealight-emittermotion-moving-zbuffer.rib|${_c}/arealight-emittermotion-static0-zbuffer.rib
    PREPEND_A "Option \"shadingrate\" \"string camerahits\" [\"hits\"]" PREPEND_B "Option \"shadingrate\" \"string camerahits\" [\"hits\"]"
    EXPECT_EQUAL LABELS "arealight;state;visual")
