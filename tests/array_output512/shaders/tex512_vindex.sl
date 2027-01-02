/* GitHub #512: an element with a varying index as a texture3d() output: the value goes to the element each point's own index names (s < 0.5: fa[0], else fa[1]).
 * Ci = (fa[0], fa[1], ok): the one that is not written stays 7. Pass 1 (bake = 1) writes the point cloud, pass 2 (bake = 0) reads it. */
surface tex512_vindex(uniform float bake = 0)
{
    float a = 0.25;
    float fa[2] = {7, 7};
    float i = (s < 0.5) ? 0 : 1;
    float ok = 0;
    if (bake != 0)
        ok = bake3d("tex512_vindex.ptc", "_a", P, N, "_a", a);
    else
        ok = texture3d("tex512_vindex.ptc", P, N, "_a", fa[i]);
    Ci = color(fa[0], fa[1], ok);
    Oi = 1;
}
