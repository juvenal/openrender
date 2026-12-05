/* Spec 034 test shader (tests/networks). A pattern node: f = s (the closed form of the chain probes). */
surface nw_s(output varying float f = 0)
{
    f = s;
}
