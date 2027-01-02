/* GitHub #543: an element of a varying array as the value of texture()'s "blur" (the value and the pixels of opt543_tex). */
surface opt543_texelem(varying float r = 0.5)
{
    varying float a[2] = {0, r * 2 * (s > 0.5 ? 1 : 0)};
    float v = texture("logo.tif", s, t, "samples", 16, "blur", a[1]);
    Ci = color(v, v, v);
    Oi = 1;
}
