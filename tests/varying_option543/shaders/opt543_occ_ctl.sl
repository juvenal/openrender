/* GitHub #543, the control of opt543_occ: the same value in a plain variable. */
surface opt543_occ_ctl(varying float r = 1)
{
    normal Nb = -faceforward(normalize(N), I);
    float md = r * (s > 0.5 ? 2 : 0.9);
    float o = occlusion(P, Nb, 64, "maxdist", md);
    Ci = color(o, o, o);
    Oi = 1;
}
