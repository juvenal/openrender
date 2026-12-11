/* Spec 052 (libRSLShade) Phase 8 probe: transform(space, "current", p) with `space` a string PARAMETER: the point of `space` in camera space. Ci = the result.
 * The engine's JIT reads the variable's NAME as the space (orender, .slo: "Unknown coordinate system: space"), so this form is run as .rslo only;
 * rsls_probe_matrix_lit has the spaces as literals. */
surface rsls_probe_matrix(string space = "current"; point p = point "current" (1, 2, 3))
{
    point q = transform(space, "current", p);
    Ci = color(comp(q, 0), comp(q, 1), comp(q, 2));
    Oi = color(1, 1, 1);
}
