/* GitHub #245 contract shader: diffuse(P + off, N, s) with a varying P, N and angle (the case writes the point's angle into s). */
surface dc_varying(vector off = vector (0, 0, 0))
{
    Ci = diffuse(P + off, N, s);
    Oi = 1;
}
