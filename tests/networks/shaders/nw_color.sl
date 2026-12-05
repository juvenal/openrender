/* Spec 034 test shader (tests/networks). A node with a colour output (the conversion pair, colour side). */
surface nw_color(output varying color c = 0)
{
    c = color(s, t, 0.25);
}
