/* GitHub #543 (compile only; a .slo shader ignores the parameter lists of texture3d() and bake3d(), GitHub #97, so no value can be read back): a varying expression and
 * an element of a varying array as the values of the options and the channel of texture3d() and bake3d(). */
surface opt543_cloud(varying float r = 1; varying float f = 1)
{
    varying float a[2] = {1, 2};
    color c = 0;
    float ok1 = bake3d("opt543.ptc", "_a", P, N, "_a", f * 2, "radius", r * 2, "radiusscale", a[0]);
    float ok2 = texture3d("opt543.ptc", P, N, "filterradius", r * 2, "radius", a[1], "radiusscale", r + 1, "_c", c);
    Ci = c * (ok1 + ok2);
    Oi = 1;
}
