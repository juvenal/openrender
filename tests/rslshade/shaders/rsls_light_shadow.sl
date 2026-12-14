/* Spec 052 (libRSLShade) Phase 9 test light: a traced shadow() in a light shader. With no tracer every ray misses and the light is unshadowed. */
light rsls_light_shadow(float intensity = 1; point from = point "shader" (0, 0, 0))
{
    illuminate(from) {
        Cl = intensity / (L . L) * (1 - shadow("raytrace", Ps));
    }
}
