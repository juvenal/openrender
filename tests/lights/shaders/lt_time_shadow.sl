/**
 * lt_time_shadow(): light shader (spec 041, Phase 7 test light)
 *
 * Reads the global `time` and calls shadow(): the self-shadowing evidence is set in both formats (the .slo module also carries the time-globals node).
 */

light
lt_time_shadow(float intensity = 1;
               color lightcolor = 1;
               point from = point "shader" (0, 0, 0);)
{
    illuminate(from) {
        Cl = intensity * lightcolor * (1 - 0.5 * time) * (1 - shadow("raytrace", Ps));
    }
}
