/* Spec 052 (libRSLShade) Phase 8 probe: texture(name, s, t): Ci the colour (kind 0), or the first channel in all three (kind 1, a float lookup). */
surface rsls_probe_texture(string name = ""; float kind = 0)
{
    if (kind == 0) {
        Ci = texture(name, s, t);
    } else {
        float f = texture(name[0], s, t);
        Ci = color(f, f, f);
    }
    Oi = color(1, 1, 1);
}
