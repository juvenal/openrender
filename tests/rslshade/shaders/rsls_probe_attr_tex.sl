/* Spec 052 (libRSLShade) Phase 8 probe: attribute("f", f) (a host callback that runs under no texture lock, where a test can hold several evaluations at
 * once) and then texture(name, s, t). Ci = the texture colour; Oi = 1 unless the attribute is below -5 (it makes the attribute call a dependency of the
 * result, so that no pass drops it). */
surface rsls_probe_attr_tex(string name = "")
{
    float f = 0;
    float ok = attribute("f", f);
    Ci = texture(name, s, t);
    Oi = color(1, 1, 1);
    if (ok != 0 && f < -5)
        Oi = color(0.5, 0.5, 0.5);
}
