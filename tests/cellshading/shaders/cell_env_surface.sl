/* Spec 060 (US5): a surface that calls the traced environment() and nothing else that reads time. */
surface cell_env_surface()
{
    Ci = Os * environment("raytrace", reflect(normalize(I), normalize(N)));
    Oi = Os;
}
