/*
 * GitHub #403: In is used only as the first argument of fresnel() (a void builtin keeps that argument in the
 * instruction's result slot), so the assignment of In must survive dead-code elimination.
 * Kr and Kt are declared without initialisers: this shader tests the dropped assignment, not the stale constant.
 * Ci = (Kr, Kt, 0), the values of tests/fresnel (In = (0.6, 0, 0.8), Nf = (0, 0, -1), eta 1/1.5).
 */
surface void_dead_in5 (float mode = 0) {
    vector In = normalize(vector(0.6, 0, 0.8) + 0 * I);
    normal Nf = normal(0, 0, -1) + 0 * N;
    float Kr, Kt;
    fresnel(In, Nf, 1 / 1.5, Kr, Kt);
    Ci = color(Kr, Kt, 0);
    Oi = Os;
}
