/* Spec 034 test shader (tests/networks). A consumer with a varying colour Kd: Ci = Kd, Oi = 1. */
surface nw_surface_c(varying color Kd = 0)
{
    Ci = Kd;
    Oi = 1;
}
