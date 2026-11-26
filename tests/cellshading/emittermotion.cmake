# Spec 054 Phase 4 (tasks.md T077, FR-017a): spec 057's three AreaLightProbe_EmitterMotion-raytrace pixel probes, run on the cells copy of the scene
# (examples/rib/tests/cell-emittermotion-moving-raytrace.rib: 057's arealight-emittermotion-moving-raytrace.rib with the Option prepended; 057's scene and
# generator are unchanged). The expected values and the tolerances are spec 057's, copied unchanged from tests/visual/arealight-probes.cmake: the pixel
# is the time average of the closed forms of the emitter's pose. R7's prediction: all three pass (worst margin 4.4 sd). A failure is an FR-017a finding:
# reported, never re-captured and never a widened tolerance.
set(_cell_em_dir ${CMAKE_CURRENT_BINARY_DIR}/work/emittermotion)
file(MAKE_DIRECTORY ${_cell_em_dir})
macro(add_cell_emittermotion_probe TEST X Y TOL)
    add_test(NAME ${TEST}
        COMMAND test_pixel_probe $<TARGET_FILE:orender> ${CMAKE_SOURCE_DIR}/examples/rib/tests/cell-emittermotion-moving-raytrace.rib cell-emittermotion-moving-raytrace.tif ${X} ${Y} ${TOL} ${ARGN}
        WORKING_DIRECTORY ${_cell_em_dir})
    set_tests_properties(${TEST} PROPERTIES TIMEOUT 120 LABELS "cellshading;arealight;shading_parity" ENVIRONMENT "${CELL_ENV}" DEPENDS orender)
endmacro()
add_cell_emittermotion_probe(AreaLightProbe_EmitterMotion-raytrace-cells_x6y7 6 7 0.05653222336827297 1.0757231311666093)
add_cell_emittermotion_probe(AreaLightProbe_EmitterMotion-raytrace-cells_x5y7 5 7 0.04607348771196833 0.9753490480421482)
add_cell_emittermotion_probe(AreaLightProbe_EmitterMotion-raytrace-cells_x7y7 7 7 0.06958285773598295 1.1772186405419949)
