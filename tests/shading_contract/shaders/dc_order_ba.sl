/* GitHub #245 contract shader: dc_order_ab with the two calls in the other order. */
surface dc_order_ba(vector off = vector (0, 0, 0))
{
    color b = diffuse(P + off, N, s);
    color a = diffuse(N);
    Ci = color (comp(a, 0), comp(b, 0), 0);
    Oi = 1;
}
