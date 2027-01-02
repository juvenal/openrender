/* GitHub #561: the source image of the blur probes, stripes of eight by the surface's s (axis 0) or t (axis 1): a pattern that varies in one direction only. */
surface tb561_src(uniform float axis = 0)
{
    float c = (axis == 0) ? s : t;
    float v = mod(floor(c * 8), 2);
    Ci = color(v, v, v);
    Oi = 1;
}
