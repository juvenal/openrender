/* Spec 034 test shader (tests/networks). A displacement that passes a message: it reads the Surface's Ks (the terminal's own parameter) and moves P by it,
 * so a frame that only displaces (displaceOnly with message passing, K-1) prepares the surface's group without running it. */
displacement nw_disp_msg()
{
    float ks = 0;
    surface("Ks", ks);
    P += normalize(N) * 0.01 * ks;
    N = calculatenormal(P);
}
