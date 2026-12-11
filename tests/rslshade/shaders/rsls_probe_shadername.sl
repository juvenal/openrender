/* Spec 052 (libRSLShade) Phase 8 probe: shadername(): Ci = (shadername() == expectSurface, shadername("displacement") == expectDisplacement, 0). */
surface rsls_probe_shadername(string expectSurface = ""; string expectDisplacement = "")
{
    float a = 0, b = 0;
    if (shadername() == expectSurface)
        a = 1;
    if (shadername("displacement") == expectDisplacement)
        b = 1;
    Ci = color(a, b, 0);
    Oi = color(1, 1, 1);
}
