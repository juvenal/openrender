/* oshader transcript corpus: a shader that compiles with one compiler warning. */
surface warn(float Kd = 0.5)
{
    Ci = Kd * diffuse(normalize(N));
    Oi = Os;
    return 1;
}
