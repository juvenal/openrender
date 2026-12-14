/**
 * lt_cull_all(): light shader (spec 041, Phase 7 test light)
 *
 * An illuminate culled at every point by its own cone (axis and angle point away from the receivers): no entry is saved (Phase 8).
 */

light
lt_cull_all(float intensity = 1;
            color lightcolor = 1;
            point from = point "shader" (0, 0, 0);
            vector axis = vector (0, 0, -1);)
{
    illuminate(from, axis, 0.01) {
        Cl = intensity * lightcolor;
    }
}
