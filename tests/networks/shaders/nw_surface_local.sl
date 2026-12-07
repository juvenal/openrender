/* Spec 034 test shader (tests/networks). The derivative oracle: the expressions of nw_surface_deriv over a local varying float x = s * s,
 * which is what nw_square -> nw_surface_deriv computes through a connection. */
surface nw_surface_local()
{
    varying float x = s * s;
    Ci = color(Du(x), Dv(x), Deriv(x, s));
    Oi = 1;
}
