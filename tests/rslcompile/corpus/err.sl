/* oshader transcript corpus: a shader with compile errors (exit 3). */
surface err(float Kd = 0.5)
{
    Ci = Kd * undefinedvar;
    Oi = Os;
}
