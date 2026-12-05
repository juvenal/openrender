/* Spec 060 (US5): a surface that calls transmission() and nothing else that reads time. */
surface cell_transmission_surface()
{
    float t = comp(transmission(P, P + vector(0, 0, 1)), 0);
    Ci = Os * color(t, u, v);
    Oi = Os;
}
