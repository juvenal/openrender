/* oshader transcript corpus: a second clean shader (a different object name, for the wildcard and two-input cases). */
surface clean2(float Kd = 0.75)
{
    normal Nf = faceforward(normalize(N), I);
    Ci = Kd * diffuse(Nf);
    Oi = Os;
}
