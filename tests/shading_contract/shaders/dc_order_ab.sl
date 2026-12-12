/* GitHub #245 contract shader: the one-argument form, then the cone form with another P, N and angle in the same shader: the lights run again for the second call.
 * Ci is (the one-argument result, the cone result, 0). */
surface dc_order_ab(vector off = vector (0, 0, 0))
{
    color a = diffuse(N);
    color b = diffuse(P + off, N, s);
    Ci = color (comp(a, 0), comp(b, 0), 0);
    Oi = 1;
}
