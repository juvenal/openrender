/**
 * lt_solar_cone(): light shader (spec 041, Phase 7 test light)
 *
 * A bare solar(): a cone of directions (the cone marker is true).
 */

light
lt_solar_cone(float intensity = 1;
              color lightcolor = 1;
              string __category = "";)
{
    solar() {
        Cl = intensity * lightcolor;
    }
}
