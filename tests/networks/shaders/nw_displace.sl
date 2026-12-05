/* Spec 034 test shader (tests/networks). A displacement consumer with a varying float amount: P moves along N by amount. */
displacement nw_displace(varying float amount = 0)
{
    P += normalize(N) * amount;
    N = calculatenormal(P);
}
