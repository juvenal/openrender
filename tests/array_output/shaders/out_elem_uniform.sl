/*
 * GitHub #407: a uniform array element as the actual of an `output uniform` formal.
 * a = {1, 2, 3}, put(a[1]) writes 5: Ci = (a[0], a[1], a[2]) = (1, 5, 3) at every point.
 */
void put(output uniform float x)
{
    x = 5;
}

surface out_elem_uniform ()
{
    uniform float a[3] = {1, 2, 3};
    put(a[1]);
    Ci = color(a[0], a[1], a[2]);
    Oi = Os;
}
