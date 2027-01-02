/* GitHub #261: an output parameter that has the name and type of a declared display channel is the channel's storage. The shader assigns it.
 * The value depends on Cs (0.5 at the probed pixel), so the assignment is a varying one: a constant assignment makes oshader --jit record the
 * parameter as uniform, which is not the declared channel's class (see the report of GitHub #261). */
surface aov261_color(output varying color aov261c = 0)
{
    aov261c = Cs * color(0.5, 1, 1.5);
    Ci = Cs;
    Oi = 1;
}
