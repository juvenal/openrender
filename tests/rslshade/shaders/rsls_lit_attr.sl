/* Spec 052 (libRSLShade) Phase 9 test surface: asks the host (attribute(), a callback a test can hold an evaluation in) and then sums the lights. */
surface rsls_lit_attr()
{
    float f = 0;
    float ok = attribute("f", f);
    color acc = 0;
    illuminance(P) {
        acc += Cl;
    }
    Ci = acc;
    Oi = color(1, 1, 1);
    if (ok != 0 && f < -5)
        Oi = color(0.5, 0.5, 0.5);
}
