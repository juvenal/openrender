/* Spec 034 test shader (tests/networks). A consumer with an array parameter: a reference cannot connect to it (arrays cannot be connected). */
surface nw_surface_array(varying float K[2] = {0, 0})
{
    Ci = color(K[0], K[1], 0);
    Oi = 1;
}
