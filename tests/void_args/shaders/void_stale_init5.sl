/*
 * GitHub #403: the outputs of fresnel() are given the constant 0 before the call, and the literal 0 is used after it,
 * in the same basic block. The later 0 must stay a 0: the passes must not read it from Kr, which fresnel() has overwritten.
 * In is read by the eta test as well, so the dropped assignment of the first argument is not what this shader tests.
 * mode 0: Ci = (Kr, Kt, 0); mode 1: Ci = (0, Kt, Kr).
 */
surface void_stale_init5 (float mode = 0) {
    vector In = normalize(vector(0.6, 0, 0.8) + 0 * I);
    normal Nf = normal(0, 0, -1) + 0 * N;
    float e = (In . Nf < 0 ? 1 / 1.5 : 1.5);
    float Kr = 0, Kt = 0;
    fresnel(In, Nf, e, Kr, Kt);
    float z = 0;
    if (mode == 0)
        Ci = color(Kr, Kt, z);
    else
        Ci = color(z, Kt, Kr);
    Oi = Os;
}
