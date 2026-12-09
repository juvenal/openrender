/* Two calls on two lines (the float and the colour form): one warning each, at its own line. */
surface surface_two_calls()
{
    float s = shadow("raytrace", P);
    color c = shadow("raytrace", P);
    Ci = c + s;
    Oi = 1;
}
