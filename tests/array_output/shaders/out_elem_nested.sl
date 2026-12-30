/*
 * GitHub #407: nested calls. outer(a[1]) calls inner(y) on its own formal: a[1] = 2 gets inner's + 2 (4), then outer's * 3 (12).
 * a = {1, 2, 3}: Ci = (a[0], a[1], a[2]) = (1, 12, 3).
 */
void inner(output float x)
{
    x = x + 2;
}

void outer(output float y)
{
    inner(y);
    y = y * 3;
}

surface out_elem_nested ()
{
    float a[3] = {1, 2, 3};
    outer(a[1]);
    Ci = color(a[0], a[1], a[2]);
    Oi = Os;
}
