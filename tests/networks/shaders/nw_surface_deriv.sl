/* Spec 034 test shader (tests/networks). The derivative consumer: writes Du(Kd), Dv(Kd) and Deriv(Kd, s) into Ci. nw_surface_local computes the
 * same three expressions over a local varying float x = s * s: the two images are the derivative oracle (US2.5). */
surface nw_surface_deriv(varying float Kd = 0)
{
    Ci = color(Du(Kd), Dv(Kd), Deriv(Kd, s));
    Oi = 1;
}
