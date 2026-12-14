/* Spec 052 (libRSLShade) Phase 9 test surface: counts the lights the illuminance body ran for (0 when the scene has none). */
surface rsls_lit_count()
{
    float count = 0;
    illuminance(P) {
        count += 1;
    }
    Ci = color(count, 0, 0.5);
    Oi = color(1, 1, 1);
}
