/* Spec 052 (libRSLShade) Phase 9 test surface: the result depends on the ORDER the lights run in and on each light's Ol. */
surface rsls_lit_order()
{
    normal Nf = faceforward(normalize(N), I);
    color acc = 0;
    color opac = 1;
    float k = 0;
    illuminance(P, Nf, PI) {
        k += 1;
        acc = acc * 0.5 + Cl * k;
        opac = opac * (color(1, 1, 1) - Ol * 0.25);
    }
    Ci = acc;
    Oi = opac;
}
