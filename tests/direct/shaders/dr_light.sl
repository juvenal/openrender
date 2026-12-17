/*
 * dr_light(): light shader (spec 042, Phase 3)
 *
 * A point light with the three parameters the direct integrator's eligibility and scaling tests need: __category (so the RIB's category list binds; the
 * shipped lights do not declare it), and __nondiffuse and __nonspecular as outputs, set from the `nondiffuse` and `nonspecular` parameters as uberlight
 * sets its own. Cl is pointlight's: intensity * lightcolor / (L.L).
 */
light
dr_light(float intensity = 1;
         color lightcolor = 1;
         point from = point "shader" (0, 0, 0);
         float nondiffuse = 0;
         float nonspecular = 0;
         string __category = "";
         output float __nondiffuse = 0;
         output float __nonspecular = 0;)
{
    __nondiffuse = nondiffuse;
    __nonspecular = nonspecular;
    illuminate(from) {
        Cl = intensity * lightcolor / (L.L);
    }
}
