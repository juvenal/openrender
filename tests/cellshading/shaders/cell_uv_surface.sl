/*
 * cell_uv_surface(): Ci is the surface parameter (u, v) as a colour. Spec 054 characterisation of the
 * bilinear patch mesh parameter (Q11, research R2): the test compares what a REYES grid and a raytrace hit
 * report for the same point of a patch mesh.
 */
surface
cell_uv_surface() {
    Ci = color(u, v, 0);
    Oi = 1;
}
