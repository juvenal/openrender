/*
 * GitHub #157: the 7-argument fresnel() with a varying eta, read back as a colour.
 * mode 0: Ci = (Kr, Kt, 0); mode 1: Ci = R; mode 2: Ci = T.
 * The outputs are declared without initialisers on purpose: the compiler's passes do not know fresnel() writes them
 * (GitHub #403), and would fold a known initial value into a later read.
 * In is read by the eta test as well as by fresnel(), so it is not the shader's only use of it.
 */
surface fresnel_probe7 (float eta = 1.5; float mode = 0) {
    vector In = normalize(vector(0.6, 0, 0.8) + 0 * I);
    normal Nf = normal(0, 0, -1) + 0 * N;
    float e = (In . Nf < 0 ? 1 / eta : eta);
    vector R, T;
    float Kr, Kt;
    fresnel(In, Nf, e, Kr, Kt, R, T);
    if (mode == 0)
        Ci = color(Kr, Kt, 0);
    else if (mode == 1)
        Ci = color(R);
    else
        Ci = color(T);
    Oi = Os;
}
