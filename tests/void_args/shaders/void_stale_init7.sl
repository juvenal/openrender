/*
 * GitHub #403: as void_stale_init5, for the 7-argument form: R and T are given a constant vector before the call and
 * the same constant is built again after it. The second one must be the constant, not R or T as fresnel() left them.
 * mode 0: Ci = (Kr, Kt, 0); mode 1: Ci = Zr, a copy of the constant R held; mode 2: Ci = Zt, likewise for T;
 * mode 3: Ci = R and mode 4: Ci = T, as fresnel() left them.
 */
surface void_stale_init7 (float mode = 0) {
    vector In = normalize(vector(0.6, 0, 0.8) + 0 * I);
    normal Nf = normal(0, 0, -1) + 0 * N;
    float e = (In . Nf < 0 ? 1 / 1.5 : 1.5);
    float Kr = 0, Kt = 0;
    vector R = vector(0.25, 0.5, 0.75), T = vector(0.75, 0.5, 0.25);
    fresnel(In, Nf, e, Kr, Kt, R, T);
    float z = 0;
    vector Zr = vector(0.25, 0.5, 0.75), Zt = vector(0.75, 0.5, 0.25);
    if (mode == 0)
        Ci = color(Kr, Kt, z);
    else if (mode == 1)
        Ci = color(Zr);
    else if (mode == 2)
        Ci = color(Zt);
    else if (mode == 3)
        Ci = color(R);
    else
        Ci = color(T);
    Oi = Os;
}
