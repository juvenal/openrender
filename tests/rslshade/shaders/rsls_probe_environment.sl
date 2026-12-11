/* Spec 052 (libRSLShade) Phase 8 probe: environment(name, N): the lookup of an environment map. */
surface rsls_probe_environment(string name = "")
{
    Ci = environment(name, normalize(N));
    Oi = color(1, 1, 1);
}
