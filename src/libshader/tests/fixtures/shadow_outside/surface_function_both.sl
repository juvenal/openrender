/* A function that holds the call, called once inside illuminance and once outside: one warning, at the call's own line (FR-021). */
float traced(point Q)
{
    return shadow("raytrace", Q);
}

surface surface_function_both()
{
    float s = 0;
    illuminance(P) {
        s += traced(P);
    }
    s += traced(P);
    Ci = s;
    Oi = 1;
}
