/*
 * GitHub #407: a varying index. i is 0 where the point is left of the axis (x < 0 in camera space) and 1 on its right; the write goes to a[i] at each point.
 * a = {1, 2, 3}, put(a[i]) writes 5: Ci = (a[0], a[1], a[2]) = (5, 2, 3) on the left and (1, 5, 3) on the right.
 * On the 4 x 4 image the pixels (0, 0) and (1, 2) are left, (3, 3) is right.
 */
void put(output float x)
{
    x = 5;
}

surface out_elem_varying_index ()
{
    float a[3] = {1, 2, 3};
    float i = (xcomp(P) > 0) ? 1 : 0;
    put(a[i]);
    Ci = color(a[0], a[1], a[2]);
    Oi = Os;
}
