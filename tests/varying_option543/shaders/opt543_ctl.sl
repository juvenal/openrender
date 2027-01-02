/* GitHub #543, the control: plain variables as option values compile on every tree. */
surface opt543_ctl(varying float r = 1)
{
    float b = r * 2;
    float md = r * 2;
    color c = texture("checkers.tif", s, t, "blur", b);
    float o = occlusion(P, N, 4, "maxdist", md);
    Ci = c * o;
    Oi = 1;
}
