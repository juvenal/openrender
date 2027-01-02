/* GitHub #512: an element of a float array and an element of a color array as the two outputs of one texture3d(); fa[0], which is not named, stays 7.
 * Ci = (fa[1], ca[0].r, fa[0]). Pass 1 (bake = 1) writes the point cloud with plain variables, pass 2 (bake = 0) reads it. */
surface tex512_pair(uniform float bake = 0)
{
    float a = 0.25;
    color c = color(0.5, 0.25, 0.75);
    float fa[2] = {7, 7};
    color ca[2] = {color 7, color 7};
    float ok = 0;
    if (bake != 0)
        ok = bake3d("tex512_pair.ptc", "_a,_c", P, N, "_a", a, "_c", c);
    else
        ok = texture3d("tex512_pair.ptc", P, N, "_a", fa[1], "_c", ca[0]);
    Ci = color(fa[1], comp(ca[0], 0), fa[0]);
    Oi = 1;
}
