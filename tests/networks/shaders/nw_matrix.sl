/* Spec 034 test shader (tests/networks). A node with a varying matrix output (M1 measured that varying matrix compiles in both formats). */
surface nw_matrix(output varying matrix m = 1)
{
    m = matrix "current" (s, 0, 0, 0,
                          0, s, 0, 0,
                          0, 0, 1, 0,
                          0, 0, 0, 1);
}
