/* Spec 034 test shader (tests/networks). A consumer with a varying point and a varying normal (the conversion pair: a point and a colour are not
 * connectable to a normal). The colour is a function of both so that neither parameter is dead. */
surface nw_surface_point(varying point p = point(0, 0, 0); varying normal n = normal(0, 0, 1))
{
    Ci = color(xcomp(p), ycomp(p), zcomp(n));
    Oi = 1;
}
