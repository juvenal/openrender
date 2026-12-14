/* Spec 052 (libRSLShade) test shader for Shade_PresenceDefaults: Ci is the global that `which` selects, so that one run shows one field of the
 * point as the shader sees it (an absent batch field shows the value the engine and the library give it). Oi is (1, 1, 1). */
surface rsls_presence(float which = 0)
{
    color c = 0;
    if (which == 0)
        c = color(N);
    else if (which == 1)
        c = color(Ng);
    else if (which == 2)
        c = color(I);
    else if (which == 3)
        c = color(u, v, 0);
    else if (which == 4)
        c = color(s, t, 0);
    else if (which == 5)
        c = color(du, dv, 0);
    else if (which == 6)
        c = color(dPdu);
    else if (which == 7)
        c = color(dPdv);
    else if (which == 8)
        c = Cs;
    else if (which == 9)
        c = Os;
    else if (which == 10)
        c = color(time, 0, 0);
    else if (which == 11)
        c = color(dPdtime);
    else if (which == 12)
        c = color(P);
    else if (which == 13)
        c = color(random(), random(), random());
    Ci = c;
    Oi = color(1, 1, 1);
}
