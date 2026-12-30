/* GitHub #503: the information builtins with an array element as the destination: textureinfo() and the message-passing group. Compile-only (no light,
 * texture or volume shader in the scene to answer them): the object must equal what -std=rsl2 gives. */
surface cmp503_infobuiltins ()
{
    float fa[2] = {0, 0};
    color ca[2];
    normal na[2];
    point pa[2];
    vector va[2];
    matrix ma[2];
    float r = textureinfo("x.tx", "resolution", fa[0]);
    r += textureinfo("x.tx", "viewingmatrix", ma[1]);
    r += surface("Kd", fa[1]);
    r += attribute("cm:c", ca[1]);
    r += option("cm:p", pa[0]);
    r += rendererinfo("cm:n", na[1]);
    r += incident("Kd", fa[0]);
    r += opposite("Kd", va[1]);
    r += lightsource("intensity", fa[1]);
    r += displacement("Kd", pa[1]);
    r += atmosphere("Kd", ca[0]);
    Ci = color(r, fa[0], fa[1]);
}
