/* Spec 034 test shader (tests/networks). The probe consumer: Ci = Kd with a varying float Kd, Oi = 1. */
surface nw_surface_f(varying float Kd = 0)
{
    Ci = Kd;
    Oi = 1;
}
