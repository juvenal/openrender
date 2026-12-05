/* Spec 034 test shader (tests/networks). A consumer with a connectable Kd and a plain Ks: the message-passing tests read Ks (the terminal's own parameter). */
surface nw_surface_msg(varying float Kd = 0; uniform float Ks = 0.5)
{
    Ci = Kd * Ks;
    Oi = 1;
}
