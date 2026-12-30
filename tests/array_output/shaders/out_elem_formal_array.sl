/*
 * GitHub #407: the element of an array that is itself a formal. viaarray(a) puts 5 into arr[2], which is a[2].
 * a = {1, 2, 3}: Ci = (a[0], a[1], a[2]) = (1, 2, 5).
 */
void put(output float x)
{
    x = 5;
}

void viaarray(output float arr[3])
{
    put(arr[2]);
}

surface out_elem_formal_array ()
{
    float a[3] = {1, 2, 3};
    viaarray(a);
    Ci = color(a[0], a[1], a[2]);
    Oi = Os;
}
