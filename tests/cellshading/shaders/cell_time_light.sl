/*
 * cell_time_light(): a distant light whose intensity reads the shutter time. Spec 054, Phase 5 (ShadingTime_StaticDecision): a bound light that
 * reads `time` makes an open-shutter frame non-static for shading even when nothing moves.
 */
light
cell_time_light(float intensity = 1;
                point from = point "shader" (0, 0, 0);
                point to = point "shader" (0, 0, 1)) {
    solar(to - from, 0) {
        Cl = intensity * (0.5 + 0.5 * time);
    }
}
