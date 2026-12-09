/*
 * cell_deriv_surface(): the derivative builtins of spec 054's FR-021 test (Phase 3): Du, Dv, Deriv, area and calculatenormal on the surface's s and t,
 * folded into the colour so that a cell hit can be compared with REYES's grid.
 */
surface
cell_deriv_surface() {
    normal Ng2 = calculatenormal(P);
    Ci = color(Du(s) + Dv(t), Deriv(s, u) + Deriv(t, v), area(P) + zcomp(Ng2));
    Oi = 1;
}
