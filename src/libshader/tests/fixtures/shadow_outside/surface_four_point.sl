/* The four-point form is a traced call too: it warns. */
surface surface_four_point()
{
    float s = shadow("raytrace", P, P, P, P);
    Ci = s;
    Oi = 1;
}
