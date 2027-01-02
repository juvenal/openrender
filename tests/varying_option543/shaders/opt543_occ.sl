/* GitHub #543: a varying expression as the value of occlusion()'s "maxdist". The surface faces a blocker one unit behind it (the scene sets diffuse visibility).
 * The value is 0.9 left of s = 0.5 (out of reach: no occlusion) and 2 right of it (in reach). opt543_occ_ctl has the value in a plain variable. One call per shader
 * (three occlusion() calls with constant option values in one expression read a stale result: not this issue's). */
surface opt543_occ(varying float r = 1)
{
    normal Nb = -faceforward(normalize(N), I);
    float o = occlusion(P, Nb, 64, "maxdist", r * (s > 0.5 ? 2 : 0.9));
    Ci = color(o, o, o);
    Oi = 1;
}
