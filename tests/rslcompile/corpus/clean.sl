/* oshader transcript corpus: a clean shader (no diagnostics). */
surface clean(float Kd = 0.5)
{
    normal Nf = faceforward(normalize(N), I);
    Ci = Kd * diffuse(Nf);
    Oi = Os;
}
