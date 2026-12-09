/* Spec 034 test shader (tests/networks). The displacement oracle (T056): nw_displace over a local expression, amount = 0.1 * s * s (the value a
 * network of nw_square scaled by 0.1 hands to nw_displace). */
displacement nw_displace_local()
{
    varying float amount = 0.1 * s * s;
    P += normalize(N) * amount;
    N = calculatenormal(P);
}
