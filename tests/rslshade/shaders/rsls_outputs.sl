/* Spec 052 (libRSLShade) Phase 9 test surface: output parameters of every shape, written and not. */
surface rsls_outputs(float Kd = 0.5;
                     output varying float written = 0;
                     output varying float untouched = 7;
                     output uniform float constant = 2.5;
                     output varying color tint = color(0.1, 0.2, 0.3);
                     output varying point where = point(0, 0, 0);
                     output uniform matrix mat = 2;
                     string label = "x")
{
    written = Kd + u * 2 + v;
    constant = 3.5;
    tint = Cs * u;
    where = P + vector(u, v, 0);
    Ci = Cs * Kd;
    Oi = Os;
}
