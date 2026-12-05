/* Spec 060 (US5-2): a surface that reads dPdtime: an explicit reader. */
surface cell_dpdtime_surface()
{
    Ci = Os * color(u, v, length(dPdtime));
    Oi = Os;
}
