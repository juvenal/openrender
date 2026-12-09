/* Spec 034 test shader (tests/networks). A consumer with a varying matrix M: the colour is the point (1, 2, 3) transformed by it. */
surface nw_surface_m(varying matrix M = 1)
{
    point q = transform(M, point(1, 2, 3));
    Ci = color(xcomp(q), ycomp(q), zcomp(q));
    Oi = 1;
}
