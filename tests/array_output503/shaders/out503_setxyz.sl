/*
 * GitHub #503: setxcomp(), setycomp() and setzcomp() on an element of a vector, a point and a normal array.
 * Each start value is (1, 2, 3) in both slots; slot 1 gets x = 0.25, y = 0.5 and z = 0.75. Ci = (xcomp(va[1]), ycomp(pa[1]), zcomp(na[1])) = (0.25, 0.5, 0.75)
 * and Oi = (xcomp(va[0]), ycomp(pa[0]), zcomp(na[0])) / (1, 2, 3) = (1, 1, 1) shows the neighbours untouched.
 */
surface out503_setxyz ()
{
    vector va[2] = {vector(1, 2, 3), vector(1, 2, 3)};
    point pa[2] = {point(1, 2, 3), point(1, 2, 3)};
    normal na[2] = {normal(1, 2, 3), normal(1, 2, 3)};
    setxcomp(va[1], 0.25);
    setycomp(pa[1], 0.5);
    setzcomp(na[1], 0.75);
    Ci = color(xcomp(va[1]), ycomp(pa[1]), zcomp(na[1]));
    Oi = color(xcomp(va[0]), ycomp(pa[0]) / 2, zcomp(na[0]) / 3);
}
