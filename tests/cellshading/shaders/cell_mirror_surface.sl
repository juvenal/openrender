/*
 * cell_mirror_surface(): a perfect mirror of spec 054's secondary-footprint test (Phase 3, FR-015): the reflection is traced from the shaded point.
 */
surface
cell_mirror_surface() {
    normal Nf = faceforward(normalize(N), I);
    Ci = trace(P, reflect(normalize(I), Nf));
    Oi = 1;
}
