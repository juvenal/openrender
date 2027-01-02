/* GitHub #261: a varying float output, assigned from a varying expression (s is 0.25 at the probed pixel of a 4 x 4 image of a full-frame disk is not
 * relied on: the value is a constant, the conditional only makes the write a masked one). */
surface aov261_float(output varying float aov261f = -1)
{
    if (Cs[0] >= 0) {
        aov261f = 0.375;
    }
    Ci = Cs;
    Oi = 1;
}
