/*
 * GitHub #405: a whole-array copy and comparison of a vector array and of a string array (the other element families of acopy and acmp).
 * Ci = (cv[1].y, cv == dv, sa == sb) = (0.5, 1, 0): the string arrays differ in element 1.
 */
surface whole_array_vector ()
{
    uniform vector av[2] = {vector(0, 0, 0), vector(0.25, 0.5, 0.75)};
    uniform vector cv[2] = {vector(1, 1, 1), vector(1, 1, 1)};
    uniform vector dv[2] = {vector(0, 0, 0), vector(0.25, 0.5, 0.75)};
    uniform string sa[2] = {"x", "y"};
    uniform string sb[2] = {"x", "z"};
    cv = av;
    uniform float e1 = 0;
    uniform float e2 = 0;
    if (cv == dv)
        e1 = 1;
    if (sa == sb)
        e2 = 1;
    Ci = color(ycomp(cv[1]), e1, e2);
    Oi = Os;
}
