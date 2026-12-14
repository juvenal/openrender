/* Spec 052 (libRSLShade) Phase 9 test surface: illuminance with a category. */
surface rsls_lit_category(string category = "key")
{
    normal Nf = faceforward(normalize(N), I);
    color acc = 0;
    illuminance(category, P, Nf, PI) {
        acc += Cl;
    }
    Ci = acc;
    Oi = color(1, 1, 1);
}
