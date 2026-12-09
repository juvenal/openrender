/* Spec 034 test shader (tests/networks). A node with a point output (the conversion pair, point side). */
surface nw_point(output varying point p = 0)
{
    p = point(s, t, 0.25);
}
