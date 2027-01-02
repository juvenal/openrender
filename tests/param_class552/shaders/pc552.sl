/* GitHub #552: a parameter keeps its declared storage class, in both formats, whatever it is assigned.
 * Each parameter is assigned only uniform values, so UniformLifting used to narrow the ones written once. */
surface pc552(output varying color out_once = 0; varying float in_once = 1; output varying float out_twice = 0;
              varying float in_twice = 1; uniform float uni = 0)
{
    out_once = color(0.25, 0.5, 0.75);
    in_once = 2;
    out_twice = 3;
    out_twice = 4;
    in_twice = 5;
    in_twice = 6;
    uni = 7;
    Ci = Cs;
}
