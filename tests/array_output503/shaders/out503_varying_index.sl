/*
 * GitHub #503: a varying index to a builtin's output operand. i is 0 where the point is left of the axis (x < 0 in camera space) and 1 on its right; the
 * write goes to ca[i] at each point. ca = {(1, 1, 1), (1, 1, 1)}, setcomp(ca[i], 0, 0.25): Ci = (comp(ca[0], 0), comp(ca[1], 0), 0) = (0.25, 1, 0) on the
 * left and (1, 0.25, 0) on the right. On the 4 x 4 image the pixels (0, 0) and (1, 2) are left, (3, 3) is right.
 */
surface out503_varying_index ()
{
    color ca[2] = {color(1, 1, 1), color(1, 1, 1)};
    float i = (xcomp(P) > 0) ? 1 : 0;
    setcomp(ca[i], 0, 0.25);
    Ci = color(comp(ca[0], 0), comp(ca[1], 0), 0);
    Oi = Os;
}
