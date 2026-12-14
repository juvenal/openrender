/* Spec 052 (libRSLShade) Phase 9 test light: two illuminate blocks. A light alone is the LAST block the probe's loop saw. */
light rsls_light_two(float intensity = 1; point from1 = point "shader" (0, 0, 0); point from2 = point "shader" (0.3, 0.2, 0.1))
{
    illuminate(from1) {
        Cl = intensity / (L . L);
        Ol = color(0.2, 0.2, 0.2);
    }
    illuminate(from2) {
        Cl = 2 * intensity / (L . L);
        Ol = color(0.6, 0.6, 0.6);
    }
}
