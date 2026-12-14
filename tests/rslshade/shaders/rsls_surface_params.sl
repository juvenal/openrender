/* Spec 052 (libRSLShade) test shader: a surface with a float, a color, a string, an array and an output parameter, for the parameter tests and
 * the compile-and-run test. Ci depends on every input so that a changed value changes the output. */
surface rsls_surface_params(float Kd = 0.8; color base = color(0.2, 0.4, 0.6); string label = "preview"; float gains[3] = {0.1, 0.2, 0.3}; float mixer = 0.5;
                            output varying float result = 0)
{
    normal Nf = faceforward(normalize(N), I);
    result = Kd + gains[0] * gains[1] + gains[2] + mixer * u;
    Ci = Cs * base * result + color(Nf[0] * 0.01, Nf[1] * 0.01, 0);
    Oi = Os;
}
