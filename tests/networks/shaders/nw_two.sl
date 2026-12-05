/* Spec 034 test shader (tests/networks). A node with two outputs: the float f = s and the colour c = (s, t, 0.5). */
surface nw_two(output varying float f = 0; output varying color c = 0)
{
    f = s;
    c = color(s, t, 0.5);
}
