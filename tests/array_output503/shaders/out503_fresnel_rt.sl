/*
 * GitHub #503: array elements as the five output operands of the long form fresnel(I, N, eta, Kr, Kt, R, T). At normal incidence R = (0, 0, 1) and
 * T = (0, 0, -1). Ci = (zcomp(R), -zcomp(T), Kr) = (1, 1, 0.04).
 */
surface out503_fresnel_rt ()
{
    float k[2] = {0, 0};
    vector rt[2] = {vector(0, 0, 0), vector(0, 0, 0)};
    fresnel(vector(0, 0, -1), vector(0, 0, 1), 1 / 1.5, k[0], k[1], rt[0], rt[1]);
    Ci = color(zcomp(rt[0]), -zcomp(rt[1]), k[0]);
    Oi = Os;
}
