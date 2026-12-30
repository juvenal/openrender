/*
 * GitHub #407: the write back is masked like any assignment: the call is made only where x > 0 (the right half of the image).
 * a = {1, 2, 3}: Ci = (a[0], a[1], a[2]) = (1, 2, 3) on the left and (1, 5, 3) on the right.
 */
void put(output float x)
{
    x = 5;
}

surface out_elem_masked ()
{
    float a[3] = {1, 2, 3};
    if (xcomp(P) > 0)
        put(a[1]);
    Ci = color(a[0], a[1], a[2]);
    Oi = Os;
}
