/* Spec 034 test shader (tests/networks). The reader of nw_writeall's isolation test: `x` is only a dependency (it is never read); f is a checksum of every
 * standard global a surface shader can name. A node or terminal that runs after nw_writeall must see the batch exactly as if nw_writeall had not run. */
surface nw_readall(varying float x = 0; output varying float f = 0)
{
    f = xcomp(P) + 2 * ycomp(P) + 3 * zcomp(P)
      + xcomp(N) + 2 * ycomp(N) + 3 * zcomp(N)
      + xcomp(Ng) + 2 * ycomp(Ng) + 3 * zcomp(Ng)
      + xcomp(I) + 2 * ycomp(I) + 3 * zcomp(I)
      + xcomp(L) + ycomp(L) + zcomp(L)
      + xcomp(E) + ycomp(E) + zcomp(E)
      + xcomp(dPdu) + ycomp(dPdu) + zcomp(dPdu)
      + xcomp(dPdv) + ycomp(dPdv) + zcomp(dPdv)
      + comp(Os, 0) + comp(Os, 1) + comp(Os, 2)
      + comp(Oi, 0) + comp(Oi, 1) + comp(Oi, 2)
      + comp(Cs, 0) + comp(Cs, 1) + comp(Cs, 2)
      + comp(Ci, 0) + comp(Ci, 1) + comp(Ci, 2)
      + comp(Cl, 0) + comp(Cl, 1) + comp(Cl, 2)
      + comp(Ol, 0) + comp(Ol, 1) + comp(Ol, 2)
      + u + 2 * v + 3 * du + 4 * dv + 5 * s + 6 * t
      + ncomps + time + dtime + xcomp(dPdtime) + ycomp(dPdtime) + zcomp(dPdtime) + alpha;
    f = f * 0.001;
}
