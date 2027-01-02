/* GitHub #543, the control of opt543_uni: the same values in plain variables (which compile on every tree and warn the same way). */
surface opt543_uni_ctl(varying float r = 1)
{
    float w = r * 2 * s;
    float sw = r * s;
    float v = texture("checkers.tif", s, t, "width", w, "swidth", sw);
    Ci = color(v, v, v);
    Oi = 1;
}
