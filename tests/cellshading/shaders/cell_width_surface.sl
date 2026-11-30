/*
 * cell_width_surface(): the surface of spec 054's footprint tests (Phase 3, FR-020). Ci carries the shading state's own filter width, du and dv, the
 * widths texture(), environment() and shadow() filter with; the scenes are orthographic over flat quads, where they are constant.
 */
surface
cell_width_surface() {
    Ci = color(du, dv, 0);
    Oi = 1;
}
