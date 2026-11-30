/*
 * cell_aov_surface(): Ci and the AOV carry the same functions of the vertex values. The colour is built from the
 * varying s and t; the AOV displays are "varying float s" and "varying float t". Spec 054 characterisation of the
 * static fourth-corner defect (Q12, research R8, GitHub #210): in a static REYES frame the extra outputs and the
 * colour read different corner sets of a micropolygon.
 */
surface
cell_aov_surface() {
    Ci = color(s, t, s * t);
    Oi = 1;
}
