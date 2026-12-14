/**
 * lt_loop(): light shader (spec 041, Phase 7 test light)
 *
 * An illuminate in a loop: one saved entry per execution (Phase 8).
 */

light
lt_loop(float intensity = 1;
        color lightcolor = 1;
        float count = 3;)
{
    float i;
    for (i = 0; i < count; i += 1) {
        illuminate(point "shader" (i, 0, 0)) {
            Cl = intensity * lightcolor / count;
        }
    }
}
