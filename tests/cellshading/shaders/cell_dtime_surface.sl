/* Spec 060 (US5-2): a surface that reads dtime: an explicit reader, so an open-shutter frame it is bound in is not static for shading. */
surface cell_dtime_surface()
{
    Ci = Os * color(u, v, dtime);
    Oi = Os;
}
