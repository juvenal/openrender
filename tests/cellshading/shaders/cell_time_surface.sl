/*
 * cell_time_surface(): a surface shader that reads the shutter time. Spec 054, Phase 5 (ShadingTime_StaticDecision): a frame with
 * an open shutter whose bound shader reads `time` is not static for shading even when nothing moves, so the frame shades at
 * the strata; Ci carries (u, v, time).
 */
surface
cell_time_surface() {
    Ci = Os * color(u, v, time);
    Oi = Os;
}
