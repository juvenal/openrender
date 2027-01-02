/* GitHub #512, the control: a plain variable as the bake3d() channel value and as the texture3d() channel output. Pass 1 (bake = 1) writes (0.25, color (0.5, 0.25, 0.75))
 * at every point into a point cloud, pass 2 (bake = 0) reads them back from the file. Ci = (a, ok, c.g) of what pass 2 read: .rslo only (a .slo shader ignores the
 * parameter lists of both calls, GitHub #97). */
surface tex512_ctl(uniform float bake = 0)
{
    float a = 0.25;
    color c = color(0.5, 0.25, 0.75);
    float ra = 7;
    color rc = color 7;
    float ok = 0;
    if (bake != 0)
        ok = bake3d("tex512_ctl.ptc", "_a,_c", P, N, "_a", a, "_c", c);
    else
        ok = texture3d("tex512_ctl.ptc", P, N, "_a", ra, "_c", rc);
    Ci = color(ra, ok, comp(rc, 1));
    Oi = 1;
}
