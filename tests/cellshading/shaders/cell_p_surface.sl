/*
 * cell_p_surface(): Ci is a linear function of the camera-space position, so that the difference between interpolating the vertex values in the
 * parameter space of the grid (the cell path) and in screen space (REYES's rasterizer) shows on a tilted plane. Spec 054, CellInterp_TiltedPlaneResidual.
 */
surface
cell_p_surface() {
    Ci = color(xcomp(P) * 0.05 + 0.5, ycomp(P) * 0.05 + 0.5, 0);
    Oi = Os;
}
