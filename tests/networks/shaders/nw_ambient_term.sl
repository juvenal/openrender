/* GitHub #490 test shader (tests/networks). A consumer with an ambient() of its own: Ci = Kd + ambient(), Oi = 1. */
surface nw_ambient_term(varying color Kd = 0)
{
    Ci = Kd + ambient();
    Oi = 1;
}
