/* GitHub #512 (compile only): an element as the value of the options of texture3d() and bake3d() that take a varying or a uniform value ("radius", "radiusscale",
 * "interpolate", "coordsystem"), and as channels of occlusion() and indirectdiffuse(). Uniform elements of option names keep their uniformity; no warning. */
surface tex512_options()
{
    float ra[2] = {0.1, 0.1};
    uniform float ia[2] = {0, 0};
    uniform string cs[1] = {"world"};
    float a[2] = {0.25, 0.25};
    float ok1 = bake3d("tex512_options.ptc", "_a", P, N, "radius", ra[0], "radiusscale", ra[1], "interpolate", ia[0], "coordsystem", cs[0], "_a", a[1]);
    float ok2 = texture3d("tex512_options.ptc", P, N, "radius", ra[0], "radiusscale", ra[1], "coordsystem", cs[0], "_a", a[0]);
    float oc[2] = {0, 0};
    float o1 = occlusion(P, N, 4, "_a", oc[0]);
    color o2 = indirectdiffuse(P, N, 4, "_a", oc[1]);
    Ci = color(ok1, ok2, o1 + comp(o2, 0));
    Oi = 1;
}
