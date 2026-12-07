/* Spec 034 test shader (tests/networks). A consumer with a varying point, a varying normal and a varying vector (the conversion pair: a point and a
 * colour are connectable to each other, a point into a normal or a vector is not). The colour is a function of all three so that none is dead. */
surface nw_surface_point(varying point p = point(0, 0, 0); varying normal n = normal(0, 0, 1); varying vector v = vector(0, 0, 1))
{
    Ci = color(xcomp(p), ycomp(p), zcomp(n) + zcomp(v));
    Oi = 1;
}
