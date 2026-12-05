/* Spec 060 (FR-020): a traced shadow() in a surface shader outside every illuminance: the compiler warns, once, at this call. */
surface surface_outside()
{
    float s = shadow("raytrace", P);
    Ci = s;
    Oi = 1;
}
