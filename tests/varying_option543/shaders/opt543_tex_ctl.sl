/* GitHub #543, the control of opt543_tex: the same value in a plain variable (compiles on every tree). */
surface opt543_tex_ctl(varying float r = 0.5)
{
    float b = r * 2 * (s > 0.5 ? 1 : 0);
    float v = texture("logo.tif", s, t, "samples", 16, "blur", b);
    Ci = color(v, v, v);
    Oi = 1;
}
