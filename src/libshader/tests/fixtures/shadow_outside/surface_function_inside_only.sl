/* A function with the call, called only inside illuminance, and one never called at all: no warning (FR-021). */
float traced(point Q)
{
    return shadow("raytrace", Q);
}

float never_called(point Q)
{
    return shadow("raytrace", Q);
}

surface surface_function_inside_only()
{
    float s = 0;
    illuminance(P) {
        s += traced(P);
    }
    Ci = s;
    Oi = 1;
}
