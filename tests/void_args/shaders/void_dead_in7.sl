/*
 * GitHub #403: as void_dead_in5, for the 7-argument form. In is used only by fresnel(); R and T have no
 * initialisers. mode 0: Ci = (Kr, Kt, 0); mode 1: Ci = R; mode 2: Ci = T.
 */
surface void_dead_in7 (float mode = 0) {
    vector In = normalize(vector(0.6, 0, 0.8) + 0 * I);
    normal Nf = normal(0, 0, -1) + 0 * N;
    float Kr, Kt;
    vector R, T;
    fresnel(In, Nf, 1 / 1.5, Kr, Kt, R, T);
    if (mode == 0)
        Ci = color(Kr, Kt, 0);
    else if (mode == 1)
        Ci = color(R);
    else
        Ci = color(T);
    Oi = Os;
}
