/* Spec 034 test shader (tests/networks). A consumer with a uniform float Kd: a varying output cannot connect to it (the varying-into-uniform refusal). */
surface nw_surface_uniform(uniform float Kd = 0)
{
    Ci = Kd;
    Oi = 1;
}
