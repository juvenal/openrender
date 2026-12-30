/* GitHub #490 test shader (tests/networks). A displacement that reads a node's colour and moves nothing: the node runs behind the closed lighting
 * gate before the Surface of the same shading call. */
displacement nw_ambient_disp(varying color c = 0)
{
    P += normalize(N) * comp(c, 0) * 0;
    N = calculatenormal(P);
}
