/* Spec 052 (libRSLShade) Phase 9 test surface: a traced shadow() inside illuminance (spec 060). With no tracer it is a miss: not shadowed. */
surface rsls_lit_shadow()
{
    color acc = 0;
    illuminance(P) {
        float sh = shadow("raytrace", P);
        acc += Cl * (1 - sh);
    }
    Ci = acc;
    Oi = color(1, 1, 1);
}
