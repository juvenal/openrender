/* A literal map name: a lookup, not a traced call, no warning. */
surface surface_map_name()
{
    float s = shadow("some.shd", P);
    Ci = s;
    Oi = 1;
}
