/*
 * GitHub #405: the same statements on varying arrays (they used to give a different answer from point to point). The arrays hold `s`, so a copy that
 * reads the wrong lane shows. Ci = (eq(same) + 2 eq(diff), ne(diff) + 2 ne(same), c[1] / 10 + 0.5 (c[0] == s)) = (1, 1, 0.8) at every point.
 */
surface whole_array_varying ()
{
    float a[2] = {s, 7};
    float b[2] = {s, 3};
    float d[2] = {s, 7};
    float c[2] = {0, 0};
    float r = 0;
    float g = 0;
    if (a == d)
        r += 1;
    if (a == b)
        r += 2;
    if (a != b)
        g += 1;
    if (a != d)
        g += 2;
    c = b;
    Ci = color(r, g, c[1] / 10 + ((c[0] == s) ? 0.5 : 0));
    Oi = Os;
}
