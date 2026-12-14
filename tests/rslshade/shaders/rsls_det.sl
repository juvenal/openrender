/* Spec 052 (libRSLShade) Phase 10 test surface: random() (keyed by the instance and the point) and a sampled builtin (noise), for Shade_Determinism. */
surface rsls_det()
{
    Ci = color(random(), random(), random()) + noise(P * 10);
    Oi = color(random(), random(), random());
}
