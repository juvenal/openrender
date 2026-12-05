/* Spec 034 test shader (tests/networks). A consumer that holds the named-space defaults itself (the terminal of a group): Ci carries the x of the
 * origin of each space, plus 10. `unused` is only there to be connected, so that the Surface is a group whose terminal has defaults to refresh. */
surface nw_space_default_surface(varying point Pobject = point "object" (0, 0, 0);
                                 varying point Pshader = point "shader" (0, 0, 0);
                                 varying point Pworld = point "world" (0, 0, 0);
                                 varying float unused = 0)
{
    Ci = color(Pobject[0] + 10, Pshader[0] + 10, Pworld[0] + 10);
    Oi = 1;
}
