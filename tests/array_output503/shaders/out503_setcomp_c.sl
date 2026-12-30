/*
 * GitHub #503: an element as the first (output) operand of setcomp() on a colour, with the neighbour that must stay as it was.
 * ca = {(0.125, 0.25, 0.5), (0.125, 0.25, 0.5)}, setcomp(ca[1], 1, 0.75): Ci = ca[1] + (ca[0] - (0.125, 0.25, 0.5)) = (0.125, 0.75, 0.5).
 */
surface out503_setcomp_c ()
{
    color ca[2] = {color(0.125, 0.25, 0.5), color(0.125, 0.25, 0.5)};
    setcomp(ca[1], 1, 0.75);
    Ci = ca[1] + (ca[0] - color(0.125, 0.25, 0.5));
    Oi = Os;
}
