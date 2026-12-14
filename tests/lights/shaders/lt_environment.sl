/**
 * lt_environment(): light shader (spec 041, Phase 7 test light)
 *
 * Calls environment() and nothing else of the four builtins: no shipped light does, so without this light a missing `environment` in the evidence list would go unseen.
 */

light
lt_environment(float intensity = 1;
               color lightcolor = 1;
               point from = point "shader" (0, 0, 0);)
{
    illuminate(from) {
        Cl = intensity * lightcolor * environment("raytrace", vector (0, 0, 1));
    }
}
