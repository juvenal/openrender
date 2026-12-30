/*
 * GitHub #503: array elements as the output operands Kr and Kt of fresnel() at the RSL 1 level. Normal incidence from air into glass (eta = 1 / 1.5) gives
 * Kr = ((1 - 1.5) / (1 + 1.5))^2 = 0.04 and Kt = 0.96; the neighbours fa[0] and fb[1] keep their start values.
 * Ci = (fa[1], fa[2], fa[1] + fa[2] + fa[0] + fb[1] - 1 - 2) = (0.04, 0.96, 1).
 */
surface out503_fresnel ()
{
    float fa[3] = {1, 0, 0};
    float fb[2] = {0, 2};
    fresnel(vector(0, 0, -1), vector(0, 0, 1), 1 / 1.5, fa[1], fa[2]);
    Ci = color(fa[1], fa[2], fa[1] + fa[2] + fa[0] + fb[0] + fb[1] - 3);
    Oi = Os;
}
