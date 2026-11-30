/* Compiler_Diagnostics: a warning on line 4 and an error on line 12, in source order. */
surface two_records(float Kd = 0.5)
{
    return 1;
    Ci = Kd * diffuse(normalize(N));
    Oi = Os;
    Ci = Ci;
    Oi = Oi;
    Ci = Ci;
    Oi = Oi;
    Ci = Ci;
    Ci = Kd * undefinedsymbol;
}
