/* Spec 052 (libRSLShade) Phase 8 probe: transform(<literal space>, "current", p), the spaces written as literals because the engine's JIT does not
 * read a string VARIABLE as a space name (it reports "Unknown coordinate system: space" and takes the identity; rsls_probe_matrix is the
 * variable form, run as .rslo only). which: 0 "current", 1 "camera", 2 "world", 3 "object", 4 "shader", 5 "myspace" (a host-named system),
 * 6 "nosuchspace". Ci = the result. `p` is varying: a transform of a uniform point is one uniform result, shaded once at the first point's shutter
 * fraction, so a moving system is blended per point only for a varying operand (Shade_Services_MatrixMotion).
 */
surface rsls_probe_matrix_lit(float which = 0; varying point p = point "current" (1, 2, 3))
{
    point q = p;
    if (which == 0)
        q = transform("current", "current", p);
    else if (which == 1)
        q = transform("camera", "current", p);
    else if (which == 2)
        q = transform("world", "current", p);
    else if (which == 3)
        q = transform("object", "current", p);
    else if (which == 4)
        q = transform("shader", "current", p);
    else if (which == 5)
        q = transform("myspace", "current", p);
    else
        q = transform("nosuchspace", "current", p);
    Ci = color(comp(q, 0), comp(q, 1), comp(q, 2));
    Oi = color(1, 1, 1);
}
