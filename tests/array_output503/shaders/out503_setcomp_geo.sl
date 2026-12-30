/*
 * GitHub #503: setcomp() on an element of a point, a normal, a vector and a matrix array.
 * pa[1].x = 0.25, na[1].y = 0.5, va[1].z = 0.75 (their neighbours keep (1, 2, 3)); ma[1][1][2] = 0.5, ma[1][1][1] stays 1, ma[0][1][2] stays 0.
 * Ci = (xcomp(pa[1]) + xcomp(pa[0]) - 1, ycomp(na[1]) + ycomp(na[0]) - 2, zcomp(va[1]) + zcomp(va[0]) - 3) = (0.25, 0.5, 0.75);
 * Oi = (comp(ma[1], 1, 2), comp(ma[1], 1, 1), comp(ma[0], 1, 2)) = (0.5, 1, 0).
 */
surface out503_setcomp_geo ()
{
    point pa[2] = {point(1, 2, 3), point(1, 2, 3)};
    normal na[2] = {normal(1, 2, 3), normal(1, 2, 3)};
    vector va[2] = {vector(1, 2, 3), vector(1, 2, 3)};
    matrix ma[2] = {matrix(1), matrix(1)};
    setcomp(pa[1], 0, 0.25);
    setcomp(na[1], 1, 0.5);
    setcomp(va[1], 2, 0.75);
    setcomp(ma[1], 1, 2, 0.5);
    ma[0] = matrix(1);
    setcomp(ma[0], 1, 2, 0);
    Ci = color(xcomp(pa[1]) + xcomp(pa[0]) - 1, ycomp(na[1]) + ycomp(na[0]) - 2, zcomp(va[1]) + zcomp(va[0]) - 3);
    Oi = color(comp(ma[1], 1, 2), comp(ma[1], 1, 1), comp(ma[0], 1, 2));
}
