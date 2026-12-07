/* Spec 060 (US5): a surface that calls visibility() and nothing else that reads time. */
surface cell_visibility_surface()
{
    float t = visibility(P, P + vector(0, 0, 1));
    Ci = Os * color(t, u, v);
    Oi = Os;
}
