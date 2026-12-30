/* GitHub #503: the issue's own source. It must compile at the RSL 1 level and equal what -std=rsl2 gives. */
surface cmp503_issue ()
{
    float fa[2];
    vector va[1] = { vector(0, 0, 1) };
    color ca[2];
    fresnel(normalize(I), va[0], 1.5, fa[0], fa[1]);
    setcomp(ca[1], 1, 0.75);
    Ci = color(fa[0], fa[1], comp(ca[1], 1));
}
