/**
 * lt_solar_delta(): light shader (spec 041, Phase 7 test light)
 *
 * solar(axis, 0): one direction (a delta light; the cone marker is false).
 */

light
lt_solar_delta(float intensity = 1;
               color lightcolor = 1;
               vector axis = vector (0, 0, 1);
               string __category = "";)
{
    solar(axis, 0) {
        Cl = intensity * lightcolor;
    }
}
