/* A map name that is a variable, not a literal: no warning (US4-5). */
surface surface_variable_name(uniform string map = "raytrace")
{
    float s = shadow(map, P);
    Ci = s;
    Oi = 1;
}
