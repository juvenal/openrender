/* GitHub #245 contract shader: diffuse(P + off, N, ang) with a uniform angle. */
surface dc_uniform(vector off = vector (0, 0, 0); uniform float ang = 0.3)
{
    Ci = diffuse(P + off, N, ang);
    Oi = 1;
}
