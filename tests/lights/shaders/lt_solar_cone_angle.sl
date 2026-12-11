/**
 * lt_solar_cone_angle(): light shader (spec 041, Phase 7 test light)
 *
 * solar(axis, 0.1): a cone of directions with an angle (the cone marker is true).
 */

light
lt_solar_cone_angle(float intensity = 1;
                    color lightcolor = 1;
                    vector axis = vector (0, 0, 1);
                    string __category = "";)
{
    solar(axis, 0.1) {
        Cl = intensity * lightcolor;
    }
}
