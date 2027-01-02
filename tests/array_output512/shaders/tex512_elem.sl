/* GitHub #512: an array element as the value of a bake3d() channel (an input) and as the output of a texture3d() channel, a float and a color. Pass 1 (bake = 1)
 * writes the point cloud, pass 2 (bake = 0) reads it. The elements that are not given stay 7. Ci = (fa[0], ok, ca[1].g): the values of tex512_ctl. */
surface tex512_elem(uniform float bake = 0)
{
    float ba[2] = {0.25, 7};
    color bc[2] = {color 7, color(0.5, 0.25, 0.75)};
    float fa[2] = {7, 7};
    color ca[2] = {color 7, color 7};
    float ok = 0;
    if (bake != 0)
        ok = bake3d("tex512_elem.ptc", "_a,_c", P, N, "_a", ba[0], "_c", bc[1]);
    else
        ok = texture3d("tex512_elem.ptc", P, N, "_a", fa[0], "_c", ca[1]);
    Ci = color(fa[0], ok, comp(ca[1], 1));
    Oi = 1;
}
