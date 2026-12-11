/* Spec 052 (libRSLShade) test shader for the independent anchor of Shade_EngineParity: Ci and Oi are a closed-form expression of Cs, Os and a
 * constant, which the test computes by hand. */
surface rsls_anchor(float scale = 2.0)
{
    Ci = Cs * scale + color(0.25, 0.5, 0.125);
    Oi = Os * 0.5;
}
