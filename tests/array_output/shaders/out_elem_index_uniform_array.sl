/*
 * GitHub #407: the index is evaluated once, uniform array and uniform formal (see out_elem_index_varying_array).
 * a = {1, 2, 3}: Ci = (a[1], a[2], i) = (5, 3, 1).
 */
void put(output uniform float x)
{
    x = 5;
}

float advance(output uniform float n)
{
    n = n + 1;
    return n;
}

surface out_elem_index_uniform_array ()
{
    uniform float a[3] = {1, 2, 3};
    uniform float i = 0;
    put(a[advance(i)]);
    Ci = color(a[1], a[2], i);
    Oi = Os;
}
