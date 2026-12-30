/*
 * GitHub #407: the index of the element is evaluated ONCE. advance() adds 1 to its argument and returns it, so put(a[advance(i)]) with i = 0 stores into a[1] and leaves
 * i = 1. A second evaluation would leave i = 2 and store into a[2].
 * a = {1, 2, 3} (varying): Ci = (a[1], a[2], i) = (5, 3, 1).
 */
void put(output float x)
{
    x = 5;
}

float advance(output uniform float n)
{
    n = n + 1;
    return n;
}

surface out_elem_index_varying_array ()
{
    float a[3] = {1, 2, 3};
    uniform float i = 0;
    put(a[advance(i)]);
    Ci = color(a[1], a[2], i);
    Oi = Os;
}
