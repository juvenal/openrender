/* Spec 034 test shader (tests/networks). A pattern node: f = s * s (the derivative probes; nw_surface_local computes the same over a local). */
surface nw_square(output varying float f = 0)
{
    f = s * s;
}
