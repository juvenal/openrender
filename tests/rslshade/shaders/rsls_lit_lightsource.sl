/* Spec 052 (libRSLShade) Phase 9 test surface: lightsource() reads a parameter of the light the loop is on. Ci = (the light's intensity or -1, found, 0). */
surface rsls_lit_lightsource(string name = "intensity")
{
    color acc = 0;
    illuminance(P) {
        float inten = -1;
        float found = lightsource(name, inten);
        acc += color(inten, found, 1);
    }
    Ci = acc;
    Oi = color(1, 1, 1);
}
