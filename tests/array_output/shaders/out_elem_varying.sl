/*
 * GitHub #407: a varying array element as the actual of an `output` formal. The call used to write a temporary nobody read.
 * a = {1, 2, 3}, put(a[1]) writes 5: Ci = (a[0], a[1], a[2]) = (1, 5, 3) at every point.
 */
void put(output float x)
{
    x = 5;
}

surface out_elem_varying ()
{
    float a[3] = {1, 2, 3};
    put(a[1]);
    Ci = color(a[0], a[1], a[2]);
    Oi = Os;
}
