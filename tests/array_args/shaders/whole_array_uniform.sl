/*
 * GitHub #405: `b = a`, `a == b` and `a != b` on whole uniform arrays use every element at the RSL 1 level (they used to use element 0 only).
 * Ci = (eq(same) + 2 eq(diff), ne(diff) + 2 ne(same), c[1] / 10 + 0.5 (c[0] == a[0])) = (1, 1, 0.8) at every point.
 */
surface whole_array_uniform ()
{
    uniform float a[2] = {5, 7};
    uniform float b[2] = {5, 3};
    uniform float d[2] = {5, 7};
    uniform float c[2] = {0, 0};
    uniform float r = 0;
    uniform float g = 0;
    if (a == d)
        r += 1;
    if (a == b)
        r += 2;
    if (a != b)
        g += 1;
    if (a != d)
        g += 2;
    c = b;
    Ci = color(r, g, c[1] / 10 + ((c[0] == a[0]) ? 0.5 : 0));
    Oi = Os;
}
